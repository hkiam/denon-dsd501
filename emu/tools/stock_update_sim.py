#!/usr/bin/env python3
"""stock_update_sim.py -- a complete firmware update on an UNMODIFIED Denon, over the stock web-upload path, emulated.

The stock Denon module firmware runs a small HTTP updater (the app's FwUpdater, `formPrepareFirmwareUpdateHandler`).
POST it a complete vendor `.fw` container and it does two things:

  1. the MODULE part -- the module `.bcd` inside the container -- is staged into NAND the way BL2's flasher leaves it
     (`tools/zeppelin/fw/bcd.py: install`, the same install `bcdinstall.py` checked byte-exact against a real BL2 burn);
  2. the PIC part -- the raw PIC24 app inside the container -- is pushed to the companion PIC over the two chip-to-chip
     links: the PIC asks for packet n by writing SPI register 0x9F, the module answers over UART2, the PIC checks a
     16-bit sum and stages it into external flash, and after the last packet writes boot flag 0x456 to 0x50FE and jumps
     to 0x0200 (its bootloader then copies the staged image into internal flash). See emu/tools/pic_update_sim.py.

This models BOTH of those from the reverse-engineered firmware (`tools/zeppelin/fw/{image,bcd}.py`,
`mcu-pic/src/{console,board,extflash,bootflag}.c`), drives them with a real complete `.fw`, and verifies that BOTH
parts land byte-exact -- an unmodified Denon, a complete firmware, over the stock updater, including the PIC part.

It is a self-contained protocol/format check: it does not run the stock ARM binary or Renode (this environment has no
nix/Renode to build and boot the stock image). A PASS means the container, the module install and the PIC transfer are
internally consistent and byte-exact; it is not a claim about the real unit. For the real stock firmware in Renode see
emu/README.md (PIC firmware update, "Next layer").

Usage:
    # build the complete .fw from the stock parts and run the whole update:
    python3 -I emu/tools/stock_update_sim.py --bcd app_DMP.bcd --pic 501app_conv_div0002.bin
    # or feed a prebuilt container (image create container ...):
    python3 -I emu/tools/stock_update_sim.py --fw complete.fw
    # also run the real NAND install and verify each module section landed byte-exact:
    python3 -I emu/tools/stock_update_sim.py --bcd app_DMP.bcd --pic PIC.bin --nand factory_nand.bin

The module `.bcd` and the PIC image are the stock Denon firmware -- vendor artifacts, not part of this repo; pass paths.
"""

import argparse
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)  # pic_update_sim
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))  # zeppelin.fw

import pic_update_sim  # noqa: E402
from zeppelin.fw import bcd, image  # noqa: E402

PART_HDR = 0x80  # bcd.py: data lands at partition + 0x80


def build_fw(bcd_path, pic_path, release):
    """image create container: a 32-byte header + module .bcd + PIC part + newline."""
    out = tempfile.NamedTemporaryFile(prefix="complete-", suffix=".fw", delete=False).name
    image.container_create(["--bcd", bcd_path, "--mcu", pic_path, "--release", release, "-o", out])
    return out


