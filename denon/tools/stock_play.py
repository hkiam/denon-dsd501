#!/usr/bin/env python3
"""Run the Denon's own module firmware in the emulator against our model of its PIC, and an AirPlay sender against it:
what the stock app says on the SPI link is what denon-linkd has to say.

  denon/tools/stock_play.py [--seconds N] [--run DIR]

Takes the unit's NAND dump (../backup/firmware, not in the repository). DIR/pic.log has every message of the module in
hex (DenonPic's Observe); its last line is no verdict, the model's scenario is ours. The stock app gets as far as
AirPlay's session, its volumes and its end; no sound comes out of it here (why: unknown), so its 0x51 isn't seen.
DIR holds the unit's own data (console.log, nand.bin: Wi-Fi, MAC): it stays in emu/run, out of git.
"""

import argparse
import math
import os
import struct
import subprocess
import sys
import wave
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, "emu"), os.path.join(ROOT, "tools")]
from zemu import rig  # noqa: E402
from zeppelin.fw import bcd  # noqa: E402

DUMP = os.path.join(ROOT, "..", "backup", "firmware")
RAW = {
    0x000000: "fw-bl1-encrypted-0x000000.bin",
    0x020000: "persparam-raw-0x020000.bin",
    0x0A0080: "fw-bl2-0x0a0000.bin",
}
STOCK = "denon-dsd501-stock.bcd"  # the app and the resources, installed the way BL2 does
CNE = "fw-cne-0x040000.bin"  # the factory's CnE: BL2 leaves it alone and erases the user's settings


def factory_cne():
    """The factory CnE's partition: its MetaInfo as the unit has it, then the data."""
    with open(os.path.join(DUMP, CNE), "rb") as f:
        d = f.read()
    head = b"20130627072016  "
    head += struct.pack("<8I", 0x58, 0x2449, 4, 0x20000, 0x40080, len(d), zlib.crc32(d), 0x7F) + b"MetaInfo"
    return head.ljust(0x80, b"\xff") + d


# The app's Wi-Fi start (there is no radio here: it would wait for one) returns 1; its busy-wait loop runs faster.
PATCH = "0x6025e978=0xe3a00001,0x6025e97c=0xe12fff1e"
DELAYS = "0x601891bc:4:0"
VOLUMES = "-30.0, -25.0, -15.0, -10.0, -5.0, -1.0, 0.0, -144.0, -20.0"  # dB, one every 1.5 s

GO = """cd %s
(tail -n +1 -F renode.log 2>/dev/null | python3 -u -c '
import sys, re
for l in sys.stdin:
    m = re.search(r"TICK ([\\d.]+)", l)
    if m: print(m.group(1), flush=True)
' > ticks.fifo 2>/dev/null) &
renode --disable-xwt --console boot.resc > renode.log 2>&1 &
R=$!
until grep -aq "BCOAirTunesService" console.log 2>/dev/null; do kill -0 $R 2>/dev/null || exit 1; sleep 0.5; done
sleep 13  # its RTSP port opens some 20 s after power on
RAOP_CODEC=alac RAOP_DACP=1 RAOP_LATENCY=77175 RAOP_VCLOCK=1 \\
  python3 -u send.py 127.0.0.1 in.wav 1024 -- -20 > raop.log 2>&1 < ticks.fifo &
wait $R
"""


