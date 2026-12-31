#!/usr/bin/env python3
"""stack.py -- statischer Vergleich des Stackbedarfs Original / neue Firmware.
  stack.py <image.bin> <raw.dis> <neu.dis> <symbols.csv>
Groesste Tiefe entlang des Aufrufgraphen (Rekursion einmal gezaehlt); der Stack
reicht von 0x3D32 bis SPLIM 0x47F0 (2750 Bytes, neu abzueglich Erweiterungsbereich)."""

import os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from stocklib import *

sys.setrecursionlimit(5000)


class Img:
    def __init__(s, D, S):
        s.D, s.S, s.c, s.busy = D, S, {}, set()

    def body(s, a):
        seen, st = set(), [a]
        while st:
            p = st.pop()
            while p not in seen and p in s.D and s.D[p][1]:
                seen.add(p)
                t = s.D[p][1]
                x = target(t)
                if x and t.startswith("bra"):
                    st.append(x)
                if t.startswith("goto") and x and x >= 0x5100:
                    st.append(x)
                if re.match(r"bra\s+w", t):
                    q = p + 2
                    while re.match(r"bra\s+0x", s.D[q][1] or ""):
                        st.append(q)
                        q += 2
                if is_end(t):
                    break
                p += 4 if re.match(r"(call|goto)\s+0x", t) else 2
        return sorted(seen)

    def depth(s, a):
        if a in s.c:
            return s.c[a]
        if a in s.busy:
            return 0, ["(Rekursion)"]
        s.busy.add(a)
        cur = base = mx = 0
        best = (0, [])
        pro = True
        for p in s.body(a):
            t = s.D[p][1]
            m = re.match(r"lnk\s+#0x([0-9a-f]+)", t)
            if m:
                cur += 2 + int(m[1], 16)
                base = cur
            elif re.search(r"\[w15\+\+\]$", t) or t.startswith("push"):
                cur += 4 if t.startswith("mov.d") else 2
            elif re.search(r"\[--w15\]", t) or t.startswith("pop"):
                cur = max(0, cur - (4 if t.startswith("mov.d") else 2))
            elif re.match(r"add.w\s+w15, #0x[0-9a-f]+, w15", t):
                cur += int(t.split("#")[1].split(",")[0], 16)
            elif re.match(r"sub.w\s+w15, #0x[0-9a-f]+, w15", t):
                cur = max(0, cur - int(t.split("#")[1].split(",")[0], 16))
            elif is_end(t) and t.startswith("ret"):
                cur = max(base, 0)
            mx = max(mx, cur)
            x = target(t)
            if x and t.startswith(("call", "rcall")) and x >= 0x5100:
                d, path = s.depth(x)
                if cur + 4 + d > best[0]:
                    best = (cur + 4 + d, [x] + path)
        s.busy.discard(a)
        r = best if best[0] > mx else (mx, [])
        s.c[a] = r
        return r


W = load_words(sys.argv[1])
S = load_symbols(sys.argv[4])
D = load_dis(sys.argv[2])
for pa, w in W.items():
    D.setdefault(pa, (w, "nop" if w == 0 else None))
N = load_dis(sys.argv[3])
old, new = Img(D, S), Img(N, S)
names = {a: s["name"] for a, s in S.items()}
lab = load_labels(sys.argv[3])
at = lambda i, a: lab.get(S[a]["name"], a) if i is new else a
for a, s in S.items():
    if s["module"]:
        names[lab[s["name"]]] = s["name"]
isr = [a for a, s in S.items() if s["name"].startswith("isr_") and s["name"] != "isr_default"]
for t, i in (("Original", old), ("Neu", new)):
    m = i.depth(at(i, next(a for a, x in S.items() if x["name"] == "stock_main")))
    q = sum(i.depth(at(i, a))[0] + 4 for a in isr)
    size = 2750 - (EXT_RAM_SIZE if i is new else 0)
    print(f"{t}: Hauptprogramm {m[0]} + alle ISRs verschachtelt {q} = {m[0] + q} von {size} Bytes")
    print("   " + " > ".join(names.get(x, x if isinstance(x, str) else f"{x:06x}") for x in m[1]))
