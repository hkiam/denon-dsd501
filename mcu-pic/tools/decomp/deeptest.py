#!/usr/bin/env python3
"""deeptest.py -- Integrationstest: Funktion samt aller Unterfunktionen echt ausfuehren.

  deeptest.py <image.bin> <raw.dis> <neu.dis> <symbols.csv> [-n LAEUFE] [name ...]

Original und neue Firmware starten im gleichen Zustand; nur Wartezeiten und die
Konsolenausgabe werden uebersprungen (aber mitgeschrieben).  Verglichen werden
alle SFR-Zugriffe und das RAM.  Findet Fehler an den Schnittstellen zwischen
Funktionen, die der Einzeltest mit seinen Ersatz-Unterfunktionen nicht sieht.
"""

import argparse, os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from difftest import *
import presets

SKIP = ("delay", "delay_poll", "uart1_puts")


class PCPU(CPU):
    """Freigegebener Stack wird nach jedem return mit einem Muster gefuellt.  Auf dem Geraet kann jeder Interrupt ihn
    ueberschreiben; ein Ergebnis, das vom Muster abhaengt, stammt aus einer nie belegten Variablen."""

    poison = 0
    hw = 0

    def docall(s, tg, ret):
        r = super().docall(tg, ret)
        s.hw = max(s.hw, s.W[15])
        return r

    def step(s, op, sf, o, b, pc, nx, t):
        r = super().step(op, sf, o, b, pc, nx, t)
        if op == "lnk":
            s.hw = max(s.hw, s.W[15])
        elif op in ("return", "retlw") and s.W[15] < s.hw + 16 < 0x7F00:
            n = s.hw + 16 - s.W[15]
            s.m[s.W[15] : s.W[15] + n] = bytes([s.poison]) * n
            s.hw = s.W[15]
        return r


def run(T, prog, a, sig, seed, init, regs, limit, poison=0):
    names = {x: s["name"] for x, s in T.S.items()}

    def hook(cpu, tg):
        n = names.get(tg)
        if n not in SKIP:
            return False
        w = cpu.W[0]
        cpu.trace.append(("CALL", n, "S" if STACK <= w < STACK + 0x800 else w, *content(cpu, n)))
        cpu.W[0] = cpu.W[1] = 0
        return True

    c = PCPU(prog, bytearray(init), seed, hook, pmap=T.pmap if prog is T.new else None)
    c.W = list(regs)
    c.W[15] = STACK
    c.poison = poison
    c.okind = set(range(0x20, 0x800))
    c.lo, c.hi = STACK, 0x8000
    if prog is T.old and "frame" in sig[2]:
        c.top = (STACK + 6, STACK + 6 + int(sig[2]["frame"], 16))  # Rahmen nach Ruecksprungadresse und altem W14
    c.m[STACK : STACK + 0x1000] = bytes([poison]) * 0x1000
    c.rpool = [0, 0, 0, 1, 2, 3, 0x27, 0xFF]
    err = None
    try:
        c.run(a if prog is T.old else T.entry.get(a, a), limit)
    except EmuError as e:
        err = str(e)
    return c, err


