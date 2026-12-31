#!/usr/bin/env python3
"""mkconv.py -- Intel-HEX (xc16-bin2hex) -> Denon-Updateformat `501app_conv`.

Format: PIC24-Programmspeicher 0x5000..0x2ABFE, je Wort 4 Bytes little-endian,
viertes Byte 0.  Datei-Offset = (PA - 0x5000) * 2.  Der Bereich darunter gehoert
dem Bootloader; Daten dort sind ein Fehler.  Die letzten vier Worte sind
0x2ABF8 und CONFIG3..1.

  python3 -I mkconv.py <in.hex> <out.bin> [--compare original.bin [--report N]]
  Rueckgabe 0 = ok / identisch, 1 = Abweichung
"""

import argparse, sys

BASE, END, CONFIG = 0x5000, 0x2AC00, 0x2ABF8
# Stock-Config: CONFIG3=FFFF, CONFIG2=789F (FRC ohne PLL), CONFIG1=3F7F
STOCK_CONFIG = {0x2ABF8: 0xFFFF, 0x2ABFA: 0xFFFF, 0x2ABFC: 0x789F, 0x2ABFE: 0x3F7F}


def read_hex(path):
    mem, ext = {}, 0
    for n, line in enumerate(open(path), 1):
        line = line.strip()
        if not line:
            continue
        b = bytes.fromhex(line[1:])
        if line[0] != ":" or sum(b) & 0xFF:
            raise SystemExit(f"{path}:{n}: defekter HEX-Satz")
        cnt, addr, typ, data = b[0], b[1] << 8 | b[2], b[3], b[4 : 4 + b[0]]
        if typ == 0:
            for i, v in enumerate(data):
                mem[ext + addr + i] = v
        elif typ == 4:
            ext = (data[0] << 8 | data[1]) << 16
        elif typ == 1:
            break
    return mem


def write_hex(path, img):
    """Vollstaendiges Intel-HEX der Anwendung (ab PA 0x5000) samt Config-Words, fuer ICSP.  Adresse = 2 * PA."""

    def rec(a, t, d):
        b = bytes([len(d), a >> 8 & 255, a & 255, t]) + bytes(d)
        return ":" + (b + bytes([-sum(b) & 255])).hex().upper()

    L, hi = [], None
    for i in range(0, len(img), 16):
        a, d = BASE * 2 + i, bytearray(img[i : i + 16])
        if all(d[k : k + 3] == b"\xff\xff\xff" for k in range(0, len(d), 4)):
            continue  # geloeschter Bereich
        if a >> 16 != hi:
            hi = a >> 16
            L.append(rec(0, 4, hi.to_bytes(2, "big")))
        L.append(rec(a & 0xFFFF, 0, d))
    open(path, "w").write("\n".join(L + [":00000001FF"]) + "\n")
    back = read_hex(path)
    full = bytearray(b"\xff\xff\xff\0" * (len(img) // 4))
    for a, v in back.items():
        full[a - BASE * 2] = v
    if full != img or any(2 * c not in back for c in STOCK_CONFIG):
        raise SystemExit(f"{path}: Rueckleseprobe fehlgeschlagen")
    print(f"{path}: vollstaendig mit Config-Words, Rueckleseprobe ok")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("hex")
    ap.add_argument("out")
    ap.add_argument("--compare")
    ap.add_argument("--report", type=int, default=20)
    ap.add_argument("--mismatches")
    ap.add_argument("--icsp", help="vollstaendiges HEX samt Config-Words schreiben")
    a = ap.parse_args()
    mem = read_hex(a.hex)
    out = bytearray()
    for pa in range(BASE, END, 2):
        out += (STOCK_CONFIG.get(pa, 0xFFFFFF)).to_bytes(4, "little")
    for addr, v in mem.items():
        pa = (addr >> 2) * 2
        if not BASE <= pa < END:
            raise SystemExit(f"Daten bei PA {pa:#x} ausserhalb der App (Bootloader-Bereich?)")
        if addr & 3 == 3:
            if v:
                raise SystemExit(f"Phantombyte != 0 bei PA {pa:#x}")
            continue
        if pa >= CONFIG and addr & 3 == 2:
            v = 0  # Config-Words sind 16 Bit
        out[addr - BASE * 2] = v
    open(a.out, "wb").write(out)
    print(f"{a.out}: {len(out)} Bytes, {len(out) // 4} Worte ab PA {BASE:#x}")
    if a.icsp:
        write_hex(a.icsp, out)
    if a.compare:
        ref = open(a.compare, "rb").read()
        if len(ref) != len(out):
            raise SystemExit("Groesse weicht vom Original ab")
        bad = [BASE + i // 2 for i in range(0, len(ref), 4) if ref[i : i + 4] != out[i : i + 4]]
        if a.mismatches:
            open(a.mismatches, "w").write("\n".join(f"{x:x}" for x in bad))
        for pa in bad[: a.report]:
            i = (pa - BASE) * 2
            print(f"  {pa:06x}: original {ref[i : i + 3][::-1].hex()} gebaut {out[i : i + 3][::-1].hex()}")
        print("IDENTISCH mit " + a.compare if not bad else f"{len(bad)} Worte weichen ab")
        return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
