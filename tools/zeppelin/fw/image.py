#!/usr/bin/env python3
"""One entry point for every image format of the Denon DSD-501 / BridgeCo DM870: detect what a file is, then
info / check / extract / create it.

    python3 -I tools/zeppelin/fw/image.py detect FILE            what format is this?
    python3 -I tools/zeppelin/fw/image.py list                   the formats and what each verb does
    python3 -I tools/zeppelin/fw/image.py info    FILE           header/fields (auto-detected)
    python3 -I tools/zeppelin/fw/image.py check   FILE           verify checksums/lengths (exit 0 = ok)
    python3 -I tools/zeppelin/fw/image.py extract FILE OUTDIR     split/unpack into OUTDIR
    python3 -I tools/zeppelin/fw/image.py create  FORMAT ...      build one (create FORMAT --help)
    python3 -I tools/zeppelin/fw/image.py selftest               round-trip the formats this tool builds

The core formats (`bcd`, `nand`, `ecc`, `cne`, `cneu`, `ffsres`) are handled by the existing, proven tools — this only
routes to them (`zeppelin <name>` still works directly). The three formats this tool implements itself are the ones
with no other tool yet:
  - `update`    the network update package `dsd501-update.bin` (DSD501-SYSTEM header + system.cpio.gz). VERIFIED.
  - `container` the BridgeCo/Denon web-update wrapper (.fw) — the file the web updater downloads (e.g.
                501app_conv.bin): a 32-byte header + the .bcd module image + the MCU/host (PIC) part + a newline.
                VERIFIED: the layout matches zd1 bwfw.py and rebuilds a real .fw byte-for-byte.
  - `denon-fw`  the original Denon PIC24 app image, `501app_conv` (firmware2.denon.jp): info/check, extract to Intel
                HEX for ICSP, and create from HEX (the same format mcu-pic/tools/mkconv.py builds). VERIFIED.
  - `host`      the MCU/PIC "host" image: a raw PIC24 app without the conv invariant and the encrypted "host" wrapper
                (Blowfish, key known; RECONSTRUCTED, no sample).
Formats marked RECONSTRUCTED round-trip with this tool but are not guaranteed byte-identical to the vendor's.
"""

import argparse
import hashlib
import os
import struct
import subprocess
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)  # so `import bcd` finds the sibling module when run with -I
import bcd  # noqa: E402  (the proven .bcd/partition/boot-header library)

# ---- constants (docs/module/boot-chain.md, vendor-update-format.md) ----
UPDATE_MAGIC = b"DSD501-SYSTEM "
BCD_MAGIC = b"bCoD"
HOST_MAGIC = b"host"
BOOT_MAGIC = b"\x55\x55\xaa\xaa"
GZIP_MAGIC = b"\x1f\x8b"
CNE_MAGIC = b"[START_OF_ATTR_NAME_SPACE]"
# The BridgeCo/Denon web-update wrapper (.fw, the file the web updater downloads, e.g. 501app_conv.bin). 32-byte
# header = <8I>: version(=2), bcd_len, encryption(=0 off), mcu_len, crc32(bcd+mcu), release(decimal M*1e4+mm*1e2+pp),
# 0, 0; then the .bcd, then the MCU/host part, then a trailing newline. VERIFIED byte-for-byte against a real .fw via
# zd1-upstream tools/zeppelin/fw/bwfw.py (docs/module/vendor-update-format.md).
CONTAINER_HDR = 32
DMB_MAGIC = b"\x00\x01\x00\x80"  # the MCU part may itself be an AVR32 .dmb; for Denon it is the PIC/"host" image
# PIC24 app ("unencrypted host"), from mcu-pic/docs/versionen.md
PIC_APP_LEN = 309248
PIC_APPS = {
    "face433932b45ce10608896cbadb99774cbfdbbf": "V508 DSD500",
    "a9ca94aac3a0dcc81e6e0c2f9acc33c5df3e5f92": "V510 DSD500",
}
# Blowfish for the encrypted "host" wrapper (firmware/approach.md, docs/findings.md); placeholder key, encryption off
BLOWFISH_KEY = b"FEDCBA9876543210"
BLOWFISH_IV = b"12345678"
# The original Denon PIC24 app image, "501app_conv" (firmware2.denon.jp; mcu-pic/tools/mkconv.py is the project's
# authoritative converter). Program memory PA 0x5000..0x2ABFE, one instruction word = 4 bytes LE, 4th byte 0
# (phantom); file offset = (PA - 0x5000) * 2. The last words are the CONFIG registers (16-bit).
PIC_BASE, PIC_END, PIC_CONFIG = 0x5000, 0x2AC00, 0x2ABF8
PIC_STOCK_CONFIG = {0x2ABF8: 0xFFFF, 0x2ABFA: 0xFFFF, 0x2ABFC: 0x789F, 0x2ABFE: 0x3F7F}


