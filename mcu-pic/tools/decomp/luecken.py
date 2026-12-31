#!/usr/bin/env python3
"""luecken.py -- zeigt, welchen erreichbaren Code der Doppellauf nicht durchlaeuft, und welche Bedingung davor steht.

  luecken.py <image.bin> <raw.dis> <symbols.csv> [-d DATEI] [funktion ...]

-d: Abdeckung zwischenspeichern bzw. wieder verwenden."""

import argparse, functools, json, multiprocessing as mp, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import doppellauf as D, szenarien as S, suche as U
from geraet import *
from stocklib import load_symbols, target


def namen():
    h = open(f"{HERE}/../../src/globals.h").read()
    return {int(x, 16): n for n, x in re.findall(r"(\w+)\s+(?:RAM_AT\(|\(\*\(volatile \w+ \*\))(0x[0-9a-f]+)", h)}


def messen(dis, img, mit):
    D._P = [Prog(dis, load_words(img))]
    D._V = 0
    lib()
    F = [json.loads(l) for q in [S.FUNDE] + [S.EINGRIFFE] * (mit and os.path.exists(S.EINGRIFFE)) for l in open(q)]
    bits = lambda b: int.from_bytes(b, "little")
    with mp.get_context("fork").Pool(None) as P:
        g = functools.reduce(
            lambda x, y: x | bits(y),
            P.imap(
                U.szenario,
                [
                    n
                    for n in S.SZ
                    if not re.match(r"fund_|zufall|eingriff_\d", n) and (mit or not n.startswith("eingriff_"))
                ],
            ),
            0,
        )
        g = functools.reduce(
            lambda x, y: x | bits(y[0]), P.imap(U.nachlauf, [(e["start"], e["schritte"]) for e in F]), g
        )
    return g.to_bytes(WORDS, "little")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("sdis")
    ap.add_argument("symbols")
    ap.add_argument("namen", nargs="*")
    ap.add_argument("-d")
    ap.add_argument("-e", help="zusaetzlich vom Einzeltest erreicht: Datei aus difftest.py -d")
    ap.add_argument("--eingriff", action="store_true", help="Ablaeufe mit gesetzten Variablen mitzaehlen")
    a = ap.parse_intermixed_args()
    if a.d and os.path.exists(a.d):
        g = open(a.d, "rb").read()
    else:
        g = messen(a.sdis, a.image, a.eingriff)
        if a.d:
            open(a.d, "wb").write(g)
    if a.e:
        g = bytearray(g)
        for x in open(a.e):
            g[int(x, 16) >> 1] |= 1
    d = load_dis(a.sdis)
    if a.e:
        for p, (w, t) in d.items():
            if (t or "").startswith("repeat") and p < 2 * WORDS - 2 and g[p >> 1]:
                g[(p >> 1) + 1] |= 1  # difftest zaehlt den wiederholten Befehl nicht
    er = U.erreichbar(a.sdis)
    SY = load_symbols(a.symbols)
    A = sorted(SY)
    N = namen()
    vor = {}
    for p, (w, t) in d.items():
        x = target(t or "")
        if x and t.startswith("bra"):
            vor.setdefault(x, []).append(p)
    R = []
    ges = 0
    for q, e in zip(A, A[1:] + [0x28F9E]):
        L = [
            p for p in range(q, e, 2) if p in er and 0x778C <= p < 0x28F9E and d[p][1].split()[0] not in ("nop", "nopr")
        ]
        m = [p for p in L if not g[p >> 1] & 1]
        ges += len(L)
        if m and (not a.namen or SY[q]["name"] in a.namen):
            R.append((len(m), len(L), SY[q]["name"], L, m))
    print(f"{sum(r[0] for r in R)} von {ges} erreichbaren Befehlen nicht durchlaufen")
    for n, k, name, L, m in sorted(R, reverse=True, key=lambda r: r[0]):
        print(f"\n{name}: {n} von {k}" + (", ganz" if n == k else ""))
        if n == k:
            print(
                "   Aufrufer:",
                ", ".join(
                    sorted(
                        {
                            SY[max(x for x in A if x <= p)]["name"]
                            + ("" if g[p >> 1] & 1 else " (Stelle selbst nicht erreicht)")
                            for p, (w, t) in d.items()
                            if re.match(r"r?call", t or "") and target(t) == L[0] and p in er
                        }
                    )
                )
                or "nur ueber Adresse",
            )
            continue
        B = []
        pos = {p: i for i, p in enumerate(L)}
        for p in m:
            if B and pos[p] == pos[B[-1][1]] + 1:
                B[-1][1] = p
                B[-1][2] += 1
            else:
                B.append([p, p, 1])
        for s_, e_, z in sorted(B, key=lambda b: -b[2])[:14]:
            if z < 3 and n > 12:
                continue
            V = [x for x in vor.get(s_, []) if g[x >> 1] & 1] + (
                [L[pos[s_] - 1]] if pos[s_] and g[L[pos[s_] - 1] >> 1] & 1 else []
            )
            o = []
            for x in V[:2]:
                i = pos[x]
                txt = [re.sub(r"\s+", " ", d[y][1]) for y in L[max(0, i - 5) : i + 1]]
                v = [N.get(int(h, 16), "") for h in re.findall(r"0x([0-9a-f]{3,4})\b", " ".join(txt))]
                o.append(" ; ".join(txt[-5:]) + "   [" + " ".join(y for y in v if y) + "]")
            print(
                f"   {s_:x}-{e_:x} ({z})  "
                + ("  ODER  ".join(o) if o else "haengt an einem anderen nicht erreichten Block")
            )


if __name__ == "__main__":
    main()
