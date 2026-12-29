#!/usr/bin/env python3
"""Boot a Denon image in the emulator against the model of its stock PIC (emu/renode/cr870/DenonPic.cs).

  denon/tools/emu_boot.py IMAGE_DIR [payload.bin|payload_dev.bin] [--seconds N] [--play-at S] [--run DIR]

IMAGE_DIR: what `nix build .#os-image-denon` gave, its files copied out of the store (denon/BUILD.md). At --play-at
seconds a line typed on the module's console stands in for a sender: `zd1 zd1-ctl as airplay playing`, with a test tone.
The model's log ends with PASS or FAIL. Then the audio port's registers as the tone set them: they must be what the
Denon's DSP takes (I2S, MCLK 256 fs: module/os/assemble.py, denon_av). Both make the exit status. Needs the Renode
image (denon/docker/Dockerfile).
"""

import argparse
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "emu"))
from zemu import rig  # noqa: E402

# AV port 2 at 44.1 kHz: its format, and its bit clock's, word clock's and MCLK's dividers
AV_PORT = {"e000a008": 0x00030019, "e0007544": 16, "e0007548": 64, "e000754c": 4}
TONE = "speaker-test -D hw:0,0 -F S32_LE -r 44100 -c 2 -t sine -f 1000 -l 1 >/dev/null 2>&1 &"


def audio_port(trace):
    """The last values written to the audio port's registers, against AV_PORT: whether they are right."""
    got = {}
    with open(trace) as f:
        for line in f:
            w = line.split()
            if len(w) >= 4 and w[0] == "W4" and w[1] in AV_PORT:
                got[w[1]] = int(w[3], 16)
    ok = True
    for reg, want in AV_PORT.items():
        if got.get(reg) != want:
            ok = False
            print("audio port: 0x%s = %s, not 0x%x" % (reg, "never written" if reg not in got else hex(got[reg]), want))
    print("audio port: I2S, MCLK 256 fs" if ok else "audio port: FAIL")
    return ok


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("images")
    p.add_argument("payload", nargs="?", default="payload.bin")
    p.add_argument("--seconds", type=int, default=90)
    p.add_argument("--play-at", type=int, default=50)
    p.add_argument(
        "--byte-ns",
        type=int,
        default=12000,
        help="the PIC's time per SPI byte: 12000 from its code, 900000 after it power-cycled the module",
    )
    p.add_argument("--pull-down", action="store_true", help="the request line has a pull-down, as on the Zeppelin")
    p.add_argument("--run", default=os.path.join(ROOT, "emu", "run", "denon"))
    a = p.parse_args()
    run = os.path.abspath(a.run)
    os.makedirs(run, exist_ok=True)
    for f in os.listdir(run):
        if f.startswith(("console.log", "pic.log", "trace")):
            os.remove(os.path.join(run, f))
    for src, dst in ((a.payload, "payload.bin"), ("nand_os.bin", "nand.bin")):
        shutil.copyfile(os.path.join(a.images, src), os.path.join(run, dst))
    at = lambda f: "@" + os.path.join(run, f)  # noqa: E731
    cmds = [
        "include @" + rig.models_file(),
        'mach create "cr870"',
        "machine LoadPlatformDescription @" + os.path.join(ROOT, "emu/renode/platforms/denon.repl"),
        "nand Load " + at("nand.bin"),
        "core RequestFloatsHigh %s" % ("false" if a.pull_down else "true"),
        "uart1 CreateFileBackend %s true" % at("console.log"),
        "core Stage2Image " + at("payload.bin"),
        "core TraceFile " + at("trace.txt"),
        'core TraceOnly "e0007544,e0007548,e000754c,e000a008"',
        "spis.denonpic LogFile " + at("pic.log"),
        "spis.denonpic ByteNs %d" % a.byte_ns,
        'emulation SetGlobalQuantum "0.000200"',
        "core PowerGated false",
        "core PowerOnAtStart",
        "spis.denonpic Start",
        'emulation RunFor "%d"' % a.play_at,
    ]
    for c in "\n%s\nzd1 zd1-ctl as airplay playing &\n" % TONE:
        cmds += ["uart1 WriteChar %d" % (13 if c == "\n" else ord(c)), 'emulation RunFor "0.02"']
    cmds += ['emulation RunFor "%d"' % (a.seconds - a.play_at)]
    for c in "dmesg | grep linkd\n":  # what our end of the link has to say, for console.log
        cmds += ["uart1 WriteChar %d" % (13 if c == "\n" else ord(c)), 'emulation RunFor "0.02"']
    cmds += ['emulation RunFor "1"', "core TraceFile " + at("trace.end"), "quit"]
    resc = os.path.join(run, "boot.resc")
    with open(resc, "w") as f:
        f.write("\n".join(cmds) + "\n")
    with open(os.path.join(run, "renode.log"), "w") as log:
        subprocess.run(
            [os.path.join(ROOT, "denon/docker/renode-docker"), "--disable-xwt", "--console", resc],
            stdin=subprocess.DEVNULL,
            stdout=log,
            stderr=subprocess.STDOUT,
            check=False,
        )
    try:
        with open(os.path.join(run, "pic.log")) as f:
            text = f.read()
    except FileNotFoundError:
        sys.exit("no log of the PIC: see %s/renode.log" % run)
    print(text, end="")
    played = audio_port(os.path.join(run, "trace.txt"))
    sys.exit(0 if text.rstrip().endswith("PASS") and played else 1)


if __name__ == "__main__":
    main()