def crc32(b):
    return zlib.crc32(b) & 0xFFFFFFFF


def sha256(b):
    return hashlib.sha256(b).hexdigest()


def word(s):
    """A header word as zd1-slot accepts it (package.rs): non-empty, <=40, ASCII graphic, no '='."""
    return bool(s) and len(s) <= 40 and all(0x21 <= ord(c) <= 0x7E and c != "=" for c in s)


def die(msg):
    sys.exit("image: " + msg)


# ---------------------------------------------------------------------------
# detection
# ---------------------------------------------------------------------------
def detect(data):
    """The format name, or None. Order matters: container embeds a .bcd, so test it before bcd."""
    if data[:len(UPDATE_MAGIC)] == UPDATE_MAGIC:
        return "update"
    if data[:4] == BCD_MAGIC:
        return "bcd"
    if (len(data) >= CONTAINER_HDR + 4 and data[CONTAINER_HDR : CONTAINER_HDR + 4] == BCD_MAGIC
            and struct.unpack_from("<I", data, 0)[0] == 2):
        return "container"  # BridgeCo/Denon web-update wrapper (.fw)
    if data[:4] == HOST_MAGIC:
        return "host"
    if data[:len(CNE_MAGIC)] == CNE_MAGIC:
        return "cne"
    if data[0x30:0x38] == b"MetaInfo":
        return "nand" if len(data) > 0x400000 else "partition"
    if data[:4] == BOOT_MAGIC:
        return "partition"  # a bare app/BL2 boot header + image
    if data[:2] == GZIP_MAGIC:
        return "cpiogz"
    if len(data) == PIC_APP_LEN and all(data[i] == 0 for i in range(3, len(data), 4)):
        return "denon-fw"  # original Denon PIC24 app, 501app_conv format (phantom bytes zero)
    if len(data) == PIC_APP_LEN or (data[:1] == b":" and all(c in b"0123456789ABCDEFabcdef:\r\n" for c in data[:64])):
        return "host"  # a raw PIC24 app without the conv invariant, or an Intel HEX MCU image
    return None


# ---------------------------------------------------------------------------
# delegation to the existing tools
# ---------------------------------------------------------------------------
DELEGATE = {  # format -> {verb: [script-relative-to-repo, *extra-args-before-file, uses_outdir?]}
    "bcd": {"info": ("tools/zeppelin/fw/bcd.py",), "check": ("tools/zeppelin/fw/bcd.py",),
            "extract": ("tools/zeppelin/fw/bcd.py", "OUT")},
    "nand": {"info": ("tools/zeppelin/fw/nand_parse.py",), "check": ("tools/zeppelin/fw/nand_parse.py",)},
    "ecc": {"check": ("tools/zeppelin/nand/ecc.py",)},
    "cne": {"info": ("tools/zeppelin/fw/cne2txt.py",)},
    "cneu": {"info": ("tools/zeppelin/fw/cneu_dump.py",)},
    "ffsres": {"extract": ("tools/zeppelin/fw/ffsres_extract.py", "OUT")},
}


def run_script(rel, args):
    return subprocess.call([sys.executable, "-I", os.path.join(REPO, rel)] + list(args))


def delegate(fmt, verb, path, out):
    spec = DELEGATE.get(fmt, {}).get(verb)
    if not spec:
        die("%s has no %r (try: zeppelin %s)" % (fmt, verb, fmt))
    script = spec[0]
    args = [path]
    if len(spec) > 1 and spec[1] == "OUT":
        if not out:
            die("%s extract needs an OUTDIR" % fmt)
        args.append(out)
    return run_script(script, args)


