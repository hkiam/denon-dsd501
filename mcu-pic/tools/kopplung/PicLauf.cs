// PicLauf: der simulierte PIC (tools/decomp/geraet.c, mit Denons Firmware oder dem Nachbau) an der echten Modul-Firmware in Renode.
// Beide Seiten laufen in derselben virtuellen Zeit; ausgetauscht werden SPI-Bytes, Request-Leitung und Modul-Reset.
// Gesteuert von kopplung.py.  Haengt wie DenonPic an J2 (emu/renode/cr870/J2Link.cs).
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals;
using Antmicro.Renode.Peripherals.CR870;
using Antmicro.Renode.Time;

namespace Antmicro.Renode.Peripherals.CR870
{
public class PicLauf : DenonPic, IJ2Host, IPeripheral
{
    public PicLauf(IMachine machine, CR870_SPISlave spis) : base(machine, spis)
    {
        this.m = machine;
        this.s = spis;
    }

    public ulong Schritt { get; set; } = 25000; // ns je Runde; 100 Takte des PIC
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int SpiFn(int tx);
    private delegate IntPtr NeuFn(IntPtr prog, IntPtr ins, uint saat);
    private delegate int RunFn(IntPtr d, ulong bis);
    private delegate void EvFn(IntPtr d, ulong t, int was, int v);
    private delegate IntPtr PtrFn(IntPtr d);
    private delegate void ModFn(IntPtr d, SpiFn f);
    private delegate int IntFn(IntPtr d);
    private delegate void LeerFn(IntPtr d);
    private delegate ulong CycFn(IntPtr d);
    private delegate void SetzFn(IntPtr d, int was, uint v);
    [StructLayout(LayoutKind.Sequential)]
    private struct Zeile
    {
        public ulong t;
        public uint art, a, v;
    }

    private T F<T>(string n) => Marshal.GetDelegateForFunctionPointer<T>(NativeLibrary.GetExport(so, "dev_" + n));

    /// <summary>Verzeichnis mit geraet.so, prog.bin, ins.bin, flash.bin, ablauf.txt; schreibt pic.log dorthin.</summary>
    public void Starte(string verzeichnis)
    {
        dir = verzeichnis;
        so = NativeLibrary.Load(Path.Combine(dir, "geraet.so"));
        dev = F<NeuFn>("new")(Fest("prog.bin"), Fest("ins.bin"), 1);
        run = F<RunFn>("run");
        ev = F<EvFn>("event");
        mem = F<PtrFn>("mem")(dev);
        touch = F<PtrFn>("touch")(dev);
        logn = F<IntFn>("logn");
        logp = F<PtrFn>("log");
        gram = F<PtrFn>("gram");
        leeren = F<LeerFn>("nolog");
        err = F<PtrFn>("err");
        var fl = File.ReadAllBytes(Path.Combine(dir, "flash.bin"));
        Marshal.Copy(fl, 0, F<PtrFn>("flash")(dev), fl.Length);
        var pins = new short[] { -1, unchecked((short)0xeeff), -1, unchecked((short)0xffde), -1, -1, -1 };
        Marshal.Copy(pins, 0, F<PtrFn>("pin")(dev), 7);
        Marshal.Copy(new byte[] { 0, 0, 0x12, 0x34 }, 0, touch, 4);
        Marshal.Copy(new byte[] { 0x10, 0x30, 0x08 }, 0, F<PtrFn>("rtc")(dev) + 2, 3);
        Marshal.Copy(new short[] { 0x0105, 0x0105 }, 0, F<PtrFn>("dsp")(dev) + 0x36 * 2, 2);
        cb = Spi;
        F<ModFn>("modul")(dev, cb);
        foreach (var z in File.ReadAllLines(Path.Combine(dir, "ablauf.txt")).Where(z => z.Length > 0))
            ablauf.Enqueue(z.Split(' '));
        aus = new StreamWriter(Path.Combine(dir, "pic.log")) { AutoFlush = true };
        m.LocalTimeSource.ExecuteInNearestSyncedState(
            _ => Tick());
    }

    private IntPtr Fest(string n) =>
        GCHandle.Alloc(File.ReadAllBytes(Path.Combine(dir, n)), GCHandleType.Pinned).AddrOfPinnedObject();

