#!/usr/bin/env python3
"""starttest.py -- Startcode ab Reset bis zum Hauptprogramm im Emulator ausfuehren.
  starttest.py <image.bin> <raw.dis> <neu.dis> <symbols.csv> [adresse:laenge ...]
Prueft: die Variablen des Originals erhalten dieselben Anfangswerte, der Stack beginnt
hinter dem Erweiterungsbereich, ausserhalb des RAM-Bereichs wird nichts beschrieben."""

import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from difftest import *

S = load_symbols(sys.argv[4])
T = Tester(*sys.argv[1:4], S)
main = next(a for a, s in S.items() if s["name"] == "stock_main")
TOP = EXT_RAM + EXT_RAM_SIZE


class Boot(dict):
    """Unterhalb 0x5000 liegt im Geraet der Bootloader, dessen Inhalt wir nicht kennen: Lesezugriffe sind ein Fehler."""

    def get(s, a, *d):
        if a < 0x5000:
            raise SystemExit(f"FEHLER Startcode: liest Bootloader-Adresse {a:#x}")
        return super().get(a, *d)


for P in (T.old, T.new):
    P.d = Boot(P.d)


def run(P):
    m = bytearray(0x10010)
    for i in range(0x800, 0x4800):
        m[i] = 0xA5  # RAM nach dem Einschalten: beliebig
    c = CPU(P, m, 0, None, pmap=T.pmap if P is T.new else None)
    sp = []

    class Stop(Exception):
        pass

    def hook(cpu, tg):
        if tg == main:
            sp.append(cpu.W[15])
            raise Stop
        return False

    c.hook = hook
    c.W[15] = 0x800
    try:
        c.run(0x5000 if False else 0x5100, 5000000)
    except Stop:
        return c, sp[0]
    raise SystemExit("Hauptprogramm nicht erreicht")


A, sa = run(T.old)
B, sb = run(T.new)
bad = [i for i in range(0x800, EXT_RAM) if A.m[i] != B.m[i]]
top = [i for i in range(TOP + 32, 0x47F0) if B.m[i] != 0xA5]
if bad or top or sb != TOP or B.psv != A.psv:
    raise SystemExit(
        f"FEHLER Startcode: {len(bad)} abweichende Bytes, Stack {sb:#x} statt {TOP:#x}, fremde Schreibzugriffe {len(top)}"
    )
print(f"Startcode ok: RAM des Originals identisch, Stack {sa:#x} -> {sb:#x}")
for a in sys.argv[5:]:
    x, n = a.split(":")
    x = int(x, 16)
    print(a, bytes(B.m[x : x + int(n)]).hex(" "))