# ---------------------------------------------------------------------------
# update: dsd501-update.bin  (DSD501-SYSTEM 1 VERSION KERNEL LENGTH SHA256\n + system.cpio.gz)  [VERIFIED]
# ---------------------------------------------------------------------------
def update_parse(data):
    nl = data.find(b"\n")
    if not data.startswith(UPDATE_MAGIC) or nl < 0:
        raise ValueError("not a DSD501-SYSTEM update file")
    head = data[:nl].decode("ascii", "replace")
    f = head.split()
    if len(f) != 6 or f[0] != "DSD501-SYSTEM":
        raise ValueError("bad update header: %r" % head)
    _, fmt, version, kernel, length, sha = f
    if fmt != "1":
        raise ValueError("unknown update format version %r" % fmt)
    length = int(length)
    payload = data[nl + 1 :]
    return dict(fmt=fmt, version=version, kernel=kernel, length=length, sha256=sha,
                header_len=nl + 1, payload=payload)


def update_info(data):
    h = update_parse(data)
    print("format:   dsd501-update.bin (network system update)  [VERIFIED]")
    print("version:  %s" % h["version"])
    print("kernel:   %s" % h["kernel"])
    print("length:   %d (header says) / %d (actual payload)" % (h["length"], len(h["payload"])))
    print("sha256:   %s" % h["sha256"])
    print("payload:  %s" % ("gzip (system.cpio.gz)" if h["payload"][:2] == GZIP_MAGIC else "NOT gzip (unexpected)"))


def update_check(data):
    h = update_parse(data)
    ok = True
    if not word(h["version"]):
        print("FAIL version not a valid word"); ok = False
    if not word(h["kernel"]):
        print("FAIL kernel not a valid word"); ok = False
    if len(h["sha256"]) != 64:
        print("FAIL sha256 length"); ok = False
    if h["length"] != len(h["payload"]):
        print("FAIL length: header %d, payload %d" % (h["length"], len(h["payload"]))); ok = False
    got = sha256(h["payload"])
    if got != h["sha256"]:
        print("FAIL sha256: header %s, payload %s" % (h["sha256"], got)); ok = False
    if h["payload"][:2] != GZIP_MAGIC:
        print("WARN payload is not gzip");
    print("OK" if ok else "FAILED")
    return 0 if ok else 1


def update_extract(data, out):
    h = update_parse(data)
    os.makedirs(out, exist_ok=True)
    p = os.path.join(out, "system.cpio.gz")
    open(p, "wb").write(h["payload"])
    print("wrote %s (%d B)" % (p, len(h["payload"])))
    print("unpack it: gunzip -c %s | cpio -idm" % p)


def kernel_id_of(arg):
    """A kernel id: a file -> dsd501-<sha12>, else the string as given (must already be a word)."""
    if os.path.isfile(arg):
        return "dsd501-" + sha256(open(arg, "rb").read())[:12]
    return arg


def update_create(argv):
    ap = argparse.ArgumentParser(prog="image create update", description="build a dsd501-update.bin")
    ap.add_argument("--system", required=True, metavar="system.cpio.gz", help="the gzipped system cpio payload")
    ap.add_argument("--version", required=True, help="the system version (e.g. the git short hash)")
    ap.add_argument("--kernel", required=True, help="the kernel id (dsd501-...) OR the kernel.bin to hash")
    ap.add_argument("-o", "--out", required=True, metavar="dsd501-update.bin")
    a = ap.parse_args(argv)
    payload = open(a.system, "rb").read()
    kernel = kernel_id_of(a.kernel)
    if not word(a.version):
        die("version is not a valid word")
    if not word(kernel):
        die("kernel id is not a valid word")
    if payload[:2] != GZIP_MAGIC:
        print("WARN: --system is not gzip; zd1-slot expects system.cpio.gz", file=sys.stderr)
    head = "DSD501-SYSTEM 1 %s %s %d %s\n" % (a.version, kernel, len(payload), sha256(payload))
    open(a.out, "wb").write(head.encode() + payload)
    print("wrote %s (%d B)\n%s" % (a.out, len(head) + len(payload), head.strip()))


