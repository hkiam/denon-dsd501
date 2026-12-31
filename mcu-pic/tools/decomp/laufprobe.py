#!/usr/bin/env python3
"""laufprobe.py -- misst den Doppellauf: verfaelscht zufaellig gewaehlte Befehle des Nachbaus und sieht nach, ob ein Szenario es merkt.

  laufprobe.py <image.bin> <raw.dis> <neu.dis> <neu_conv.bin> <symbols.csv> [-n FEHLER] [-k SZENARIEN] [-s SAAT] [--nach]

Je Fehler laufen hoechstens K Szenarien, die den Befehl ueberhaupt erreichen, die kuerzesten zuerst.  Uebersehene Fehler werden aufgelistet;
viele davon aendern nichts (Zuweisung eines Werts, der schon dort steht, nicht benutzter Parameter).

--nach: Uebersehene Fehler danach dem Einzel- und Integrationstest vorlegen, gruendlicher als ueblich, und was dann noch offen ist, bis zu
60 weiteren Szenarien.  Zur Kontrolle muss der unveraenderte Nachbau dieselben Funktionstests bestehen."""

import argparse, contextlib, io, multiprocessing as mp, os, random, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import deeptest as I, difftest as T, doppellauf as D, gezielt as Z
from geraet import *
from stocklib import load_symbols, load_labels

ZEITABHAENGIG = ("fund_222", "eingriff_044")  # schon beim unveraenderten Nachbau verschieden, s. docs/testen.md


def deckung(n):
    L = D.lauf(D._P[1], n, 0)
    p = L.d.L.dev_prof(L.d.d)
    b = bytes(1 if v else 0 for v in p[0:WORDS])
    t = L.d.ms
    L.d.close()
    return n, t, b


def einbauen(d, p, art, t):
    d[p] = (d[p][0], t)
    if art == "Aufruf fehlt" and p + 2 in d and not d[p + 2][1]:
        d[p + 2] = (d[p + 2][0], "nop")


def funktionstest(x):
    """Findet der Einzel- oder der Integrationstest den Fehler?  p None: unveraenderter Nachbau"""
    name, p, art, t = x
    a = next(k for k, s in SY.items() if s["name"] == name)
    for test in ("Einzeltest", "Integrationstest"):
        if test == "Integrationstest" and (name in I.SKIP or name.startswith("isr_")):
            break
        T_ = T.Tester(*PF[:3], SY)
        T_.budget = 60
        if p is not None:
            einbauen(T_.new.d, p, art, t)
        with contextlib.redirect_stdout(io.StringIO()):
            gleich = T_.test(a, 1500)[0] if test == "Einzeltest" else I.one(T_, a, 60)[1]
        if not gleich:
            return test
    return None


def nachpruefen(P, U):
    """U: [(Funktion, Adresse, Art, alt, neu, weitere Szenarien)]"""
    N = sorted({u[0] for u in U})
    ohne = P.map(funktionstest, [(n, None, "", "") for n in N], 1)
    falsch = [n for n, r in zip(N, ohne) if r]
    print(f"Nachpruefung: {len(N)} Funktionen unveraendert getestet, Fehlalarme: {falsch or 'keine'}", flush=True)
    F = P.map(funktionstest, [(n, p, art, neu) for n, p, art, _, neu, _ in U], 1)
    offen = [u for u, r in zip(U, F) if not r]
    X = P.map(probe, [(p, art, neu, [s]) for _, p, art, _, neu, L in offen for s in L], 1)
    lauf = {(x[0], x[3]) for x in X if x[4]}
    for n, p, art, alt, neu, _ in offen:
        if (p, neu) not in lauf:
            print(f"   offen {n} {p:x} {art}: {' '.join(alt.split())} -> {neu}")
    print(
        f"Nachpruefung: von {len(U)} uebersehenen findet der Einzeltest {F.count('Einzeltest')}, "
        f"der Integrationstest {F.count('Integrationstest')}, weitere Szenarien {len(lauf)}; offen {len(offen) - len(lauf)}"
    )


def probe(x):
    p, art, t, namen = x
    d = dict(DIS)
    alt = d[p][1]
    einbauen(d, p, art, t)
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
    global DIS, NB, SY, PF
    ap = argparse.ArgumentParser()
    for x in ("image", "sdis", "ndis", "nbin", "symbols"):
        ap.add_argument(x)
    ap.add_argument("-n", type=int, default=150)
    ap.add_argument("-k", type=int, default=4)
    ap.add_argument("-s", type=int, default=1)
    ap.add_argument("--nach", action="store_true")
    a = ap.parse_args()
    PF = (a.image, a.sdis, a.ndis, a.nbin)
    D.init(PF, 0)
    lib()
    DIS = load_dis(a.ndis)
    NB = load_words(a.nbin)
    S = SY = load_symbols(a.symbols)
    lab = load_labels(a.ndis)
    A = sorted((lab[s["name"]], s["name"]) for s in S.values() if s["module"])
    alle = [
        (n, *f)
        for (p, n), (q, _) in zip(A, A[1:] + [(2 * WORDS, "")])
        for f in Z.fehler(DIS, p, min(q, Z.ende_von(DIS, p)))  # stock_main() hat kein return
    ]
    W = random.Random(a.s).sample(alle, min(a.n, len(alle)))
    with mp.get_context("fork").Pool(None) as P:
        C_ = sorted(P.map(deckung, [n for n in D.SZ if not n.startswith("zufall")], 1), key=lambda x: x[1])
        print(f"{len(alle)} moegliche Fehler, {len(W)} ausgelost", flush=True)
        J = [(p, art, t, [n for n, _, b in C_ if b[p >> 1]][: a.k]) for _, p, art, t in W]
        nm = {p: n for n, p, _, _ in W}
        g = u = o = 0
        U = []
        for (p, art, alt, neu, n), j in zip(P.imap(probe, J, 1), J):
            if n:
                g += 1
            elif j[3]:
                u += 1
                weiter = [n for n, _, b in C_ if b[p >> 1] and n not in ZEITABHAENGIG][a.k : a.k + 60]
                U.append((nm[p], p, art, alt, neu, weiter))
                print(f"   uebersehen {nm[p]} {p:x} {art}: {' '.join(alt.split())} -> {neu}", flush=True)
            else:
                o += 1
        print(
            f"Probe: {g}/{len(W)} eingebaute Fehler gefunden, {u} uebersehen, {o} an Stellen, die kein Szenario erreicht",
            flush=True,
        )
        if a.nach and U:
            nachpruefen(P, U)


if __name__ == "__main__":
    main()
