#!/usr/bin/env python3
"""notfall_image.py -- vollstaendiges Flash-Abbild OHNE Denon-Bootloader fuer ICSP erzeugen.

  tools/notfall_image.py [app.bin] [ausgabe.hex]

NUR fuer den Fall, dass der Bootloader bereits verloren ist.  Reset- und
Interruptvektoren werden so gesetzt, dass sie direkt in die Sprungtabelle der
Anwendung (ab 0x5000) zeigen.  Die Update-Funktion des Geraets entfaellt damit.
Am Geraet nicht erprobt."""

import os, re, sys

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, f"{R}/tools/decomp")
from stocklib import *

app = sys.argv[1] if len(sys.argv) > 1 else f"{R}/original/501app_conv_div0002.bin"
out = sys.argv[2] if len(sys.argv) > 2 else f"{R}/build/notfall.hex"
W = load_words(app)
D = load_dis(f"{R}/build/work/raw.dis")
ST = load_words(f"{R}/original/501app_conv_div0002.bin")
goto = lambda M, pa: M[pa] & 0xFFFF | (M[pa + 2] & 0x7F) << 16
# IRQ-Nummer jedes belegten Tabelleneintrags aus dem Flag bestimmen, das die ISR des Originals loescht
default = goto(ST, 0x5004)
irq = {}
for e in range(0x5004, 0x50F4, 4):
    t = goto(ST, e)
    if ST[e] >> 16 != 4 or t == default:
        continue
    for pa in range(t, t + 40, 2):
        m = re.match(r"bclr\.b\s+0x(8[4-9a-d]), #0x(\d)", (D.get(pa) or (0, ""))[1] or "")
        if m:
            irq[(int(m[1], 16) - 0x84) * 8 + int(m[2])] = e
            break
    else:
        raise SystemExit(f"ISR {t:#x}: Interruptflag nicht erkannt")
NAME = {7: "Timer 2", 8: "Timer 3", 11: "UART1 RX", 19: "CN (IR)", 20: "INT1 (Touch)", 27: "Timer 4", 30: "UART2 RX"}
if set(irq) != set(NAME):
    raise SystemExit(f"unerwartete Interrupts {sorted(irq)}")
M = {0: 0x040000 | 0x5000, 2: 0}  # Reset: goto 0x5000
for base in (0x4, 0x104):  # IVT und AIVT: 8 Traps + 118 Interrupts
    for j in range(126):
        M[base + 2 * j] = irq.get(j - 8, 0x5004)
M.update(W)
M = {a: (w & 0xFFFF if a >= CONFIG else w) for a, w in M.items() if w != 0xFFFFFF}


def rec(a, t, d):
    b = bytes([len(d), a >> 8 & 255, a & 255, t]) + d
    return ":" + (b + bytes([-sum(b) & 255])).hex().upper()


L = []
hi = None
A = sorted(M)
i = 0
while i < len(A):
    run = [A[i]]
    while (
        len(run) < 4
        and i + len(run) < len(A)
        and A[i + len(run)] == run[-1] + 2
        and (run[0] * 2) >> 16 == (A[i + len(run)] * 2) >> 16
    ):
        run.append(A[i + len(run)])
    a = run[0] * 2
    if a >> 16 != hi:
        hi = a >> 16
        L.append(rec(0, 4, hi.to_bytes(2, "big")))
    L.append(rec(a & 0xFFFF, 0, b"".join(M[x].to_bytes(4, "little") for x in run)))
    i += len(run)
open(out, "w").write("\n".join(L + [":00000001FF"]) + "\n")
for n, e in sorted(irq.items()):
    print(f"  IRQ {n:2d} {NAME[n]:13s} Vektor {0x14 + 2 * n:#05x} -> {e:#x}")
print(f"{out}: {len(M)} Worte, Reset -> 0x5000")
