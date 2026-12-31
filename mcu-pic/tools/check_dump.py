#!/usr/bin/env python3
"""check_dump.py -- per ICSP ausgelesenes PIC-Abbild pruefen und den Bootloader herausziehen.

  tools/check_dump.py <auszug1.hex> <auszug2.hex> [bootloader.hex]

Beide Auszuege muessen gleich sein.  Es wird nur gelesen und verglichen."""

import os, sys

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, f"{R}/tools")
from mkconv import read_hex

if len(sys.argv) < 3:
    raise SystemExit(__doc__)
try:
    a, b = read_hex(sys.argv[1]), read_hex(sys.argv[2])
except (ValueError, IndexError) as e:
    raise SystemExit(f"STOPP: HEX-Datei beschaedigt oder unvollstaendig ({e})")
if a != b:
    raise SystemExit(
        f"STOPP: Auszuege unterscheiden sich in {sum(a.get(k) != b.get(k) for k in a.keys() | b.keys())} Bytes. Kontakte pruefen, neu lesen."
    )
w = lambda pa: a.get(2 * pa, 255) | a.get(2 * pa + 1, 255) << 8 | a.get(2 * pa + 2, 255) << 16
boot = [w(p) for p in range(0, 0x5000, 2)]
everything = [w(p) for p in range(0, 0x2AC00, 2)]
if not any(everything):
    raise SystemExit(
        "STOPP: alles 0. Der Leseschutz ist vermutlich aktiv. NICHTS loeschen oder schreiben, s. docs/flashen.md."
    )
if all(x == 0xFFFFFF for x in everything):
    raise SystemExit("STOPP: alles leer (FFFFFF). Falscher Baustein, keine Verbindung oder schon geloescht.")
print("Auszuege identisch.")
used = sum(x not in (0, 0xFFFFFF) for x in boot)
print(
    f"Bereich 0x0000-0x4FFE: {used} von {len(boot)} Worten belegt, Resetvektor {boot[0]:06x}",
    "(goto)" if boot[0] >> 16 == 4 else "(KEIN goto, unerwartet)",
)
ok = used > 500 and boot[0] >> 16 == 4
for n in ("0001", "0002"):
    p = f"{R}/original/501app_conv_div{n}.bin"
    if os.path.exists(p):
        d = open(p, "rb").read()
        diff = []
        for i in range(0, len(d), 4):
            pa = 0x5000 + i // 2
            m = 0xFFFF if pa >= 0x2ABF8 else 0xFFFFFF
            if (int.from_bytes(d[i : i + 3], "little") ^ w(pa)) & m:
                diff.append(pa)
        rest = [x for x in diff if x not in (0x50FA, 0x50FE)]
        print(
            f"Anwendung gegen div{n}: {len(rest)} Worte verschieden (Boot-Merker {len(diff) - len(rest)})",
            "-> diese Fassung ist installiert" if not rest else "",
        )
print(f"CONFIG1 {w(0x2ABFE) & 0xFFFF:04x}  CONFIG2 {w(0x2ABFC) & 0xFFFF:04x}  CONFIG3 {w(0x2ABFA) & 0xFFFF:04x}")
if not ok:
    raise SystemExit("ACHTUNG: Bootloader-Bereich sieht nicht vollstaendig aus. Vor jedem Schreiben klaeren.")
if len(sys.argv) > 3:
    L = []
    for pa in range(0, 0x5000, 8):
        d = b"".join(w(pa + k).to_bytes(4, "little") for k in (0, 2, 4, 6))
        r = bytes([16, (2 * pa) >> 8 & 255, 2 * pa & 255, 0]) + d
        L.append(":" + (r + bytes([-sum(r) & 255])).hex().upper())
    open(sys.argv[3], "w").write("\n".join([":020000040000FA"] + L + [":00000001FF"]) + "\n")
    print("Bootloader gesichert:", sys.argv[3])