    private void Tick()
    {
        var t = m.ElapsedVirtualTime.TimeElapsed.Ticks;
        var takt = t / 250;
        while (ablauf.Count > 0 && ulong.Parse(ablauf.Peek()[0]) * 4 <= takt) // Zeitpunkte in Mikrosekunden
        {
            var z = ablauf.Dequeue();
            var v = z.Skip(2).Select(int.Parse).ToArray();
            if (z[1] == "pin")
                ev(dev, takt, v[0], v[1]);
            else if (z[1] == "touch")
                Marshal.WriteByte(touch, 1, (byte)v[0]);
            else if (z[1] == "bild")
                Bild(takt);
            else if (z[1] == "tempo")
                F<SetzFn>("set")(dev, 3, (uint)v[0]); // Takte je Interrupt-Eintritt in 1/256
        }
        var req = s.RequestLevel;
        if (req != request)
        {
            request = req;
            ev(dev, takt, 3, 5 << 1 | (req ? 1 : 0));
            aus.WriteLine("{0:0.000} REQ {1}", t / 1e9, req ? 1 : 0);
        }
        if (!tot)
        {
            var r = run(dev, takt + Schritt / 250);
            if (r < 0 || r == 3)
            {
                tot = true;
                aus.WriteLine("{0:0.000} ENDE {1} {2}", t / 1e9, r, Marshal.PtrToStringAnsi(err(dev)));
            }
        }
        Protokoll();
        m.ScheduleAction(TimeInterval.FromNanoseconds(Schritt),
                         _ => Tick(), "pic-lauf");
    }

    private int Spi(int tx)
    {
        if (tx < 0)
        {
            Rahmen(F<CycFn>("cyc")(dev) / 4e6);
            return 0;
        } // CS wieder high
        var c = fifo.Count > 0;
        var rx = c ? fifo.Dequeue() : idle;
        hin.Add((byte)tx);
        her.Add(rx);
        J2Registry.Post(m, s.Machine,
                        () =>
                        {
                            s.HostByte((byte)tx);
                            if (c)
                                s.HostCredit(1);
                        },
                        "pic-lauf-byte");
        return rx;
    }

    /// <summary>Ausgaenge, Konsole, Rahmen auswerten; Modul-Reset (RF0) weitergeben</summary>
    private void Protokoll()
    {
        var n = logn(dev);
        var p = logp(dev);
        var g = Marshal.SizeOf<Zeile>();
        for (var i = 0; i < n; i++)
        {
            var z = Marshal.PtrToStructure<Zeile>(p + i * g);
            var zeit = z.t / 4e6;
            if (z.art == 1)
            {
                if (z.a == 5 && (z.v >> 16 & 1) != 0)
                {
                    aus.WriteLine("{0:0.000} MODUL {1}", zeit, z.v & 1);
                    s.HostPower((z.v & 1) != 0);
                }
            }
            else if (z.art == 5)
            {
                if (z.v == 10 || z.v == 13)
                {
                    if (zeile.Length > 0)
                        aus.WriteLine("{0:0.000} KON {1}", zeit, zeile);
                    zeile.Clear();
                }
                else
                    zeile.Append(z.v < 32 || z.v > 126 ? '.' : (char)z.v);
            }
            else if (z.art == 7 || z.art == 8)
                aus.WriteLine("{0:0.000} NEUSTART {1:x} {2:x}", zeit, z.a, z.v);
        }
        leeren(dev);
    }

    private void Rahmen(double zeit)
    {
        var senden = hin.Count > 1 && hin[0] == 0xff && hin[1] != 0xff;
        var b = senden ? hin : her;
        var i = 0;
        if (!senden)
            while (i < b.Count && b[i] == idle)
                i++;
        if (i < b.Count)
            aus.WriteLine("{0:0.000} {1} {2}", zeit, senden ? ">" : "<",
                          BitConverter.ToString(b.Skip(i).ToArray()).Replace('-', ' ').ToLowerInvariant());
        else if (!senden && b.Count > 0)
            aus.WriteLine("{0:0.000} < leer {1}", zeit, b.Count);
        hin.Clear();
        her.Clear();
    }

    private void Bild(ulong takt)
    {
        var g = new byte[8 * 132];
        Marshal.Copy(gram(dev), g, 0, g.Length);
        aus.WriteLine("{0:0.000} BILD {1}", takt / 4e6, Convert.ToHexString(g, 0, 3 * 132));
    }

    void IJ2Host.Tx(byte b) => fifo.Enqueue(b);
    void IJ2Host.Idle(byte b) => idle = b;
    void IJ2Host.Request(bool level) {}
    void IJ2Host.Audio(int[] lr) {}
    void IJ2Host.ModuleReset(byte i, bool level)
    {
        fifo.Clear();
        idle = i;
        aus?.WriteLine("{0:0.000} MODULRESET", m.ElapsedVirtualTime.TimeElapsed.Ticks / 1e9);
    }

    private readonly IMachine m;
    private readonly CR870_SPISlave s;
    private readonly Queue<byte> fifo = new Queue<byte>();
    private readonly List<byte> hin = new List<byte>(), her = new List<byte>();
    private readonly Queue<string[]> ablauf = new Queue<string[]>();
    private readonly StringBuilder zeile = new StringBuilder();
    private IntPtr so, dev, mem, touch;
    private RunFn run;
    private EvFn ev;
    private IntFn logn;
    private PtrFn logp, gram, err;
    private LeerFn leeren;
    private SpiFn cb;
    private StreamWriter aus;
    private string dir;
    private byte idle = 0xff;
    private bool request = true, tot;
}
}
