#!/usr/bin/env python3
"""split.py -- Stock-Image -> neu linkbarer, symbolischer XC16-Assembler.

  split.py <image.bin> <raw.dis> <symbols.csv> <out.s> [--stock] [--exceptions f]

Jede Funktion wird eine eigene, adressfeste Sektion.  Funktionen, fuer die in
symbols.csv ein C-Modul eingetragen ist, werden (ausser mit --stock) weggelassen;
ihr Platz wird frei, alle Aufrufe binden ueber den Namen an die C-Fassung.
"""

import re, sys, argparse

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from stocklib import *


def analyse(W, D, syms):
    code, funcs, roots = {}, set(), []
    for pa in range(BASE, BASE + 0x100, 4):  # App-Vektortabelle (goto je 2 Worte)
        if W[pa] >> 16 == 0x04:
            roots.append(pa)
    roots += [a for a, s in syms.items() if s["kind"] == "f"]

    def walk(start):
        st = [start]
        while st:
            pa = st.pop()
            while pa not in code and BASE <= pa < CONFIG:
                w, t = D[pa]
                if t is None or t.startswith(".pword"):
                    code[pa] = 1
                    break
                n = 4 if re.match(r"(call|goto)\s+0x", t) else 2
                code[pa] = n
                tg = target(t)
                if tg is not None and BASE <= tg < CONFIG:
                    if t.startswith(("call", "rcall")) or t.startswith("goto"):
                        funcs.add(tg)
                    st.append(tg)
                if re.match(r"bra\s+w\d", t):  # Switch: Kette von bra
                    q = pa + 2
                    while D[q][1] and re.match(r"bra\s+0x", D[q][1]):
                        st.append(q)
                        q += 2
                if is_end(t):
                    break
                pa += n

    for r in roots:
        funcs.add(r)
        walk(r)
    # Unerreichte Funktionen (tot oder nur per Zeiger): lnk hinter Code/Funktionsende
    changed = True
    while changed:
        changed = False
        for pa in range(BASE + 0x100, CONFIG, 2):
            if pa in code or W[pa] >> 8 != 0xFA00:
                continue
            prev = pa - 2
            if prev in code and D[prev][1] and is_end(D[prev][1]):
                funcs.add(pa)
                walk(pa)
                changed = True
    return code, funcs


# Startcode: Stackanfang hinter den Erweiterungsbereich legen und den im Original
# uebersprungenen Initialisierungs-Hook (call 0x0) auf ext_init leiten.
PATCH = {
    0x5100: f"mov.w     #{EXT_RAM + EXT_RAM_SIZE:#x}, w15",
    0x5110: "mov.w     #0x1, w0",
    0x5116: "call      _ext_init",
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("dis")
    ap.add_argument("symbols")
    ap.add_argument("out")
    ap.add_argument("--stock", action="store_true")
    ap.add_argument("--exceptions")
    a = ap.parse_args()
    W, D, S = load_words(a.image), load_dis(a.dis), load_symbols(a.symbols)
    for pa, w in W.items():  # objdump kuerzt Nullfolgen mit "..."
        if pa not in D:
            D[pa] = (w, "nop" if w == 0 else None)
        elif D[pa][0] != w:
            raise SystemExit(f"Disassembly passt nicht zum Image bei {pa:#x}")
    exc = set()
    if a.exceptions:
        try:
            exc = {int(x, 16) for x in open(a.exceptions).read().split()}
        except FileNotFoundError:
            pass
    code, funcs = analyse(W, D, S)
    covered = set()
    for pa, n in code.items():
        for k in range(0, n, 2):
            covered.add(pa + k)
    labels = set()
    for pa in code:
        tg = target(D[pa][1])
        if tg is not None and BASE <= tg < CONFIG:
            labels.add(tg)
    labels |= funcs

    def fname(x):
        return "_" + S[x]["name"] if x in S else f"_fn_{x:06x}"

    def lab(x):
        return fname(x) if x in funcs else f"L_{x:06x}"

    # Bloecke bilden
    starts = sorted(f for f in funcs if f in covered)
    blocks = []  # (start, ende, art)
    pa = BASE
    while pa < CONFIG:
        kind = pa in covered
        e = pa + 2
        while e < CONFIG and (e in covered) == kind and not (kind and e in funcs):
            e += 2
        blocks.append((pa, e, "code" if kind else "data"))
        pa = e
    # Funktionsruempfe mit unerreichbaren Luecken zu einem Bereich zusammenfassen
    if not a.stock:
        merged = []
        for b in blocks:
            st, en, k = b
            if merged and k == "code" and st not in funcs:
                j = len(merged) - 1
                while j >= 0 and merged[j][2] == "data":
                    j -= 1
                if j >= 0 and merged[j][0] in S and S[merged[j][0]]["module"]:
                    merged[j:] = [(merged[j][0], en, "code")]
                    continue
            merged.append(b)
        blocks = merged
    out, repl, nfree = [], [], 0
    out.append("; ERZEUGT von tools/decomp/split.py -- nicht editieren, nicht einchecken")
    out.append("\t.equ PSVPAG_STOCK, 1")
    for s, e, kind in blocks:
        rep = kind == "code" and s in S and S[s]["module"] and not a.stock
        if kind == "data":
            q = s
            while q < e:  # 0xFFFFFF-Laeufe ab 16 Worten sind frei
                r = q
                while r < e and W[r] == 0xFFFFFF:
                    r += 2
                if r - q >= 32 and not a.stock:
                    nfree += (r - q) // 2
                    q = r
                    continue
                r = q
                run = 0
                while r < e:
                    run = run + 1 if W[r] == 0xFFFFFF else 0
                    r += 2
                    if run >= 16 and not a.stock:
                        r -= 2 * run
                        break
                out.append(f"\n\t.section stock_d_{q:06x},code,address({q:#x})")
                for x in range(q, r, 2):
                    if x in labels:
                        out.append(f"{lab(x)}:")
                    out.append(f"\t.pword {W[x]:#08x}")
                q = r
            continue
        if rep:
            name = fname(s)
            # Einspruenge von aussen in den Rumpf verbieten
            for pa in code:
                tg = target(D[pa][1])
                if tg is not None and s < tg < e and not s <= pa < e:
                    raise SystemExit(f"{name}: Einsprung {tg:#x} von {pa:#x} -- nicht ersetzbar")
            repl.append(name)
            nfree += (e - s) // 2  # Aufrufe binden ueber den Namen, kein Stub noetig
            continue
        out.append(f"\n\t.section stock_c_{s:06x},code,address({s:#x})")
        x = s
        while x < e:
            if x in funcs:
                out.append(f"\t.global {lab(x)}")
            if x in labels:
                out.append(f"{lab(x)}:")
            n = code.get(x)
            if n is None or n == 1 or x in exc:
                out.append(f"\t.pword {W[x]:#08x}")
                x += 2
                continue
            t = D[x][1]
            tg = target(t)
            if not a.stock and x in PATCH:
                t = PATCH[x]
                tg = None
            if tg is not None and BASE <= tg < CONFIG:
                t = re.sub(r"0x[0-9a-f]+$", lab(tg), t)
            out.append("\t" + t)
            x += n
    out.append("")
    open(a.out, "w").write("\n".join(out))
    ncode = len(covered)
    print(
        f"Code {ncode} Worte in {len(starts)} Funktionen, Daten {(CONFIG - BASE) // 2 - ncode} Worte; "
        f"{len(repl)} durch C ersetzt, {nfree} Worte frei; {len(exc)} als .pword"
    )


if __name__ == "__main__":
    main()