def check_module(fw_bcd, in_bcd, nand_path):
    """The module part: the container carries the exact module image; its sections' CRCs hold; and -- if a NAND is
    given -- bcd.install lands every section's data byte-exact where BL2 puts it."""
    problems = []
    if fw_bcd != in_bcd:
        problems.append("module .bcd in the container != input .bcd")
    try:
        secs = bcd.sections(fw_bcd)  # raises on a bad header/section CRC or not-three-sections
    except Exception as ex:
        return ["module .bcd invalid: %s" % ex], None
    def role(nand):  # the role follows the NAND address, not the section index
        return {0x240000: "app (boot image)", 0xC40000: "ffs_resources", 0: "factory CnE"}.get(nand, "?")
    print("  module .bcd: %d bytes, 3 sections, header+section CRCs OK" % len(fw_bcd))
    for s in secs:
        print("    section %d %-16s %d bytes -> NAND 0x%06x" % (s["idx"], role(s["nand"]), s["size"], s["nand"]))
    if nand_path:
        nand = bytearray(open(nand_path, "rb").read())
        bcd.install(nand, fw_bcd)
        for s in secs:
            if s["nand"] == 0:  # factory CnE: BL2 erases user settings instead of writing
                continue
            at = s["nand"] + PART_HDR
            if bytes(nand[at : at + s["size"]]) != s["data"]:
                problems.append("section %d data did not land byte-exact at 0x%06x" % (s["idx"], at))
        if not problems:
            print("  installed into NAND: app + ffs_resources data byte-exact at partition+0x80")
    else:
        print("  (no --nand: install byte-exactness is proven separately by bcdinstall.py vs a real BL2 burn)")
    return problems, secs


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--fw", help="a prebuilt complete .fw container")
    ap.add_argument("--bcd", help="module .bcd (stock app_DMP.bcd) -- build the .fw from this + --pic")
    ap.add_argument("--pic", help="PIC image (stock 501app_conv_div0002.bin), raw 309248 B")
    ap.add_argument("--nand", help="also run bcd.install into this NAND and verify sections landed byte-exact")
    ap.add_argument("--release", default="2.04.35", help="release version for a built container (default 2.04.35)")
    ap.add_argument("--corrupt", type=int, metavar="N", help="send PIC packet N once with a bad checksum (retry path)")
    ap.add_argument("--verbose", action="store_true")
    a = ap.parse_args()

    built = None
    if a.fw:
        fw_path = a.fw
        in_bcd = in_pic = None
    else:
        if not (a.bcd and a.pic):
            ap.error("pass --fw, or both --bcd and --pic")
        for p in (a.bcd, a.pic):
            if not os.path.exists(p):
                sys.exit("no such file: %s" % p)
        in_bcd = open(a.bcd, "rb").read()
        in_pic = open(a.pic, "rb").read()
        fw_path = built = build_fw(a.bcd, a.pic, a.release)
    if not os.path.exists(fw_path):
        sys.exit("no such .fw: %s" % fw_path)

    try:
        data = open(fw_path, "rb").read()
        if not image.detect(data):
            sys.exit("not a Denon web-update .fw container: %s" % fw_path)
        c = image.container_parse(data)
        print("=== uploaded container (.fw) ===")
        print("  release %s, encryption %s, %d bytes (module %d + PIC %d + header/trailer)"
              % (image._release_str(c["release"]), "off" if c["enc"] == 0 else "ON",
                 len(data), c["bcd_len"], c["mcu_len"]))
        from zlib import crc32
        crc_ok = crc32(c["bcd"] + c["mcu"]) == c["crc"]
        print("  CRC32 over module+PIC: %s" % ("OK" if crc_ok else "MISMATCH"))
        if c["mcu_len"] == 0:
            sys.exit("FAIL: container has no PIC part (mcu_len=0); the stock web updater would loop forever")

        problems = []
        if not crc_ok:
            problems.append("container CRC32 mismatch")

        print("\n=== module part: staged into NAND (FwUpdater / BL2 install) ===")
        mp, _ = check_module(c["bcd"], in_bcd if in_bcd is not None else c["bcd"], a.nand)
        problems += mp

        print("\n=== PIC part: pushed to the PIC (register 0x9F / UART2) ===")
        pic = c["mcu"]
        if in_pic is not None and pic != in_pic:
            problems.append("PIC part in the container != input PIC image")
        rc = pic_update_sim.run(pic, corrupt_once=a.corrupt, verbose=a.verbose)
        if rc != 0:
            problems.append("PIC transfer FAILED")

        print("\n=== result ===")
        if problems:
            for p in problems:
                print("FAIL: " + p)
            sys.exit(1)
        print("PASS: unmodified Denon, complete firmware over the stock web updater -- module part staged byte-exact "
              "and PIC part transferred + staged byte-exact (PIC would enter its bootloader)")
        sys.exit(0)
    finally:
        if built and os.path.exists(built):
            os.remove(built)


if __name__ == "__main__":
    main()