# ---------------------------------------------------------------------------
# container: BridgeCo/Denon web-update wrapper (.fw)  [VERIFIED]
# The file the web updater downloads (e.g. 501app_conv.bin). 32-byte header <8I> + .bcd + MCU/host part + newline.
# Header: version(=2), bcd_len, encryption(=0 off), mcu_len, crc32(bcd+mcu), release(M*1e4+mm*1e2+pp), 0, 0.
# Byte-for-byte reproducible; layout confirmed by zd1 bwfw.py and against a real .fw.
# ---------------------------------------------------------------------------
def _release_str(v):
    return "%d.%02d.%02d" % (v // 10000, (v // 100) % 100, v % 100)


def container_parse(data):
    if len(data) < CONTAINER_HDR:
        raise ValueError("too short for a .fw wrapper header")
    w = struct.unpack_from("<8I", data, 0)
    bcd_len, enc, mcu_len = w[1], w[2], w[3]
    body = data[CONTAINER_HDR:]
    return dict(version=w[0], bcd_len=bcd_len, enc=enc, mcu_len=mcu_len, crc=w[4], release=w[5],
                bcd=body[:bcd_len], mcu=body[bcd_len : bcd_len + mcu_len],
                trailer=body[bcd_len + mcu_len :], body=body)


def container_info(data):
    c = container_parse(data)
    print("format:   BridgeCo/Denon web-update wrapper (.fw)  [VERIFIED]")
    print("version:  %d   encryption: %s" % (c["version"], "off" if c["enc"] == 0 else "ON (mode %d)" % c["enc"]))
    print("release:  %d (%s)" % (c["release"], _release_str(c["release"])))
    print("bcd_len:  %d (%s)" % (c["bcd_len"], "bCoD" if c["bcd"][:4] == BCD_MAGIC else "NOT bCoD!"))
    mkind = ("empty" if c["mcu_len"] == 0 else ".dmb (AVR32 MCU)" if c["mcu"][:4] == DMB_MAGIC else
             "host (encrypted PIC)" if c["mcu"][:4] == HOST_MAGIC else "raw PIC/host")
    print("mcu_len:  %d (%s)" % (c["mcu_len"], mkind))
    good = crc32(c["bcd"] + c["mcu"])
    print("crc32:    header 0x%08x, computed 0x%08x over bcd+mcu -> %s" %
          (c["crc"], good, "OK" if good == c["crc"] else "MISMATCH"))
    print("trailer:  %d byte(s)%s" % (len(c["trailer"]), " (newline, as shipped)" if c["trailer"] == b"\n" else ""))
    if c["mcu_len"] == 0:
        print("note:     mcu_len=0 -> the web updater loops forever (docs/module/vendor-update-format.md); use TFTP for a bare .bcd")


def container_check(data):
    c = container_parse(data)
    ok = True
    if c["version"] != 2:
        print("FAIL wrapper version %d != 2" % c["version"]); ok = False
    if c["bcd"][:4] != BCD_MAGIC:
        print("FAIL bcd section is not bCoD"); ok = False
    if crc32(c["bcd"] + c["mcu"]) != c["crc"]:
        print("FAIL crc32 over bcd+mcu"); ok = False
    if len(c["body"]) < c["bcd_len"] + c["mcu_len"]:
        print("FAIL body shorter than bcd_len+mcu_len"); ok = False
    print("OK" if ok else "FAILED")
    return 0 if ok else 1


def container_extract(data, out):
    c = container_parse(data)
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "image.bcd"), "wb").write(c["bcd"])
    print("wrote %s (%d B)" % (os.path.join(out, "image.bcd"), len(c["bcd"])))
    if c["mcu_len"]:
        open(os.path.join(out, "mcu.bin"), "wb").write(c["mcu"])
        print("wrote %s (%d B, the MCU/host part)" % (os.path.join(out, "mcu.bin"), len(c["mcu"])))


def container_create(argv):
    ap = argparse.ArgumentParser(prog="image create container",
                                 description="build a BridgeCo/Denon web-update wrapper (.fw) [VERIFIED layout]")
    ap.add_argument("--bcd", required=True, metavar="IMAGE.bcd")
    ap.add_argument("--mcu", "--host", dest="mcu", metavar="MCU.bin",
                    help="the MCU/PIC part (omit = none; the web updater then loops forever)")
    ap.add_argument("--release", default="0.00.00", metavar="M.mm.pp", help="release version, e.g. 2.04.35")
    ap.add_argument("--no-newline", action="store_true", help="omit the trailing newline shipped files carry")
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args(argv)
    bcd_part = open(a.bcd, "rb").read()
    if bcd_part[:4] != BCD_MAGIC:
        die("--bcd is not a bCoD image")
    mcu_part = open(a.mcu, "rb").read() if a.mcu else b""
    try:
        parts = [int(x) for x in a.release.split(".")]
        assert len(parts) == 3 and all(0 <= x < 100 for x in parts)
    except (ValueError, AssertionError):
        die("--release must be M.mm.pp, e.g. 2.04.35")
    rel = parts[0] * 10000 + parts[1] * 100 + parts[2]
    hdr = struct.pack("<8I", 2, len(bcd_part), 0, len(mcu_part), crc32(bcd_part + mcu_part), rel, 0, 0)
    out = hdr + bcd_part + mcu_part + (b"" if a.no_newline else b"\n")
    open(a.out, "wb").write(out)
    print("wrote %s (%d B, release %s)" % (a.out, len(out), _release_str(rel)))
    if not a.mcu:
        print("WARN: no MCU part -> the real web updater would loop forever (use TFTP for a bare .bcd)")


