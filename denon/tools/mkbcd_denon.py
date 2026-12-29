#!/usr/bin/env python3
"""Build a flashable Denon DSD-501 .bcd whose app partition runs a custom stage2 payload.

Thin Denon wrapper around zd1's tools/zeppelin/fw/mkbcd.py build(): substitutes the Denon's own stage-1
preloader (board-specific, extracted from the device dump) and the Denon HWID (0xBD). The Denon BL2 checks
CRC-32 (header + each section) + HWID against PersParam (overridable in the expert web updater); NO signature
(re/org-firmware-dump-befunde.md). So a .bcd with correct CRCs + HWID 0xBD installs over the BL2 web updater.

Usage:
  python3 -I mkbcd_denon.py PAYLOAD.bin OUT.bcd      # PAYLOAD = our module-OS stage2 @0x60008000
  python3 -I mkbcd_denon.py --selftest              # rebuild the Denon app's boot header from the dump,
                                                    # must reproduce the original checksums and the stock .bcd

The header values (model 0x58, build 9289, date) are those the device's own partitions carry. Section 1 (factory
CnE) and section 2 (resources) come from the user's own NAND dump in ../../../backup/firmware (kept out of git) and
go back unchanged: a .bcd always describes all three partitions, and an empty section can leave its partition empty.
--without-dump builds one with both empty, for the emulator only.

The selftest rebuilds the stock .bcd from the dump's parts and compares it, byte for byte, with the one the dump's
own, independent builder made (backup/tools/mkdenonbcd.py).

WARNING: the output is flashable. Keep BL2 reachable (serial menu "Mark Image as invalid", rescue strap)
and a NAND backup before flashing. Never erase BL1 (block 0) or BL2 (0xA0000).
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(REPO, "tools"))
from zeppelin.fw import mkbcd  # noqa: E402  (zd1's builder: build(), boot_header(), fletcher_dm870, crc32)

# Denon DSD-501, from the device dump (re/org-firmware-dump-befunde.md):
HWID = 0xBD                     # PersParam HWID; the stock app's build
SWVER = 0x2449                 # 9289 (B&W's is 0x2398 = 9112); not enforced by BL2
MODEL = 0x58                   # the partitions' MetaInfo (B&W's is 0x69)
WORD_24 = 0                    # B&W's 0x0007F510 isn't the Denon's
DATE = "20130627072016"        # the partitions' MetaInfo, 14 digits
DUMP = os.path.join(REPO, "..", "backup", "firmware")  # the user's dump (gitignored)
APP_DUMP = os.path.join(DUMP, "fw-app-0x240000.bin")
CNE_DUMP = os.path.join(DUMP, "fw-cne-0x040000.bin")
RES_DUMP = os.path.join(DUMP, "fw-resources-0xc40000.bin")
STOCK_BCD = os.path.join(DUMP, "denon-dsd501-stock.bcd")
RES_SIZES = (0xD528, 0x30D660, 0x3DE8)  # the resource partition's three containers (its entry table)
PRELOADER = os.path.join(HERE, "..", "blobs", "denon_preloader.bin")  # committed board stage-1


def denon_app_parts(path):
    """The Denon app partition's (boot-header-first) stage1 preloader and stage2, as mkbcd.build() wants them."""
    d = open(path, "rb").read()
    stage1_words = struct.unpack_from("<I", d, 0x10)[0]          # boot header +0x10
    s2load, s2nand, s2len = struct.unpack_from("<3I", d, 0x20)   # +0x20 load, +0x24 nand, +0x28 len
    stage1 = d[0x40 : 0x18 + stage1_words * 8]                   # like mkbcd.template()
    stage2 = d[mkbcd.STAGE2_OFF : mkbcd.STAGE2_OFF + s2len]
    orig_s1_crc = struct.unpack_from("<I", d, 0x14)[0]
    orig_s2_chk = struct.unpack_from("<I", d, 0x2C)[0]
    return stage1, stage2, orig_s1_crc, orig_s2_chk


def dump_parts():
    """The device's own factory CnE and resource containers."""
    cne, res = open(CNE_DUMP, "rb").read(), open(RES_DUMP, "rb").read()
    if len(res) != sum(RES_SIZES) or not cne:
        raise ValueError("the dump's CnE or resources aren't the ones expected")
    out, o = [], 0
    for n in RES_SIZES:
        out.append(res[o : o + n])
        o += n
    return cne, out


def build_denon(payload, cne=b"", resources=(), stage1=None):
    if stage1 is None:
        stage1 = open(PRELOADER, "rb").read()
    return mkbcd.build(
        stage1, payload, cne, list(resources), HWID, DATE, model=MODEL, swver=SWVER, word_24=WORD_24
    )


def selftest():
    stage1, stage2, orig_s1_crc, orig_s2_chk = denon_app_parts(APP_DUMP)
    # 1) our Fletcher over the Denon stage2 must equal the original boot header's stage2 checksum
    chk = mkbcd.fletcher_dm870(stage2)
    ok_chk = chk == orig_s2_chk
    print("stage2 Fletcher: ours=0x%08x  orig=0x%08x  %s" % (chk, orig_s2_chk, "OK" if ok_chk else "MISMATCH"))
    # 2) our boot header over the same stage1+stage2 must reproduce the original stage1 CRC (at +0x14)
    bh = mkbcd.boot_header(stage1, stage2, mkbcd.LAYOUT[0][0])
    our_s1_crc = struct.unpack_from("<I", bh, 0x14)[0]
    ok_crc = our_s1_crc == orig_s1_crc
    print("stage1 CRC32:    ours=0x%08x  orig=0x%08x  %s" % (our_s1_crc, orig_s1_crc, "OK" if ok_crc else "MISMATCH"))
    # 3) the full app section (boot header + stage2) must be byte-identical to the dump's app partition data
    app = bh + stage2 + b"\0" * (-len(stage2) % 4)
    orig = open(APP_DUMP, "rb").read()
    ident = app[: len(orig)] == orig[: len(app)]
    print("app section byte-identical to the dump:", ident)
    # 4) the whole stock .bcd, with the committed preloader, against the independent builder's
    whole = build_denon(stage2, *dump_parts()) == open(STOCK_BCD, "rb").read()
    print("stock .bcd byte-identical:", whole)
    ok = ok_chk and ok_crc and ident and whole
    print("SELFTEST", "PASS" if ok else "FAIL")
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("payload", nargs="?", metavar="PAYLOAD.bin")
    ap.add_argument("out", nargs="?", metavar="OUT.bcd")
    ap.add_argument("--without-dump", action="store_true", help="empty CnE and resources: for the emulator, not to flash")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        sys.exit(0 if selftest() else 1)
    if not a.payload or not a.out:
        ap.error("PAYLOAD.bin and OUT.bcd (or --selftest)")
    cne, resources = (b"", []) if a.without_dump else dump_parts()
    out = build_denon(open(a.payload, "rb").read(), cne, resources)
    open(a.out, "wb").write(out)
    print("wrote %s (0x%x bytes), HWID 0x%02x, swver 0x%x" % (a.out, len(out), HWID, SWVER))


if __name__ == "__main__":
    main()
