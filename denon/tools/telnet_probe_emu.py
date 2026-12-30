#!/usr/bin/env python3
"""Boot the stock Denon module firmware in the emulator with CnE [CommunicationSettings] Shell set to a chosen value,
then probe TCP port 10000 from inside the container to see whether a telnet/sds shell comes up.

  denon/tools/telnet_probe_emu.py [--shell TELNET|UART1] [--seconds N] [--run DIR]

This tests the open question in docs/module/front-panel-service.md, Lever 1: does setting Shell=TELNET (what the stock
PIC writes on the NetLink+WPS x7 combo) make the stock module open a reachable network shell? --shell UART1 is the
negative control (the factory value; the port should stay closed). The DenonPic model brings the module to ready as in
stock_play.py; no AirPlay sender here.

Takes the unit's NAND dump (../backup/firmware, not in the repo). DIR holds the unit's own data; it stays in emu/run.
"""
import argparse
import os
import struct
import subprocess
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, "emu"), os.path.join(ROOT, "tools")]
from zemu import rig  # noqa: E402
from zeppelin.fw import bcd  # noqa: E402

DUMP = os.path.join(ROOT, "..", "backup", "firmware")
RAW = {0x000000: "fw-bl1-encrypted-0x000000.bin", 0x020000: "persparam-raw-0x020000.bin", 0x0A0080: "fw-bl2-0x0a0000.bin"}
STOCK = "denon-dsd501-stock.bcd"
CNE = "fw-cne-0x040000.bin"

# The app's Wi-Fi start returns 1 (no radio here); its busy-wait loop runs faster.
PATCH = "0x6025e978=0xe3a00001,0x6025e97c=0xe12fff1e"
DELAYS = "0x601891bc:4:0"


def factory_cne(shell):
    """The factory CnE's partition with [CommunicationSettings] Shell patched; MetaInfo rebuilt over the new data."""
    with open(os.path.join(DUMP, CNE), "rb") as f:
        d = f.read()
    old = b"Shell\x00UART1\x00"
    if d.count(old) != 1:
        sys.exit("CnE: expected exactly one 'Shell\\0UART1\\0' token, found %d" % d.count(old))
    d = d.replace(old, b"Shell\x00" + shell.encode() + b"\x00")
    head = b"20130627072016  "
    head += struct.pack("<8I", 0x58, 0x2449, 4, 0x20000, 0x40080, len(d), zlib.crc32(d), 0x7F) + b"MetaInfo"
    return head.ljust(0x80, b"\xff") + d


# Probe runs inside the container once the module is up; result to probe.log.
PROBE = r'''
import socket, time
out = open("probe.log", "w")
def log(s):
    out.write(s + "\n"); out.flush(); print(s, flush=True)
try:
    s = socket.create_connection(("127.0.0.1", 10000), timeout=8)
    log("CONNECTED to 127.0.0.1:10000")
    s.settimeout(3)
    time.sleep(0.5)
    banner = b""
    try:
        banner = s.recv(4096)
    except Exception as e:
        log("recv(banner): %r" % e)
    log("BANNER %r" % banner)
    for cmd in (b"\r\n", b"help\r\n", b"version\r\n", b"ps\r\n"):
        try:
            s.sendall(cmd); time.sleep(0.8)
            data = s.recv(8192)
            log("AFTER %r -> %r" % (cmd, data))
        except Exception as e:
            log("send/recv %r: %r" % (cmd, e))
    s.close()
    log("RESULT: PORT_OPEN")
except (ConnectionRefusedError, OSError) as e:
    log("RESULT: PORT_CLOSED (%r)" % e)
'''