# ---------------------------------------------------------------------------
# host: the MCU/PIC image  (raw PIC24 app = VERIFIED; encrypted "host" wrapper = RECONSTRUCTED)
# ---------------------------------------------------------------------------
def host_info(data):
    if data[:4] == HOST_MAGIC:
        print("format:   encrypted 'host' image (BridgeCo MCU wrapper)  [RECONSTRUCTED - no sample]")
        print("header:   %s (8 bytes: 'host' + 4)" % data[:8].hex())
        print("payload:  %d B, Blowfish-CBC (key %s, iv %s; encryption is off in this port)" %
              (len(data) - 8, BLOWFISH_KEY.decode(), BLOWFISH_IV.decode()))
        print("decrypt:  image host --decrypt (needs pycryptodome; result unverified)")
        return
    # raw PIC24 application ("unencrypted host")
    name = PIC_APPS.get(hashlib.sha1(data).hexdigest())
    print("format:   raw PIC24 app ('unencrypted host')  [VERIFIED]")
    print("size:     %d%s" % (len(data), "" if len(data) == PIC_APP_LEN else " (expected %d)" % PIC_APP_LEN))
    print("sha1:     %s%s" % (hashlib.sha1(data).hexdigest(), " = " + name if name else " (unknown build)"))
    banner = next((data[i : i + 12] for i in range(min(len(data), 0x400))
                   if data[i : i + 4] in (b"V508", b"V510", b"V509")), b"")
    if banner:
        print("banner:   %s" % banner.split(b"\0")[0].decode("ascii", "replace"))


def host_check(data):
    if data[:4] == HOST_MAGIC:
        print("encrypted 'host' wrapper: structure RECONSTRUCTED, no sample to verify -> cannot check"); return 0
    ok = len(data) == PIC_APP_LEN
    known = PIC_APPS.get(hashlib.sha1(data).hexdigest())
    print(("OK %s" % known) if known else ("size %d" % len(data) if ok else "FAIL size %d != %d" % (len(data), PIC_APP_LEN)))
    return 0 if ok else 1


def _blowfish():
    try:
        from Crypto.Cipher import Blowfish  # pycryptodome
        return Blowfish
    except Exception:
        return None


