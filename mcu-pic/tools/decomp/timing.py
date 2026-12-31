#!/usr/bin/env python3
"""timing.py -- Taktvergleich Original/neu fuer bus-nahe Funktionen (Naeherung:
1 Takt je Befehl, 2 fuer Spruenge/Aufrufe, 18 fuer Divisionen; Peripherie sofort bereit)."""

import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from difftest import *


class C2(CPU):
    cyc = 0

    def step(s, op, sf, o, b, pc, nx, t):
        r = CPU.step(s, op, sf, o, b, pc, nx, t)
        s.cyc += (
            18
            if op == "repeat" and s.p.ins(pc + 2)[0] == "div"
            else 3
            if op in ("return", "retfie")
            else 2
            if op in ("call", "goto", "rcall") or op == "mov" and sf == "d" or op == "bra" and r != nx
            else 1
        )
        return r

    def store(s, a, v, b):
        if a & 0xFFFE in (0x248, 0x202, 0x212, 0x224):
            s.tx.append(s.cyc)
        CPU.store(s, a, v, b)


S = load_symbols(sys.argv[4])
T = Tester(*sys.argv[1:4], S)
N = {s["name"]: a for a, s in S.items()}
READY = {0x240: 1, 0x206: 0, 0x208: 0, 0x216: 0, 0x218: 0, 0x222: 0x100, 0x248: 0xFF}


def run(P, n, regs):
    c = C2(P, bytearray(0x10010), 1, None, pmap=T.pmap if P is T.new else None)
    c.tx = []
    c.W[15] = STACK
    c.W[: len(regs)] = regs
    c.rword = lambda a: READY.get(a, 0)
    for i, x in enumerate(b"Testdaten"):
        c.m[0x3000 + i] = x
    c.run(N[n] if P is T.old else T.entry.get(N[n], N[n]), 500000)
    g = [y - x for x, y in zip(c.tx, c.tx[1:])]
    return c.cyc, (min(g), max(g)) if g else None


print(f"{'Funktion':22s}{'Takte orig':>11s}{'neu':>8s}   Abstand Bytes orig / neu")
for n, r in (
    ("reg_write", [0x48, 0xB3, 0]),
    ("reg_write_block", [0xF0, 9, 0x3000]),
    ("dsp_command", [1, 1, 0x1234]),
    ("extflash_read", [0, 0, 16, 0]),
    ("i2c1_write", [0x60, 3, 1, 0, 0x3000]),
    ("amp_write", [0x60, 3, 0x40]),
    ("oled_clear", []),
    ("spi1_put", [0x55]),
    ("delay", [60000]),
    ("delay_poll", [60000]),
    ("isr_timer2", []),
    ("isr_timer3", []),
    ("isr_timer4", []),
    ("isr_cn_ir", []),
    ("isr_int1_touch", []),
):
    a, ga = run(T.old, n, r)
    b, gb = run(T.new, n, r)
    print(f"{n:22s}{a:11d}{b:8d}   {ga} / {gb}   {100 * b / a - 100:+.0f}%")
