#!/usr/bin/env python3
"""laufprobe.py -- misst den Doppellauf: verfaelscht zufaellig gewaehlte Befehle des Nachbaus und sieht nach, ob ein Szenario es merkt.

  laufprobe.py <image.bin> <raw.dis> <neu.dis> <neu_conv.bin> <symbols.csv> [-n FEHLER] [-k SZENARIEN] [-s SAAT]

Je Fehler laufen hoechstens K Szenarien, die den Befehl ueberhaupt erreichen, die kuerzesten zuerst.  Uebersehene Fehler werden aufgelistet;
viele davon aendern nichts (Zuweisung eines Werts, der schon dort steht, nicht benutzter Parameter)."""

import argparse, multiprocessing as mp, os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import doppellauf as D, gezielt as Z
from geraet import *
from stocklib import load_symbols, load_labels


def deckung(n):
    L = D.lauf(D._P[1], n, 0)
    p = L.d.L.dev_prof(L.d.d)
    b = bytes(1 if v else 0 for v in p[0:WORDS])
    t = L.d.ms
    L.d.close()
    return n, t, b


def probe(x):
    p, art, t, namen = x
    d = dict(DIS)
    alt = d[p][1]
    d[p] = (d[p][0], t)
    if art == "Aufruf fehlt" and p + 2 in d and not d[p + 2][1]:
        d[p + 2] = (d[p + 2][0], "nop")
    P = D._P
    D._P = [P[0], Prog(d, NB)]
    try:
        for n in namen:
            if D.job((n, 0))[2]:
                return p, art, alt, t, n
    finally:
        D._P = P
    return p, art, alt, t, None


def main():
    global DIS, NB
    ap = argparse.ArgumentParser()
    for x in ("image", "sdis", "ndis", "nbin", "symbols"):
        ap.add_argument(x)
    ap.add_argument("-n", type=int, default=150)
    ap.add_argument("-k", type=int, default=4)
    ap.add_argument("-s", type=int, default=1)
    a = ap.parse_args()
    D.init((a.image, a.sdis, a.ndis, a.nbin), 0)
    lib()
    DIS = load_dis(a.ndis)
    NB = load_words(a.nbin)
    S = load_symbols(a.symbols)
    lab = load_labels(a.ndis)
    alle = [
        (s["name"], *f)
        for s in S.values()
        if s["module"]
        for f in Z.fehler(DIS, lab[s["name"]], Z.ende_von(DIS, lab[s["name"]]))
    ]
    W = random.Random(a.s).sample(alle, min(a.n, len(alle)))
    with mp.get_context("fork").Pool(None) as P:
        C_ = sorted(P.map(deckung, [n for n in D.SZ if not n.startswith("zufall")], 1), key=lambda x: x[1])
        print(f"{len(alle)} moegliche Fehler, {len(W)} ausgelost", flush=True)
        J = [(p, art, t, [n for n, _, b in C_ if b[p >> 1]][: a.k]) for _, p, art, t in W]
        nm = {p: n for n, p, _, _ in W}
        g = u = o = 0
        for (p, art, alt, neu, n), j in zip(P.imap(probe, J, 1), J):
            if n:
                g += 1
            elif j[3]:
                u += 1
                print(f"   uebersehen {nm[p]} {p:x} {art}: {' '.join(alt.split())} -> {neu}", flush=True)
            else:
                o += 1
    print(f"Probe: {g}/{len(W)} eingebaute Fehler gefunden, {u} uebersehen, {o} an Stellen, die kein Szenario erreicht")


if __name__ == "__main__":
    main()