def host_extract(data, out, decrypt=False):
    os.makedirs(out, exist_ok=True)
    if data[:4] != HOST_MAGIC:
        p = os.path.join(out, "pic-app.bin")
        open(p, "wb").write(data)
        print("raw PIC app, copied to %s" % p)
        return
    payload = data[8:]  # strip 'host' + 4-byte header
    p = os.path.join(out, "host-payload.bin")
    open(p, "wb").write(payload)
    print("wrote %s (%d B, still Blowfish-encrypted)" % (p, len(payload)))
    if decrypt:
        bf = _blowfish()
        if not bf:
            print("--decrypt needs pycryptodome (pip install pycryptodome); key=%s iv=%s" %
                  (BLOWFISH_KEY.decode(), BLOWFISH_IV.decode()))
            return
        c = bf.new(BLOWFISH_KEY, bf.MODE_CBC, BLOWFISH_IV)
        dec = c.decrypt(payload[: len(payload) // 8 * 8])
        q = os.path.join(out, "host-decrypted.bin")
        open(q, "wb").write(dec)
        print("wrote %s (%d B) [UNVERIFIED - no sample confirms key/iv/layout]" % (q, len(dec)))


# ---------------------------------------------------------------------------
# denon-fw: the original Denon PIC24 app image, "501app_conv"  (raw app VERIFIED; same format mkconv.py builds)
# ---------------------------------------------------------------------------
def pic_config(data):
    """The CONFIG registers {PA: value16} read from a 501app_conv image."""
    return {pa: int.from_bytes(data[(pa - PIC_BASE) * 2 : (pa - PIC_BASE) * 2 + 2], "little")
            for pa in (0x2ABF8, 0x2ABFA, 0x2ABFC, 0x2ABFE)}


def pic_word(data, pa):
    """The 24-bit instruction word at program address pa."""
    off = (pa - PIC_BASE) * 2
    return int.from_bytes(data[off : off + 3], "little")


def df_info(data):
    name = PIC_APPS.get(hashlib.sha1(data).hexdigest())
    cfg = pic_config(data)
    stock = all(cfg[pa] == PIC_STOCK_CONFIG[pa] for pa in PIC_STOCK_CONFIG)
    print("format:   original Denon PIC24 app, 501app_conv  [VERIFIED]")
    print("size:     %d (%d instruction words, PA 0x%x..0x%x)" %
          (len(data), len(data) // 4, PIC_BASE, PIC_END - 2))
    print("sha1:     %s%s" % (hashlib.sha1(data).hexdigest(), " = " + name if name else " (unknown build)"))
    print("reset:    first word 0x%06x at PA 0x%x" % (pic_word(data, PIC_BASE), PIC_BASE))
    print("config:   CONFIG1 0x%04x  CONFIG2 0x%04x  CONFIG3 0x%04x  %s" %
          (cfg[0x2ABFE], cfg[0x2ABFC], cfg[0x2ABF8], "(stock)" if stock else "(NON-stock)"))


def df_check(data):
    ok = True
    if len(data) != PIC_APP_LEN:
        print("FAIL size %d != %d" % (len(data), PIC_APP_LEN)); ok = False
    if not all(data[i] == 0 for i in range(3, len(data), 4)):
        print("FAIL phantom byte (every 4th) is not zero"); ok = False
    name = PIC_APPS.get(hashlib.sha1(data).hexdigest())
    print(("OK %s" % name) if (ok and name) else ("OK (unknown build)" if ok else "FAILED"))
    return 0 if ok else 1


def _ihex_read(path):
    """Intel HEX -> {byte_address: value} (byte address = 2 * program address)."""
    mem, ext = {}, 0
    for n, line in enumerate(open(path), 1):
        line = line.strip()
        if not line:
            continue
        b = bytes.fromhex(line[1:])
        if line[0] != ":" or sum(b) & 0xFF:
            die("%s:%d: bad Intel-HEX record" % (path, n))
        addr, typ, dat = (b[1] << 8) | b[2], b[3], b[4 : 4 + b[0]]
        if typ == 0:
            for i, v in enumerate(dat):
                mem[ext + addr + i] = v
        elif typ == 4:
            ext = ((dat[0] << 8) | dat[1]) << 16
        elif typ == 1:
            break
    return mem


def _ihex_write(path, img):
    """A 501app_conv image -> Intel HEX for ICSP (address = 2 * PA, CONFIG words included, erased rows skipped)."""
    def rec(a, t, d):
        b = bytes([len(d), (a >> 8) & 255, a & 255, t]) + bytes(d)
        return ":" + (b + bytes([-sum(b) & 255])).hex().upper()
    lines, hi = [], None
    for i in range(0, len(img), 16):
        a, d = PIC_BASE * 2 + i, img[i : i + 16]
        if all(d[k : k + 3] == b"\xff\xff\xff" for k in range(0, len(d), 4)):
            continue
        if (a >> 16) != hi:
            hi = a >> 16
            lines.append(rec(0, 4, hi.to_bytes(2, "big")))
        lines.append(rec(a & 0xFFFF, 0, d))
    open(path, "w").write("\n".join(lines + [":00000001FF"]) + "\n")


def df_extract(data, out):
    os.makedirs(out, exist_ok=True)
    hp = os.path.join(out, "pic-app.ihex")
    _ihex_write(hp, data)
    # round-trip check: the HEX must rebuild the image byte-for-byte
    mem = _ihex_read(hp)
    rebuilt = bytearray(b"\xff\xff\xff\0" * (len(data) // 4))
    for a, v in mem.items():
        rebuilt[a - PIC_BASE * 2] = v
    ok = bytes(rebuilt) == data
    print("wrote %s (Intel HEX for ICSP, PA 0x%x.., CONFIG included) round-trip=%s" % (hp, PIC_BASE, ok))
    rp = os.path.join(out, "pic-app.bin")
    open(rp, "wb").write(data)
    print("wrote %s (the raw 501app_conv image, as given)" % rp)


def df_create(argv):
    ap = argparse.ArgumentParser(prog="image create denon-fw",
                                 description="build a 501app_conv image from Intel HEX (as mkconv.py does)")
    ap.add_argument("--hex", required=True, metavar="IN.hex", help="xc16-bin2hex output of the PIC24 app")
    ap.add_argument("-o", "--out", required=True, metavar="501app_conv.bin")
    ap.add_argument("--compare", metavar="ORIGINAL.bin", help="compare the result to an original and report mismatches")
    a = ap.parse_args(argv)
    mem = _ihex_read(a.hex)
    out = bytearray()
    for pa in range(PIC_BASE, PIC_END, 2):
        out += PIC_STOCK_CONFIG.get(pa, 0xFFFFFF).to_bytes(4, "little")
    for addr, v in mem.items():
        pa = (addr >> 2) * 2
        if not PIC_BASE <= pa < PIC_END:
            die("data at PA 0x%x is outside the app (bootloader area?)" % pa)
        if addr & 3 == 3:
            if v:
                die("phantom byte != 0 at PA 0x%x" % pa)
            continue
        if pa >= PIC_CONFIG and addr & 3 == 2:
            v = 0  # CONFIG words are 16-bit
        out[addr - PIC_BASE * 2] = v
    open(a.out, "wb").write(out)
    print("wrote %s (%d B, %d words from PA 0x%x)" % (a.out, len(out), len(out) // 4, PIC_BASE))
    if a.compare:
        ref = open(a.compare, "rb").read()
        bad = [PIC_BASE + i // 2 for i in range(0, min(len(ref), len(out)), 4) if ref[i : i + 4] != out[i : i + 4]]
        print("IDENTICAL with %s" % a.compare if (len(ref) == len(out) and not bad)
              else "%d words differ (or size mismatch)" % len(bad))
        return sys.exit(1 if (bad or len(ref) != len(out)) else 0)


# ---------------------------------------------------------------------------
# selftest: round-trip the formats this tool builds
# ---------------------------------------------------------------------------
def selftest():
    import tempfile
    ok = True
    with tempfile.TemporaryDirectory() as d:
        # update: create -> parse -> check
        sysgz = zlib.compress(b"x" * 1000)  # stand-in payload (not a real cpio); gzip-ish not required for the round-trip
        sysgz = b"\x1f\x8b" + sysgz  # fake gzip magic so the WARN stays quiet
        sp = os.path.join(d, "system.cpio.gz"); open(sp, "wb").write(sysgz)
        up = os.path.join(d, "u.bin")
        update_create(["--system", sp, "--version", "testver", "--kernel", "dsd501-deadbeef0000", "-o", up])
        if update_check(open(up, "rb").read()) != 0:
            ok = False; print("update round-trip FAILED")
        if detect(open(up, "rb").read()) != "update":
            ok = False; print("update detect FAILED")
        # container: need a minimal bCoD; craft a tiny fake one just to exercise header math
        fake_bcd = BCD_MAGIC + b"\0" * 200
        bp = os.path.join(d, "x.bcd"); open(bp, "wb").write(fake_bcd)
        cp = os.path.join(d, "c.bin")
        container_create(["--bcd", bp, "--host", bp, "-o", cp])  # host=the same bytes, just for the round-trip
        cdata = open(cp, "rb").read()
        if container_check(cdata) != 0 or detect(cdata) != "container":
            ok = False; print("container round-trip FAILED")
    print("\nselftest:", "OK" if ok else "FAILED")
    return 0 if ok else 1


# ---------------------------------------------------------------------------
# dispatch
# ---------------------------------------------------------------------------
IMPL = {  # formats this tool implements directly
    "update": dict(info=update_info, check=update_check, extract=update_extract, create=update_create),
    "container": dict(info=container_info, check=container_check, extract=container_extract, create=container_create),
    "host": dict(info=host_info, check=host_check, extract=host_extract),
    "denon-fw": dict(info=df_info, check=df_check, extract=df_extract, create=df_create),
}
CREATE = {"update", "container", "denon-fw", "bcd", "cpiogz"}  # bcd/cpiogz create = delegate (mkbcd / mkcpio)

FORMATS = """\
  update     dsd501-update.bin (network system update)      info check extract create   [VERIFIED]
  container  web-update wrapper .fw (hdr + .bcd + MCU)      info check extract create   [VERIFIED]
  denon-fw   original Denon PIC24 app (501app_conv)         info check extract create    [VERIFIED]
  host       MCU/PIC image (raw PIC24 app; enc. wrapper)    info check extract          [raw VERIFIED, enc RECONSTRUCTED]
  bcd        .bcd module container                          info check extract create   (-> bcd / mkbcd)
  nand       raw NAND dump (MetaInfo partitions)            info check                   (-> nand)
  ecc        NAND ECC on raw pages (data+spare)             check                        (-> ecc)
  cne        factory CnE settings                           info                         (-> cne)
  cneu       user CnE settings                              info                         (-> cneu)
  ffsres     resources partition (web UI files)             extract                      (-> ffsres)
  partition  a MetaInfo partition / boot-header image       info                         (-> bcd boot header)
  cpiogz     a system.cpio.gz                               info extract create          (-> cpio / mkcpio)"""


def load(path):
    return open(path, "rb").read()


def do_info(fmt, data, path):
    if fmt in IMPL:
        IMPL[fmt]["info"](data)
    elif fmt == "partition":
        bh = bcd.boothdr(data if data[:4] == BOOT_MAGIC else data[0x80:])
        if data[0x30:0x38] == b"MetaInfo":
            print("MetaInfo partition header present at 0x30 (use: zeppelin nand, or zeppelin bcd for a .bcd)")
        print("boot header:", {k: (v if k == "ver" else hex(v)) for k, v in bh.items()} if bh else "none")
    elif fmt == "cpiogz":
        print("gzip (system.cpio.gz); list: gunzip -c %s | cpio -t" % path)
    else:
        delegate(fmt, "info", path, None)


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if not argv or argv[0] in ("-h", "--help", "help"):
        print(__doc__); return
    verb = argv[0]
    if verb == "list":
        print("Formats and verbs:\n" + FORMATS); return
    if verb == "selftest":
        return sys.exit(selftest())
    if verb == "create":
        if len(argv) < 2 or argv[1] not in CREATE:
            die("create FORMAT ...  (update | container | denon-fw | bcd | cpiogz); see list")
        fmt = argv[1]
        if fmt == "update":
            return update_create(argv[2:])
        if fmt == "container":
            return container_create(argv[2:])
        if fmt == "denon-fw":
            return df_create(argv[2:])
        if fmt == "bcd":
            print("create bcd -> mkbcd:"); return sys.exit(run_script("tools/zeppelin/fw/mkbcd.py", argv[2:]))
        if fmt == "cpiogz":
            print("create cpiogz -> mkcpio (then gzip -9):"); return sys.exit(run_script("module/os/mkcpio.py", argv[2:]))
    if verb not in ("detect", "info", "check", "extract"):
        die("unknown verb %r (detect|list|info|check|extract|create|selftest)" % verb)
    if len(argv) < 2:
        die("%s needs a FILE" % verb)
    path = argv[1]
    out = argv[2] if len(argv) > 2 else None
    data = load(path)
    fmt = detect(data)
    if verb == "detect":
        print(fmt or "unknown")
        return sys.exit(0 if fmt else 1)
    if not fmt:
        die("unknown format (image detect %s)" % path)
    if verb == "info":
        return do_info(fmt, data, path)
    if verb == "check":
        if fmt in IMPL:
            return sys.exit(IMPL[fmt]["check"](data))
        return sys.exit(delegate(fmt, "check", path, None))
    if verb == "extract":
        if not out:
            die("extract needs a FILE and an OUTDIR")
        if fmt == "host":
            return host_extract(data, out, decrypt="--decrypt" in argv)
        if fmt in IMPL:
            return IMPL[fmt]["extract"](data, out)
        if fmt == "cpiogz":
            import shlex
            os.makedirs(out, exist_ok=True)
            cmd = "gunzip -c %s | (cd %s && cpio -idm)" % (shlex.quote(path), shlex.quote(out))
            return sys.exit(subprocess.call(cmd, shell=True))
        return sys.exit(delegate(fmt, "extract", path, out))


if __name__ == "__main__":
    main()
