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
  - `container` the Denon web-updater container (28-byte header + .bcd + host/PIC). RECONSTRUCTED from RE
                (docs/module/vendor-update-format.md): the field *values* (bcd length, host length, CRC32 over both)
                are confirmed, the byte *order* inside the 28-byte header is a best guess — no vendor sample exists.
  - `host`      the MCU/PIC "host" image: the raw PIC24 app (V508/V510, VERIFIED) and the encrypted "host" wrapper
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
CONTAINER_HDR = 28  # type, bcd-len, host-len, crc32(bcd+host), 12 reserved
# PIC24 app ("unencrypted host"), from mcu-pic/CHANGELOG.md
PIC_APP_LEN = 309248
PIC_APPS = {
    "face433932b45ce10608896cbadb99774cbfdbbf": "V508 DSD500",
    "a9ca94aac3a0dcc81e6e0c2f9acc33c5df3e5f92": "V510 DSD500",
}
# Blowfish for the encrypted "host" wrapper (firmware/approach.md, docs/findings.md); placeholder key, encryption off
BLOWFISH_KEY = b"FEDCBA9876543210"
BLOWFISH_IV = b"12345678"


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
    if len(data) >= CONTAINER_HDR + 4 and data[CONTAINER_HDR : CONTAINER_HDR + 4] == BCD_MAGIC:
        return "container"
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
    if len(data) == PIC_APP_LEN or (data[:1] == b":" and all(c in b"0123456789ABCDEFabcdef:\r\n" for c in data[:64])):
        return "host"  # raw PIC24 app, or Intel HEX MCU image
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
# container: Denon web-updater  (28-byte header + .bcd + host/PIC)  [RECONSTRUCTED]
# Header layout (best reconstruction; values confirmed from RE, byte order a guess):
#   +0x00 u32 type   +0x04 u32 bcd_len   +0x08 u32 host_len   +0x0C u32 crc32(bcd+host)   +0x10 12 bytes reserved
# ---------------------------------------------------------------------------
def container_parse(data):
    if len(data) < CONTAINER_HDR:
        raise ValueError("too short for a container header")
    typ, bcd_len, host_len, crc = struct.unpack_from("<4I", data, 0)
    body = data[CONTAINER_HDR:]
    bcd_part = body[:bcd_len]
    host_part = body[bcd_len : bcd_len + host_len]
    return dict(type=typ, bcd_len=bcd_len, host_len=host_len, crc=crc,
                bcd=bcd_part, host=host_part, body=body)


def container_info(data):
    c = container_parse(data)
    print("format:   Denon web-updater container  [RECONSTRUCTED - byte order of the 28-byte header unverified]")
    print("type:     %d" % c["type"])
    print("bcd_len:  %d (%s)" % (c["bcd_len"], "bCoD" if c["bcd"][:4] == BCD_MAGIC else "NOT bCoD!"))
    print("host_len: %d (%s)" % (c["host_len"], "host" if c["host"][:4] == HOST_MAGIC else
                                 ("empty" if c["host_len"] == 0 else "raw/unencrypted")))
    good = crc32(c["bcd"] + c["host"])
    print("crc32:    header 0x%08x, computed 0x%08x over bcd+host -> %s" %
          (c["crc"], good, "OK" if good == c["crc"] else "MISMATCH"))
    if c["host_len"] == 0:
        print("note:     host_len=0 -> the web updater hangs (docs/module/vendor-update-format.md); use TFTP for a bare .bcd")


def container_check(data):
    c = container_parse(data)
    ok = True
    if c["bcd"][:4] != BCD_MAGIC:
        print("FAIL bcd section is not bCoD"); ok = False
    if crc32(c["bcd"] + c["host"]) != c["crc"]:
        print("FAIL crc32 over bcd+host"); ok = False
    if len(c["body"]) < c["bcd_len"] + c["host_len"]:
        print("FAIL body shorter than bcd_len+host_len"); ok = False
    print("OK" if ok else "FAILED")
    return 0 if ok else 1


def container_extract(data, out):
    c = container_parse(data)
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, "image.bcd"), "wb").write(c["bcd"])
    print("wrote %s (%d B)" % (os.path.join(out, "image.bcd"), len(c["bcd"])))
    if c["host_len"]:
        open(os.path.join(out, "host.bin"), "wb").write(c["host"])
        print("wrote %s (%d B)" % (os.path.join(out, "host.bin"), len(c["host"])))


def container_create(argv):
    ap = argparse.ArgumentParser(prog="image create container",
                                 description="build a Denon web-updater container [RECONSTRUCTED layout]")
    ap.add_argument("--bcd", required=True, metavar="IMAGE.bcd")
    ap.add_argument("--host", metavar="HOST.bin", help="the PIC/host part (omit = none; the web updater then hangs)")
    ap.add_argument("--type", type=lambda v: int(v, 0), default=1)
    ap.add_argument("-o", "--out", required=True)
    a = ap.parse_args(argv)
    bcd_part = open(a.bcd, "rb").read()
    if bcd_part[:4] != BCD_MAGIC:
        die("--bcd is not a bCoD image")
    host_part = open(a.host, "rb").read() if a.host else b""
    crc = crc32(bcd_part + host_part)
    hdr = struct.pack("<4I", a.type, len(bcd_part), len(host_part), crc) + b"\0" * 12
    open(a.out, "wb").write(hdr + bcd_part + host_part)
    print("wrote %s (%d B)  [RECONSTRUCTED - not guaranteed to match the vendor byte-for-byte]" %
          (a.out, len(hdr) + len(bcd_part) + len(host_part)))
    if not a.host:
        print("WARN: no host part -> the real web updater would loop forever (use TFTP for a bare .bcd)")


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
}
CREATE = {"update": update_create, "container": container_create,
          "bcd": None, "cpiogz": None}  # bcd/cpiogz create = delegate (mkbcd / mkcpio)

FORMATS = """\
  update     dsd501-update.bin (network system update)      info check extract create   [VERIFIED]
  container  Denon web-updater (28-byte hdr + .bcd + host)  info check extract create   [RECONSTRUCTED]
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
        if len(argv) < 2 or argv[1] not in ("update", "container", "bcd", "cpiogz"):
            die("create FORMAT ...  (update | container | bcd | cpiogz); see list")
        fmt = argv[1]
        if fmt == "update":
            return update_create(argv[2:])
        if fmt == "container":
            return container_create(argv[2:])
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