def one(T, a, runs):
    s = T.S[a]
    sig = parse_sig(s["sig"])
    ret, args, opt = sig
    glob = T.globals_of(a)
    ok = skip = 0
    undef = set()
    for seed in range(runs * 4):
        if ok >= runs:
            break
        r = random.Random(seed * 131 + a)
        init = bytearray(0x10010)
        for i in range(0x800, 0x3FC0):
            init[i] = 0 if r.random() < 0.8 else r.randrange(256)
        for g in glob:
            init[g] = r.choice([0, 0, 1, 2, 3, 5, 6, 8, r.randrange(256)])
        for o, v in opt.items():
            if re.match(r"[0-9a-f]{3,4}$", o):
                init[int(o, 16)] = int(r.choice(v.split("/")), 16)
        regs = [r.randrange(65536) for _ in range(16)]
        n = 0
        for i, x in enumerate(args):
            rg = opt.get(f"arg{i}")
            v = 0
            if x == "l":
                n += n & 1
            if rg and "/" in rg:
                v = int(r.choice(rg.split("/")), 16)
            elif rg:
                lo, hi = (int(q, 16) for q in rg.split("-"))
                v = r.randint(lo, hi)
            elif x[0] in "pio":
                v = 0x3E00 + 0x40 * i
                init[v : v + 0x3F] = bytes(r.choice([0x27, 0xFF, *range(32, 127)]) for _ in range(0x3F))
                init[v + r.randrange(1, 0x3F)] = 0
                init[v + 0x3F] = 0
            else:
                v = r.choice([0, 1, 2, 3, 5, 0x10, r.randrange(256)])
            regs[n] = v
            n += 1
            if x == "l":
                regs[n] = 0
                n += 1
        if "preset" in opt:
            getattr(presets, opt["preset"])(r, init, regs)
        A, ea = run(T, T.old, a, sig, seed, init, regs, 60000)
        if A.wild is not None or ea and "Schrittlimit" not in ea:
            skip += 1
            continue
        B, eb = run(T, T.new, a, sig, seed, init, regs, 60000)
        A2, ea2 = run(T, T.old, a, sig, seed, init, regs, 60000, 0x5A)  # haengt das Original von nie belegtem Stack ab?
        if not ea and not ea2:
            undef |= {i for i in range(0x800, STACK) if A.m[i] != A2.m[i]} | (
                {"Ablauf"} if A.trace != A2.trace else set()
            )
        k = min(len(A.trace), len(B.trace))
        why = None
        if A.trace[:k] != B.trace[:k]:
            i = next(i for i in range(k) if A.trace[i] != B.trace[i])
            why = f"Spur[{i}] alt={fmt(A.trace[i])} neu={fmt(B.trace[i])} davor={[fmt(q) for q in A.trace[max(0, i - 3) : i]]}"
        elif eb and "Schrittlimit" not in eb and "ub" in opt:
            skip += 1
            continue  # bekannter Pufferueberlauf des Originals
        elif eb and "Schrittlimit" not in eb:
            why = f"neu={eb}"
        elif not ea and not eb:
            if len(A.trace) != len(B.trace):
                why = "Spurlaenge"
            else:
                d = [i for i in range(0x800, STACK) if A.m[i] != B.m[i]]
                if d:
                    why = "RAM " + ", ".join(f"{i:#x}:{A.m[i]:02x}/{B.m[i]:02x}" for i in d[:8])
        if why:
            return a, False, ok, skip, f"  FEHLER {s['name']} seed={seed}: {why}"
        ok += 1
    return (
        a,
        True,
        ok,
        skip,
        f"  Original undefiniert (nie belegter Stack): {s['name']}: {', '.join(x if x == 'Ablauf' else hex(x) for x in sorted(undef, key=str)[:6])}"
        if undef
        else "",
    )


def _init(x):
    global _T
    _T = Tester(*x)


def _job(j):
    return one(_T, *j)


def main():
    ap = argparse.ArgumentParser()
    for x in ("image", "sdis", "ndis", "symbols"):
        ap.add_argument(x)
    ap.add_argument("names", nargs="*")
    ap.add_argument("-n", type=int, default=15)
    a = ap.parse_intermixed_args()
    S = load_symbols(a.symbols)
    import multiprocessing as mp

    jobs = [
        (x, a.n)
        for x, s in S.items()
        if s["module"]
        and s["name"] not in SKIP
        and not s["name"].startswith("isr_")
        and (not a.names or s["name"] in a.names or s["module"] in a.names)
    ]
    if not jobs:
        raise SystemExit("FEHLER: keine Funktion oder kein Modul mit diesem Namen")
    bad = tot = none = 0
    with mp.Pool(None, _init, ((a.image, a.sdis, a.ndis, S),)) as P:
        for x, good, k, sk, msg in P.imap(_job, jobs):
            bad += not good
            tot += k
            none += k == 0 and good
            if msg:
                print(msg)
            if good and k == 0:
                print(f"  ohne verwertbaren Lauf: {S[x]['name']} ({sk} verworfen)")
    print(
        f"Integrationstest: {len(jobs) - bad}/{len(jobs)} Funktionen ohne Abweichung, {tot} Laeufe, {none} ohne verwertbaren Lauf"
    )
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