GO = """cd %s
renode --disable-xwt --console boot.resc > renode.log 2>&1 &
R=$!
until grep -aq "sdsShellModule\\|TelnetShellService" console.log 2>/dev/null; do kill -0 $R 2>/dev/null || { echo "renode exited before the telnet shell started"; break; }; sleep 0.5; done
echo "telnet shell machinery started; probing port 10000"
sleep 6
python3 -u probe.py || true
sleep 3
python3 -u probe.py || true
wait $R
"""


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--shell", default="TELNET", choices=["TELNET", "UART1"], help="CnE CommunicationSettings/Shell")
    p.add_argument("--seconds", type=int, default=45)
    p.add_argument("--run", default=os.path.join(ROOT, "emu", "run", "telnet-probe"))
    a = p.parse_args()
    run = os.path.abspath(a.run)
    if not run.startswith(os.path.join(ROOT, "emu", "run") + os.sep):
        sys.exit("--run: a directory in emu/run")
    os.makedirs(run, exist_ok=True)
    path = lambda f: os.path.join(run, f)  # noqa: E731
    for f in ("console.log", "pic.log", "renode.log", "probe.log"):
        if os.path.exists(path(f)):
            os.remove(path(f))

    nand = bytearray(b"\xff" * 0x8000000)
    for at, name in RAW.items():
        with open(os.path.join(DUMP, name), "rb") as f:
            d = f.read()
        nand[at : at + len(d)] = d
    cne = factory_cne(a.shell)
    nand[0x40000 : 0x40000 + len(cne)] = cne
    with open(os.path.join(DUMP, STOCK), "rb") as f:
        bcd.install(nand, f.read())
    with open(path("nand.bin"), "wb") as f:
        f.write(nand)
    app = nand[0x240080:0xC40000]
    size = struct.unpack_from("<I", app, 0x28)[0]
    with open(path("stage2.bin"), "wb") as f:
        f.write(app[0x2000 : 0x2000 + size])
    with open(path("probe.py"), "w") as f:
        f.write(PROBE)
    with open(path("go.sh"), "w") as f:
        f.write(GO % run)

    at = lambda f: "@" + path(f)  # noqa: E731
    cmds = [
        "include @" + rig.models_file(),
        'mach create "cr870"',
        "machine LoadPlatformDescription @" + os.path.join(ROOT, "emu/renode/platforms/denon.repl"),
        'core Patch "%s"' % PATCH,
        'core DelayLoops "%s"' % DELAYS,
        "nand Load " + at("nand.bin"),
        "uart1 CreateFileBackend %s true" % at("console.log"),
        "core Stage2Image " + at("stage2.bin"),
        'usernet Forward "10000:10000"',
        "spis.denonpic LogFile " + at("pic.log"),
        "spis.denonpic Observe true",
        "spis.denonpic PlayS 20",
        'emulation SetGlobalQuantum "0.000200"',
        "core PowerGated false",
        "core PowerOnAtStart",
        "spis.denonpic Start",
    ]
    for i in range(1, a.seconds * 50 + 1):
        cmds += ['emulation RunFor "0.02"']
    cmds += ["quit"]
    with open(path("boot.resc"), "w") as f:
        f.write("\n".join(cmds) + "\n")

    print("== telnet_probe_emu: Shell=%s, forwarding 10000, booting stock ==" % a.shell)
    subprocess.run(
        ["docker", "run", "--rm", "-v", "%s:%s" % (ROOT, ROOT), "-e", "DOTNET_TieredPGO=0", "--entrypoint", "bash"]
        + ["renode-denon:1.17.0", path("go.sh")],
        stdin=subprocess.DEVNULL, check=False,
    )
    print("\n== probe.log ==")
    if os.path.exists(path("probe.log")):
        print(open(path("probe.log")).read())
    else:
        print("(no probe.log — module did not reach the probe)")
    print("== console.log: shell/telnet lines ==")
    if os.path.exists(path("console.log")):
        for line in open(path("console.log"), errors="replace"):
            if any(k in line for k in ("Telnet", "Shell", "Communication", "shell")):
                print(line.rstrip()[:200])


if __name__ == "__main__":
    main()