def sender():
    """raop_send.py, with a volume change now and then."""
    with open(os.path.join(ROOT, "tools/zeppelin/lab/raop_send.py")) as f:
        s = f.read()
    at = "        clock.wait_until(t0 + sent * FRAMES / 44100)\n"
    if s.count(at) != 1:
        sys.exit("raop_send.py has changed: no place for the volumes")
    return s.replace(
        at,
        at
        + "        if sent %% 190 == 0 and sent // 190 <= len([%s]):\n" % VOLUMES
        + '            rtsp("SET_PARAMETER", uri, {"Content-Type": "text/parameters"},\n'
        + '                 ("volume: %%.6f\\r\\n" %% [%s][sent // 190 - 1]).encode())\n' % VOLUMES,
    )


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--seconds", type=int, default=50)
    p.add_argument("--run", default=os.path.join(ROOT, "emu", "run", "stock"))
    p.add_argument("--trace", help="module MMIO trace, comma-separated hex address prefixes (e.g. b1000,b1001)")
    a = p.parse_args()
    run = os.path.abspath(a.run)
    if not run.startswith(os.path.join(ROOT, "emu", "run") + os.sep):
        sys.exit("--run: a directory in emu/run (git ignores it; the run holds the unit's own data)")
    os.makedirs(run, exist_ok=True)
    path = lambda f: os.path.join(run, f)  # noqa: E731
    for f in ("console.log", "pic.log", "renode.log", "raop.log", "ticks.fifo"):
        if os.path.exists(path(f)):
            os.remove(path(f))
    nand = bytearray(b"\xff" * 0x8000000)
    for at, name in RAW.items():
        with open(os.path.join(DUMP, name), "rb") as f:
            d = f.read()
        nand[at : at + len(d)] = d
    cne = factory_cne()
    nand[0x40000 : 0x40000 + len(cne)] = cne
    with open(os.path.join(DUMP, STOCK), "rb") as f:
        bcd.install(nand, f.read())
    with open(path("nand.bin"), "wb") as f:
        f.write(nand)
    app = nand[0x240080:0xC40000]
    size = struct.unpack_from("<I", app, 0x28)[0]
    with open(path("stage2.bin"), "wb") as f:
        f.write(app[0x2000 : 0x2000 + size])
    with wave.open(path("in.wav"), "wb") as w:
        w.setparams((2, 2, 44100, 0, "NONE", ""))
        w.writeframes(
            b"".join(struct.pack("<hh", *[int(9000 * math.sin(i * math.tau / 44.1))] * 2) for i in range(44100 * 16))
        )
    with open(path("send.py"), "w") as f:
        f.write(sender())
    with open(path("go.sh"), "w") as f:
        f.write(GO % run)
    os.mkfifo(path("ticks.fifo"))
    at = lambda f: "@" + path(f)  # noqa: E731
    cmds = [
        "include @" + rig.models_file(),
        'mach create "cr870"',
        "machine LoadPlatformDescription @" + os.path.join(ROOT, "emu/renode/platforms/denon.repl"),
        'core Patch "%s"' % PATCH,
        'core DelayLoops "%s"' % DELAYS,
    ] + (
        ["core TraceFile " + at("trace.txt"), 'core TraceOnly "%s"' % a.trace] if a.trace else []
    ) + [
        "nand Load " + at("nand.bin"),
        "uart1 CreateFileBackend %s true" % at("console.log"),
        "core Stage2Image " + at("stage2.bin"),
        'usernet Forward "1024:1024"',
        "spis.denonpic LogFile " + at("pic.log"),
        "spis.denonpic Observe true",
        "spis.denonpic PlayS 20",
        'emulation SetGlobalQuantum "0.000200"',
        "core PowerGated false",
        "core PowerOnAtStart",
        "spis.denonpic Start",
    ]
    for i in range(1, a.seconds * 50 + 1):
        cmds += ['emulation RunFor "0.02"', 'echo "TICK %.2f"' % (i / 50)]
    tail = (['core TraceFile ""'] if a.trace else []) + ["quit"]
    with open(path("boot.resc"), "w") as f:
        f.write("\n".join(cmds + tail) + "\n")
    subprocess.run(
        ["docker", "run", "--rm", "-v", "%s:%s" % (ROOT, ROOT), "-e", "DOTNET_TieredPGO=0", "--entrypoint", "bash"]
        + ["renode-denon:1.17.0", path("go.sh")],
        stdin=subprocess.DEVNULL,
        check=False,
    )
    with open(path("pic.log")) as f:
        for line in f:
            if " 40 [" in line or " 51 [" in line or "ready" in line or "answers" in line:
                print(line, end="")


if __name__ == "__main__":
    main()
