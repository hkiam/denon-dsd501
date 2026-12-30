// DenonPic: a stand-in for the Denon DSD-501's companion MCU (a PIC24FJ256GA106 with its stock firmware, 501app) on the
// CR870 module's J2 SPI link, for bringing up our module OS (denon-linkd) without the speaker.
//
// Written from the PIC's code (program addresses in brackets), not from ours:
//   - after switching the module on it waits, without a limit, for the request line to go low and then high; only
//     then its timer of 1000 ticks of 5 ms starts, after which a module that is still not ready while the line is high
//     is switched off and on once [0x13020, 0x23c0a, 0x11e88]: here only said;
//   - it stays silent until the module raises the request line, then takes the oldest message with an F read of reg
//     0x00, again and again while the line is high [0x1101a, 0x111f0]. It never polls 0x0C, 0x11, 0x25, 0x47;
//   - its receiver skips idle bytes ahead of a reply only; one inside a reply is taken as data [0x11bb8]. The first 01
//     or 03 starts the reply; nothing within ~65000 bytes: "SPI Timeout";
//   - at 0x11 = 21 00 it writes 0x49 00 01, then 30 configuration reads on 0x45 in one go, and matches the answers by
//     their order. Fewer than 30 (it asks for more than 0x1c) 9 s after ready: it resets the module [0x13f80];
//   - a source is switched by the session on 0x40 only; volume and play state count while its source is AirPlay and
//     0x51 has said so.
// A model: a pass means our reading of the PIC's code and our module agree, not that the unit behaves so.
// Renode monitor: spis.denonpic Start; the log ends with a line PASS or FAIL.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using Antmicro.Renode.Core;
using Antmicro.Renode.Peripherals;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.CR870
{
    public class DenonPic : IJ2Host, IPeripheral
    {
        public DenonPic(IMachine machine, CR870_SPISlave spis, CR870_UART uart = null)
        {
            this.machine = machine;
            this.spis = spis;
            this.uart = uart; // the module's UART1 (@0xB1001000): the PIC firmware-update bulk channel
            J2Registry.Add(spis.Link, this);
        }

        public IMachine Machine => machine;
        public string LogFile { get; set; }
        public ulong ByteNs { get; set; } = 12000; // its receive loop: 48 cycles at 4 MHz [0x11bb8]
        public double ForSureS { get; set; } = 5.0;
        public double SettleS { get; set; } = 4.0; // after the 30 answers, before the scenario
        public double PlayWaitS { get; set; } = 120.0; // for a receiver to start playing (typed on the console)
        public double PlayS { get; set; } = 0; // left playing before the keys: a sender's volumes
        public ulong UartByteNs { get; set; } = 10000; // module->PIC bulk over UART1, ~1 Mbaud (10 us/byte with framing)

        // --- stock PIC firmware-update transfer (ported byte-for-byte from emu/tools/pic_update_sim.py) ---
        private const int PktSize = 0x200; // update_download_start(0x200, n): the PIC target's packet size
        private const int Hdr = 7; // u2_packet header (index, type, length) before the payload
        private const long StageBase = 0x300000; // external-flash staging window 0x300000.. (docs/module/pic-update.md)

        /// <summary>For the module's stock firmware: messages this model doesn't know are only logged, all of them in hex.</summary>
        public bool Observe { get; set; }

        /// <summary>The module restarts by itself (denon/tools/emu_update.py): begin again with it.</summary>
        public bool Restarts { get; set; }

        public void Reset() { }

        /// <summary>Power on (monitor: `spis.denonpic Start`).</summary>
        public void Start()
        {
            job = Run().GetEnumerator();
            machine.LocalTimeSource.ExecuteInNearestSyncedState(_ => Step());
        }

        /// <summary>The stock PIC firmware update, end to end in the emulator: the PIC asks for packet n over SPI
        /// (register 0x9F), the module answers with that 512-byte packet over UART1, and this receiver validates and
        /// stages it exactly as the PIC's dsp_update would, then finalizes (boot flag + jump). The module's own sender
        /// is played here, since the stock module firmware's UART update service does not run (docs/module/pic-update.md).
        /// Monitor: `spis.denonpic Flash @image.bin` (optionally a packet number to corrupt once: the retry/OSCTUN path).
        /// The log ends with PASS or FAIL. This checks our reading of the PIC's update code, not the real unit.</summary>
        public void Flash(string imagePath, int corruptOnce = 0)
        {
            updateImagePath = imagePath;
            updateCorrupt = corruptOnce;
            corruptedDone = false;
            job = Update().GetEnumerator();
            machine.LocalTimeSource.ExecuteInNearestSyncedState(_ => Step());
        }

        // ---- IJ2Host (bytes/levels coming from the module) ----
        public void Tx(byte b) => mirror.Enqueue(b);

        public void Idle(byte b) => idle = b;

        public void Request(bool level) { } // read when the PIC would: a released line changes without an event

        public void Audio(int[] lr) { }

        public void ModuleReset(byte idleByte, bool level)
        {
            mirror.Clear();
            idle = idleByte;
            if (!Restarts || job == null)
                return;
            // a second ready makes the real one start over [HW 2026-12-28]: here as soon as the module starts again
            Print("the module starts again");
            answers.Clear();
            ready = airplay = stream = off = clock = false;
            asked = 0;
            play = "";
            title = null;
            timeouts = 0;
            job = Run().GetEnumerator();
        }

        // the PIC's reads after ready, in its order [0xe99c ff.]
        private static readonly string[] Names = new[]
        {
            "cneDeron/Contrast",
            "CommunicationSettings/Shell",
            "cneDeron/MaxVol",
            "cneDeron/StarVolume",
            "cneDeron/CurrentVolume",
            "cneDeron/Source",
            "cneDeron/AutoAdjust",
            "cneDeron/TimeZone",
            "cneDeron/SummerTime",
            "cneDeron/Friendyname",
            "cneDeron/Language",
            "cneDeron/SleepTime",
            "SystemHost/HostVersion",
            "cneDeron/SourceName1",
            "cneDeron/SourceName2",
            "cneDeron/SourceName3",
            "cneDeron/SourceName4",
            "cneDeron/SourceName5",
            "cneDeron/SourceName6",
            "cneDeron/SourceName7",
            "cneDeron/SourceName8",
            "cneDeron/SourceName9",
            "cneDeron/SourceName10",
            "cneDeron/SourceName11",
            "Networking/IpCfg/DeviceName",
            "cneDeron/Country",
            "cneDeron/AutoStandby",
            "cneDeron/NetworkSetup",
            "cneDeron/LanguageSetup",
            "cneDeron/ClockSetup",
        };

        private IEnumerable<ulong> Run()
        {
            Print("power on: waiting for the request line");
            var power = Now;
            var said = false;
            while (request)
            {
                if (!said && Seconds(power) > 5)
                {
                    said = true;
                    Print("the request line hasn't gone low: the real one waits for ever");
                }
                yield return 1000000;
            }
            Print(string.Format("request line low {0:0.0} s after power on", Seconds(power)));
            while (!request)
                yield return 1000000;
            Print(string.Format("request line high {0:0.0} s after power on", Seconds(power)));
            var start = Now;
            said = false;
            while (!ready)
            {
                if (!said && Seconds(start) > ForSureS)
                {
                    said = true;
                    Print(
                        "no ready "
                            + ForSureS
                            + " s after the line went high: the real one may switch the module off and on here, once"
                    );
                }
                foreach (var t in Loop())
                    yield return t;
                if (failed)
                    yield break;
            }
            Print(string.Format("ready {0:0.0} s after power on", Seconds(power)));
            // the configuration: 0x49, the 30 reads back to back, then no drain for a while
            foreach (var t in WriteF(0x49, 0x00, 0x01))
                yield return t;
            foreach (var n in Names)
            foreach (
                var t in WriteV(
                    0x45,
                    new byte[] { 0x52, (byte)n.Length }
                        .Concat(Encoding.ASCII.GetBytes(n))
                        .ToArray()
                )
            )
                yield return t;
            var at = Now;
            yield return 600000000;
            while (answers.Count < Names.Length)
            {
                if (Seconds(at) > 9)
                {
                    Fail("CNE timeout, reset SMSC module: " + answers.Count + " of 30 answers");
                    yield break;
                }
                foreach (var t in Loop())
                    yield return t;
                if (failed)
                    yield break;
            }
            Print(string.Format("30 configuration answers {0:0.0} s after ready", Seconds(at)));
            for (var i = 0; i < Names.Length; i++)
                Print("  " + Names[i] + " = " + answers[i]);
            foreach (var i in new[] { 0, 2, 3, 4, 5, 6, 7, 8, 10, 11, 25, 26, 27, 28, 29 })
                if (!int.TryParse(answers[i], out _))
                {
                    Fail(Names[i] + " is no number: the answers are out of order");
                    yield break;
                }

            at = Now;
            while (Seconds(at) < SettleS)
            {
                foreach (var t in Loop())
                    yield return t;
                if (failed)
                    yield break;
            }
            if (answers.Count != Names.Length)
            {
                Fail(answers.Count + " answers to 30 reads");
                yield break;
            }

            // the clock: its zone, then the request [system_poll]; an answer only if the module knows the time
            foreach (var t in WriteF(0xCE, 0x20, 0x0F))
                yield return t;
            foreach (var t in WriteF(0xCE, 0x22, 0x00))
                yield return t;
            foreach (var t in Pass(2))
                yield return t;
            Print(
                clock
                    ? "the module gave the time"
                    : "no time from the module (its clock isn't set?)"
            );
            // its network and update menus: requests of its own, a V reply each [menu_network, menu_fw_update]
            foreach (var r in new byte[] { 0x25, 0x26, 0x33, 0x38, 0x3E, 0x3F })
            {
                if (Observe)
                    break;
                foreach (var b in new byte[] { 0xFF, 3, r, 0, 0 })
                foreach (var t in X(b))
                    yield return t;
                asked = r;
                foreach (var t in Reply())
                    yield return t;
                if (failed)
                    yield break;
            }

            Print("waiting for a receiver to play");
            at = Now;
            while (!(airplay && stream && play == "play"))
            {
                if (Seconds(at) > PlayWaitS)
                {
                    Fail("nothing played");
                    yield break;
                }
                foreach (var t in Loop())
                    yield return t;
                if (failed)
                    yield break;
            }
            Print("source AirPlay, playing");
            foreach (var t in Pass(PlayS))
                yield return t;
            at = Now;
            while (string.IsNullOrEmpty(title) && Seconds(at) < 3 && !failed)
                foreach (var t in Loop())
                    yield return t;
            if (string.IsNullOrEmpty(title))
            {
                Fail("no title for the display");
                yield break;
            }
            foreach (var k in new byte[] { 0xB0, 0xB3 })
            {
                Print(string.Format("key 0x{0:x2}", k));
                foreach (var t in WriteF(0x48, k, 0))
                    yield return t;
                foreach (var t in Pass(1))
                    yield return t;
            }
            Print("the volume set at the speaker: attenuation 144");
            foreach (var t in WriteV(0x40, new byte[] { 3, 3, 1, 144 }))
                yield return t;
            foreach (var t in Pass(1))
                yield return t;
            Print("a person chooses another source");
            airplay = stream = false;
            foreach (var t in WriteV(0x40, new byte[] { 3, 1, 1, 5 }))
                yield return t;
            foreach (var t in Pass(2))
                yield return t;
            Print("a configuration write and read back");
            foreach (
                var t in WriteV(
                    0x45,
                    new byte[] { 0x57, 18 }
                        .Concat(Encoding.ASCII.GetBytes("cneDeron/SleepTime60"))
                        .ToArray()
                )
            )
                yield return t;
            foreach (
                var t in WriteV(
                    0x45,
                    new byte[] { 0x52, 18 }
                        .Concat(Encoding.ASCII.GetBytes("cneDeron/SleepTime"))
                        .ToArray()
                )
            )
                yield return t;
            foreach (var t in Pass(1))
                yield return t;
            if (answers.Count != 31 || answers[30] != "60")
            {
                Fail("the value written isn't the one read");
                yield break;
            }
            Print("power off asked (0xE2)");
            foreach (var t in WriteF(0xE2, 0, 0))
                yield return t;
            at = Now;
            while (!off)
            {
                if (Seconds(at) > 10)
                {
                    Fail("no word on 0xE2: the real one would wait");
                    yield break;
                }
                foreach (var t in Loop())
                    yield return t;
                if (failed)
                    yield break;
            }
            Print("PASS");
        }

        private IEnumerable<ulong> Pass(double s)
        {
            var at = Now;
            while (Seconds(at) < s && !failed)
                foreach (var t in Loop())
                    yield return t;
        }

        /// One round of its main loop: a message if the line is high.
        private IEnumerable<ulong> Loop()
        {
            if (!request)
            {
                yield return 5000000;
                yield break;
            }
            foreach (var b in new byte[] { 0xFF, 1, 0, 0, 0 })
            foreach (var t in X(b))
                yield return t;
            foreach (var t in Reply())
                yield return t;
        }

        /// The next reply, and what it does. `asked`: a request of its own, the register whose value has to come.
        private IEnumerable<ulong> Reply()
        {
            var typ = -1;
            for (var k = 0; k < 65000 && typ < 0; k++)
            {
                foreach (var t in X(0xFF))
                    yield return t;
                if (lastReply == 1 || lastReply == 3)
                    typ = lastReply;
            }
            if (typ < 0)
            {
                Print("SPI Timeout...");
                if (++timeouts > 3)
                    Fail("the line is high and the module doesn't answer");
                yield break;
            }
            foreach (var t in Get())
                yield return t;
            var reg = got;
            foreach (var t in Get())
                yield return t;
            var a = got;
            foreach (var t in Get())
                yield return t;
            var c = got;
            var data = new List<byte>();
            if (typ == 1)
            {
                data.Add(a);
                data.Add(c);
            }
            else
            {
                var n = a | c << 8;
                if (n > 1100)
                {
                    Fail(
                        string.Format(
                            "a V reply on 0x{0:x2} of {1} B: an idle byte inside it?",
                            reg,
                            n
                        )
                    );
                    yield break;
                }
                for (var k = 0; k < n; k++)
                {
                    foreach (var t in Get())
                        yield return t;
                    data.Add(got);
                }
            }
            if (asked != 0)
            {
                Print(string.Format("asked for 0x{0:x2}: 0x{1:x2}, {2} B", asked, reg, data.Count));
                if (reg != asked || typ != 3 || data.Count == 0 || data.Count > 32)
                    Fail("not the value asked for");
                asked = 0;
                yield break;
            }
            foreach (var t in Dispatch(reg, data.ToArray()))
                yield return t;
            yield return 1000000;
        }

        private IEnumerable<ulong> Dispatch(byte reg, byte[] d)
        {
            var text = Encoding.ASCII.GetString(d).TrimEnd('\0');
            if (Observe)
                Print(
                    string.Format(
                        "< {0:x2} [{1}] {2} {3}",
                        reg,
                        d.Length,
                        BitConverter.ToString(d, 0, Math.Min(d.Length, 48)),
                        new string(text.Select(c => c < ' ' || c > '~' ? '.' : c).ToArray())
                    )
                );
            switch (reg)
            {
                case 0x11:
                    Print(string.Format("status {0:x2} {1:x2}", d[0], d[1]));
                    if (d[0] == 0x21)
                        ready = true;
                    break;
                case 0x45:
                    answers.Add(text);
                    break;
                case 0x40:
                    if (d.Length != 4)
                    {
                        Fail("0x40 of " + d.Length + " B");
                        break;
                    }
                    if (d[0] == 3 && d[1] == 1 && d[3] == 0)
                    {
                        Print("AirPlay asks for the speaker: allowed");
                        foreach (var t in WriteV(0x40, new byte[] { 3, 1, 1, 2 }))
                            yield return t;
                    }
                    else if (d[0] == 3 && d[1] == 1 && d[3] == 3)
                    {
                        Print("AirPlay starts: source switched");
                        airplay = true;
                        foreach (var t in WriteF(0x48, 0xDF, 0))
                            yield return t; // [source_changed]
                        foreach (var t in WriteV(0x40, new byte[] { 3, 1, 1, 4 }))
                            yield return t;
                    }
                    else if (d[0] == 3 && d[1] == 3)
                        Print(
                            "volume attenuation "
                                + d[3]
                                + (airplay && stream ? "" : ": ignored (not our source)")
                        );
                    break;
                case 0x51:
                    stream = d[0] == 0x2A;
                    Print("stream type " + d[0].ToString("x2"));
                    if (stream && airplay) // V510 runs its select key twice here [div0002 0x1410c]
                        foreach (var k in new byte[] { 0xB3, 0xFA })
                        foreach (var t in WriteF(0x48, k, 0))
                            yield return t;
                    break;
                case 0x47:
                    var i = text.IndexOf("<icon id=\"play\">", StringComparison.Ordinal);
                    play = i < 0 ? "?" : text.Substring(i + 16).Split('<')[0];
                    Print("play state " + play);
                    break;
                case 0x32:
                    Print("network " + text);
                    break;
                case 0x38:
                    Print("address " + text);
                    break;
                case 0xCF:
                    clock = true;
                    Print("time " + text);
                    break;
                case 0xF0: // the display's lines, LEN+2 00 1E|1F TEXT, an ack for each [handle_remote_command, 0x011344]
                    // a page's questions (denon-web): the volume and on/off answered, the others as if nothing were known
                    if (
                        d.Length == 3
                        && d[0] == 2
                        && d[1] == 0
                        && Array.IndexOf(Questions, d[2]) >= 0
                    )
                    {
                        if (d[2] == 0x01)
                            foreach (
                                var t in WriteV(0xF0, new byte[] { 6, 0, 2, 20, 20, 0, 0, 99 })
                            )
                                yield return t;
                        if (d[2] == 0x63)
                            foreach (var t in WriteV(0xF0, new byte[] { 3, 0, 0x64, 1 }))
                                yield return t;
                        break;
                    }
                    if (
                        d.Length < 3
                        || d[0] != d.Length - 1
                        || d[1] != 0
                        || (d[2] != 0x1E && d[2] != 0x1F)
                    )
                    {
                        if (!Observe)
                            Fail("0xF0 " + BitConverter.ToString(d));
                        break;
                    }
                    var line = Encoding.UTF8.GetString(d, 3, d.Length - 3);
                    Print((d[2] == 0x1E ? "title \"" : "artist \"") + line + "\"");
                    if (d[2] == 0x1E)
                        title = line;
                    foreach (var t in WriteV(0xF0, new byte[] { 3, 0, 0x51, d[2] }))
                        yield return t;
                    break;
                case 0xE2:
                    if (d[0] == 1)
                    {
                        Print("the module lets the power go");
                        off = true;
                    }
                    break;
                default:
                    if (!Observe)
                        Fail(string.Format("a message on 0x{0:x2} it doesn't know", reg));
                    break;
            }
        }

        private static readonly byte[] Questions =
        {
            0x01,
            0x04,
            0x0E,
            0x11,
            0x14,
            0x17,
            0x23,
            0x34,
            0x38,
            0x53,
            0x57,
            0x63,
            0x65,
            0x67,
        };

        // ---- the wire ----
        private byte lastReply;

        private IEnumerable<ulong> X(byte b)
        {
            var c = mirror.Count > 0;
            lastReply = c ? mirror.Dequeue() : idle;
            J2Registry.Post(
                machine,
                spis.Machine,
                () =>
                {
                    spis.HostByte(b);
                    if (c)
                    {
                        spis.HostCredit(1);
                    }
                },
                "denon-pic-byte"
            );
            yield return ByteNs;
        }

        private IEnumerable<ulong> Put(byte b)
        {
            foreach (
                var x in b == 0x27 ? new byte[] { 0x27, 0x27 }
                : b == 0xFF ? new byte[] { 0x27, 0x01 }
                : new[] { b }
            )
            foreach (var t in X(x))
                yield return t;
        }

        private byte got;

        /// A byte of a reply: whatever is on the wire, idle or not.
        private IEnumerable<ulong> Get()
        {
            foreach (var t in X(0xFF))
                yield return t;
            got = lastReply;
            if (got == 0xFF)
                Fail("an idle byte inside a reply: taken as data");
            if (got != 0x27)
                yield break;
            foreach (var t in X(0xFF))
                yield return t;
            got = lastReply == 1 ? (byte)0xFF : lastReply;
        }

        private IEnumerable<ulong> WriteF(byte reg, byte b0, byte b1)
        {
            foreach (var b in new byte[] { 0, reg, b0, b1 })
            foreach (var t in Put(b))
                yield return t;
        }

        private IEnumerable<ulong> WriteV(byte reg, byte[] d)
        {
            foreach (var b in new byte[] { 2, reg, (byte)d.Length, 0 }.Concat(d))
            foreach (var t in Put(b))
                yield return t;
        }

        private void Step()
        {
            if (job == null)
                return;
            if (!job.MoveNext())
            {
                job = null;
                return;
            }
            machine.ScheduleAction(
                TimeInterval.FromNanoseconds(Math.Max(1ul, job.Current)),
                _ => Step(),
                "denon-pic"
            );
        }

        private void Fail(string s)
        {
            failed = true;
            Print("FAIL: " + s);
        }

        private void Print(string s)
        {
            s = string.Format("[denon-pic {0,7:0.000}] {1}", Now / 1e9, s);
            if (!string.IsNullOrEmpty(LogFile))
                File.AppendAllText(LogFile, s + "\n");
            this.Log(LogLevel.Info, s);
        }

        private double Seconds(ulong since) => (Now - since) / 1e9;

        private ulong Now => machine.ElapsedVirtualTime.TimeElapsed.Ticks; // ns

        // ---- PIC firmware update over SPI(0x9F request) + UART1(bulk) ----
        private string updateImagePath;
        private int updateCorrupt;
        private bool corruptedDone;

        private IEnumerable<ulong> Update()
        {
            if (uart == null)
            {
                Fail("no UART wired to DenonPic (denon.repl needs `uart: uart1`)");
                yield break;
            }
            byte[] image;
            try
            {
                image = File.ReadAllBytes(updateImagePath);
            }
            catch (Exception e)
            {
                Fail("cannot read image '" + updateImagePath + "': " + e.Message);
                yield break;
            }
            Print(
                string.Format(
                    "PIC update: {0} B, request over SPI reg 0x9F, bulk over UART1 @0xB1001000",
                    image.Length
                )
            );
            var up = new PicUpdate(image.Length, Print);
            Action<byte> onRx = b => up.Feed(b);
            uart.CharReceived += onRx; // the module's UART TX (0xE80) reaches the PIC receiver
            foreach (var t in UpdateRun(up, image))
                yield return t;
            uart.CharReceived -= onRx;
        }

        private IEnumerable<ulong> UpdateRun(PicUpdate up, byte[] image)
        {
            up.UpdateDownloadStart(PktSize, up.GDlRetries); // the PIC kicks the download off
            int requests = 0,
                resends = 0;
            var seen = new HashSet<int>();
            var npackets = (image.Length + PktSize - 1) / PktSize;
            var guard = npackets * 4 + 100;
            while (up.Pending != null && !up.Jumped && guard-- > 0)
            {
                int size = up.Pending.Item1,
                    num = up.Pending.Item2;
                up.Pending = null;
                requests++;
                if (!seen.Add(num))
                    resends++;
                // the request: register 0x9F [size_lo size_hi num_lo num_hi 00 00] over SPI (board.c update_download_start)
                foreach (
                    var t in WriteV(
                        0x9F,
                        new byte[]
                        {
                            (byte)(size & 0xFF),
                            (byte)(size >> 8),
                            (byte)(num & 0xFF),
                            (byte)(num >> 8),
                            0,
                            0,
                        }
                    )
                )
                    yield return t;
                // the module answers with that packet over UART1 (the sender is played here)
                var corrupt = updateCorrupt != 0 && num == updateCorrupt && !corruptedDone;
                if (corrupt)
                    corruptedDone = true;
                var frameLen = FeedPacket(up, num, size, image, corrupt);
                yield return (ulong)frameLen * UartByteNs;
            }
            // ---- checks (pic_update_sim.run) ----
            if (!up.Jumped)
            {
                Fail("the PIC never finalized (no jump to 0x0200)");
                yield break;
            }
            if (up.Bootflag50fe != 0x456)
            {
                Fail("boot flag 0x50FE != 0x456 (bootflag_write(0) not reached)");
                yield break;
            }
            var diff = up.FirstDiff(image);
            if (diff >= 0)
            {
                Fail(string.Format("staged external flash != image (first diff at 0x{0:x})", diff));
                yield break;
            }
            if (up.Written != image.Length)
            {
                Fail(string.Format("staged {0} B, image is {1} B", up.Written, image.Length));
                yield break;
            }
            if (npackets != 604 && image.Length == 309248)
            {
                Fail(string.Format("expected 604 packets, split into {0}", npackets));
                yield break;
            }
            Print(
                string.Format(
                    "image {0} B in {1} packets; 9F requests {2} ({3} resends); staged 0x{4:x6}..0x{5:x6} ({6} B); bootflag 0x50FE=0x456, jump_to(0x200)",
                    image.Length,
                    npackets,
                    requests,
                    resends,
                    StageBase,
                    StageBase + up.Written,
                    up.Written
                )
            );
            Print("PASS");
        }

        /// The module's role: build the packet for num and transmit it over UART1.
        private int FeedPacket(PicUpdate up, int num, int size, byte[] image, bool corrupt)
        {
            var off = (num - 1) * size;
            var len = Math.Max(0, Math.Min(size, image.Length - off));
            byte typ = (off + len >= image.Length) ? (byte)0 : (byte)1; // 0 = last packet, 1 = more follow
            var frame = new byte[Hdr + len + 3];
            frame[0] = (byte)(num & 0xFF);
            frame[3] = (byte)(num >> 8);
            frame[4] = typ;
            frame[5] = (byte)(len & 0xFF);
            frame[6] = (byte)(len >> 8);
            Array.Copy(image, off, frame, Hdr, len);
            var cksum = 0;
            for (var i = 0; i < Hdr + len; i++)
                cksum += frame[i];
            cksum &= 0xFFFF;
            if (corrupt)
                cksum ^= 0xFFFF; // one bad packet, to exercise the retry/OSCTUN path
            frame[Hdr + len] = (byte)(cksum & 0xFF);
            frame[Hdr + len + 1] = (byte)(cksum >> 8);
            foreach (var b in frame)
                uart.InjectTx(b); // module TX -> uart1.CharReceived -> PicUpdate.Feed
            return frame.Length;
        }

        /// <summary>The PIC's firmware-update receiver: the UART byte stream assembled into u2_packet, then dsp_update()
        /// run on each frame. Ported from mcu-pic/src/{console,board,extflash,bootflag}.c via emu/tools/pic_update_sim.py;
        /// the control flow, checksum, retry/OSCTUN trim, staging and finalize are exact, console side effects dropped.</summary>
        private sealed class PicUpdate
        {
            public PicUpdate(int totalLen, Action<string> log)
            {
                this.totalLen = totalLen;
                this.log = log;
                staged = new byte[totalLen];
            }

            private readonly int totalLen;
            private readonly Action<string> log;
            private readonly byte[] staged; // the external-flash staging window, contiguous from StageBase
            private readonly byte[] u2 = new byte[1024]; // u2_packet
            private int have; // bytes assembled in the current frame
            private int frameLen = -1; // the frame's total length once the header is in

            private readonly int gDlTarget = 1; // 1 = flash the PIC
            private long gDlAddress = StageBase; // running write offset into external flash
            private int g16; // g16_3c7c: per-packet retry counter
            private int g8_73; // OSCTUN trim step
            private int g8_74; // a UART2 timeout forces a mismatch (unused here)
            public int OSCTUN;
            public int GDlRetries = 1; // the packet number (1-based)
            public int Written;
            public Tuple<int, int> Pending; // a 9F request still to be answered: (size, num)
            public bool Jumped;
            public int? Bootflag50fe;

            public int FirstDiff(byte[] image)
            {
                for (var i = 0; i < image.Length; i++)
                    if (staged[i] != image[i])
                        return i;
                return -1;
            }

            // board.c: update_download_start -- ask the module for one packet over register 0x9F
            public void UpdateDownloadStart(int size, int num)
            {
                var before = (long)size * (num - 1);
                if (totalLen > before)
                {
                    Pending = Tuple.Create(size, num);
                    if (OSCTUN == 0)
                        OSCTUN = 0x0A;
                }
                else
                    Pending = null;
            }

            private void Stage(byte[] payload)
            {
                var pos = (int)(gDlAddress - StageBase);
                for (var i = 0; i < payload.Length; i++)
                    if (pos + i >= 0 && pos + i < staged.Length)
                        staged[pos + i] = payload[i];
                gDlAddress += payload.Length;
                Written += payload.Length;
            }

            // the UART stream: assemble one frame (header gives the payload length), then run dsp_update on it
            public void Feed(byte b)
            {
                u2[have++] = b;
                if (frameLen < 0)
                {
                    if (have == Hdr)
                    {
                        var len = u2[5] | (u2[6] << 8);
                        frameLen = Hdr + len + 3; // header + payload + 16-bit sum + trailing byte
                        if (frameLen > u2.Length)
                            frameLen = u2.Length;
                    }
                    return;
                }
                if (have >= frameLen)
                {
                    DspUpdate();
                    have = 0;
                    frameLen = -1;
                    Array.Clear(u2, 0, u2.Length);
                }
            }

            // console.c: dsp_update -- process the packet now in u2_packet
            private void DspUpdate()
            {
                var v14 = (u2[6] << 8 | u2[5]) + 10;
                var v10 = (u2[3] << 8) + (u2[2] << 2) + (u2[1] << 8) + u2[0]; // index (stock bug kept)
                var v8 = u2[4]; // data type
                if (!(v14 <= 1039 && v10 != 0))
                {
                    g16++;
                    if (g16 <= 10)
                    {
                        Array.Clear(u2, 0, u2.Length);
                        UpdateDownloadStart(PktSize, GDlRetries);
                    }
                    else
                    {
                        g16 = 0;
                        log(string.Format("packet rejected (v14={0} v10={1}) and given up", v14, v10));
                    }
                    return;
                }
                var v12 = v14 - 3;
                var v2 = 0;
                for (var i = 0; i < v12; i++)
                    v2 += u2[i];
                v2 &= 0xFFFF;
                var v6 = (u2[v14 - 2] << 8) + u2[v14 - 3];
                if (g8_74 == 1)
                {
                    v2 = 255;
                    g8_74 = 0;
                }
                if (v6 == v2)
                {
                    g16 = 0;
                    var payload = new byte[v14 - 10];
                    Array.Copy(u2, Hdr, payload, 0, v14 - 10);
                    if (v8 == 0 || v8 == 3)
                    {
                        if (gDlAddress != 0)
                            Stage(payload);
                        gDlAddress = 0;
                        GDlRetries = 0;
                        if (gDlTarget != 1)
                            return;
                        log("0x26 (App->BL2): bootflag_write(0), jump_to(0x200)");
                        Bootflag50fe = 0x456;
                        OSCTUN = 0;
                        Jumped = true;
                    }
                    else if (v8 == 1 || v8 == 2)
                    {
                        GDlRetries++;
                        Stage(payload);
                        Array.Clear(u2, 0, u2.Length);
                        UpdateDownloadStart(PktSize, GDlRetries);
                    }
                }
                else
                {
                    if (g16 <= 39)
                    {
                        g16++;
                        g8_73++;
                        if (((g8_73 >> 1) + 11) > 31)
                            log("OSC reached the max value, failed");
                        else
                        {
                            var v0 = (74 - (g8_73 >> 1)) & 0xFF;
                            if (((g8_73 ^ 1) & 1) != 0)
                                OSCTUN = v0 > 63 ? (v0 + 192) & 0xFF : v0;
                            else
                                OSCTUN = ((g8_73 >> 1) + 11) & 0xFF;
                            log(
                                string.Format(
                                    "checksum mismatch on packet {0}: tune OSCTUN=0x{1:x2}, resend",
                                    GDlRetries,
                                    OSCTUN
                                )
                            );
                        }
                        Array.Clear(u2, 0, u2.Length);
                        UpdateDownloadStart(PktSize, GDlRetries);
                    }
                    else
                    {
                        g16 = 0;
                        OSCTUN = 0;
                        log(string.Format("packet {0} failed too many times", GDlRetries));
                    }
                }
            }
        }

        private readonly IMachine machine;
        private readonly CR870_SPISlave spis;
        private readonly CR870_UART uart;
        private readonly Queue<byte> mirror = new Queue<byte>();
        private readonly List<string> answers = new List<string>();
        private IEnumerator<ulong> job;
        private byte idle = 0xFF;
        private bool request => spis.RequestLevel;
        private bool ready,
            failed,
            airplay,
            stream,
            off,
            clock;
        private byte asked;
        private string play = "";
        private string title;
        private int timeouts;
    }
}
