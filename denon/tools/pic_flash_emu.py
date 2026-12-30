#!/usr/bin/env python3
"""Run the stock PIC firmware-update transfer end to end in the emulator.

The PIC stand-in (DenonPic) asks for each packet over the module's SPI link
(register 0x9F); the module answers with that 512-byte packet over UART1
(@0xB1001000); DenonPic's receiver validates and stages it exactly as the PIC's
dsp_update would, then finalizes (boot flag + jump). This drives the real Renode
CR870_UART and SPI peripherals -- the pure-Python model of the same exchange is
emu/tools/pic_update_sim.py, the protocol is docs/module/pic-update.md.

No module firmware is booted: DenonPic plays both the PIC (requesting, receiving)
and the module's update sender (the stock module's UART update service does not
run -- docs/module/pic-update.md). A PASS means our reading of the PIC's update
code reassembles the image byte-exact; it is not a claim about the real unit.

  denon/tools/pic_flash_emu.py --image path/to/501app_conv_div0002.bin [--corrupt N]

The PIC image is the stock Denon firmware (a vendor artifact, not in this repo);
pass its path. It may live anywhere -- it is copied into the run directory, which
is the only tree the container sees.
"""
import argparse
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, "emu")]
from zemu import rig  # noqa: E402

IMAGE = os.path.join(ROOT, "mcu-pic", "original", "501app_conv_div0002.bin")  # usual copy; not in the repo


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--image", default=IMAGE, help="raw PIC-FW download (309248 B = 604*512); the stock firmware, not in the repo")
    p.add_argument("--corrupt", type=int, default=0, metavar="N", help="send packet N once with a bad checksum")
    p.add_argument("--run", default=os.path.join(ROOT, "emu", "run", "pic-flash"))
    p.add_argument("--image-name", default="renode-denon:1.17.0", help="the Renode docker image (denon/docker)")
    a = p.parse_args()

    src = os.path.abspath(a.image)
    if not os.path.exists(src):
        sys.exit("no such image: %s (pass --image; the stock PIC firmware is not in this repo)" % src)

    run = os.path.abspath(a.run)
    if not run.startswith(os.path.join(ROOT, "emu", "run") + os.sep):
        sys.exit("--run: a directory in emu/run (git-ignored)")
    os.makedirs(run, exist_ok=True)
    path = lambda f: os.path.join(run, f)  # noqa: E731
    for f in ("pic.log", "renode.log"):
        if os.path.exists(path(f)):
            os.remove(path(f))
    # the image may live outside the checkout; the container only sees the mounted ROOT, so stage a copy in the run dir
    image = path("image.bin")
    shutil.copyfile(src, image)

    flash = "spis.denonpic Flash @%s" % image
    if a.corrupt:
        flash += " %d" % a.corrupt
    cmds = [
        "include @" + rig.models_file(),
        'mach create "cr870"',
        "machine LoadPlatformDescription @" + os.path.join(ROOT, "emu/renode/platforms/denon.repl"),
        "cpu IsHalted true",  # no module firmware here: keep the CPU from executing empty RAM (it would abort)
        "spis.denonpic LogFile @" + path("pic.log"),
        flash,
        'emulation RunFor "8"',
        "quit",
    ]
    with open(path("boot.resc"), "w") as f:
        f.write("\n".join(cmds) + "\n")

    subprocess.run(
        ["docker", "run", "--rm", "-v", "%s:%s" % (ROOT, ROOT), "-e", "DOTNET_TieredPGO=0", "--entrypoint", "bash",
         a.image_name, "-c", "cd %s && renode --disable-xwt --console %s > %s 2>&1" % (run, path("boot.resc"), path("renode.log"))],
        stdin=subprocess.DEVNULL, check=False,
    )

    rc = 1
    if os.path.exists(path("pic.log")):
        with open(path("pic.log")) as f:
            for line in f:
                print(line, end="")
                if "PASS" in line:
                    rc = 0
                if "FAIL" in line:
                    rc = 1
    else:
        print("no pic.log -- see", path("renode.log"))
        if os.path.exists(path("renode.log")):
            sys.stderr.write(open(path("renode.log")).read()[-4000:])
    sys.exit(rc)


if __name__ == "__main__":
    main()
