#!/usr/bin/env python3
"""gegenprobe.py -- prueft die Tests: baut je Funktion einen Fehler ein und sieht nach, ob er auffaellt.

  gegenprobe.py [-n ANZAHL] [-s SAAT] [--lauf] [funktion ...]

Moegliche Fehler: vertauschter Vergleich, geaenderte Konstante, UND statt ODER, weggelassene Anweisung.
Ohne Funktionsnamen werden ANZAHL Funktionen ausgelost.  --lauf nimmt zusaetzlich den Doppellauf zu Hilfe (langsam).
Voraussetzung: tools/build.sh ist gelaufen."""

import argparse, glob, os, random, re, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

R = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
T = f"{R}/build/gegenprobe"
FN = re.compile(r"(?ms)^(?!static|KEEP)[a-z][\w \*]*?\b(\w+)\([^;{]*\)\s*\n\{\n(.*?)^\}")
CMP = {" == ": " != ", " != ": " == ", " <= ": " < ", " >= ": " > ", " < ": " <= ", " > ": " >= "}


def fehler(b):
    """[(Anfang, Ende, Ersatz, Art)] innerhalb eines Funktionsrumpfs"""
    L = [(m.start(), m.end(), CMP[m[0]], "Vergleich") for m in re.finditer(r" (==|!=|<=|>=|<|>) ", b)]
    L += [
        (m.start(), m.end(), " || " if "&&" in m[0] else " && ", "Verknuepfung") for m in re.finditer(r" (&&|\|\|) ", b)
    ]
    L += [(m.start(), m.end(), str(int(m[0]) + 1), "Konstante") for m in re.finditer(r"(?<=[ (])\d{1,3}(?=[;),])", b)]
    L += [
        (m.start() + len(m[1]), m.end(), ";", "Anweisung fehlt")
        for m in re.finditer(r"(?m)^( +)(g\w+ = [^;]+|\w+\([^;{]*\));$", b)
        if not re.search("unreachable|jump_to", m[0])
    ]
    zeile = lambda p: b[b.rfind("\n", 0, p) + 1 : b.find("\n", p)]
    return [
        x for x in L if not re.search(r"aligned|__asm__|^\s*(case|volatile|const|u?int\d+_t|struct)\b", zeile(x[0]))
    ]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("namen", nargs="*")
    ap.add_argument("-n", type=int, default=20)
    ap.add_argument("-s", type=int, default=1)
    ap.add_argument("--lauf", action="store_true")
    a = ap.parse_intermixed_args()
    r = random.Random(a.s)
    F = {}
    for f in sorted(glob.glob(f"{R}/src/*.c")):
        s = open(f).read()
        for m in FN.finditer(s):
            if fehler(m[2]) and not m[1].startswith("isr_"):
                F[m[1]] = (f, s, m.start(2), m[2])
    fehlt = [n for n in a.namen if n not in F]
    if fehlt:
        raise SystemExit(f"unbekannt oder ohne Fehlermoeglichkeit: {fehlt}")
    gut = open(f"{R}/build/dsd501_conv.bin", "rb").read()

    def eins(n):
        f, s, p, b = F[n]
        x, y, neu, art = r.choice(fehler(b))
        d = f"{T}/{n}"
        shutil.rmtree(d, ignore_errors=True)
        shutil.copytree(f"{R}/src", d + "/src")
        shutil.copytree(f"{R}/config", d + "/config")
        open(f"{d}/src/{os.path.basename(f)}", "w").write(s[: p + x] + neu + s[p + y :])
        wo = f"{os.path.basename(f)}:{s.count(chr(10), 0, p + x) + 1}  {art}: {b[x:y].strip()} -> {neu.strip()}"
        run = lambda *m: subprocess.run(
            [f"{R}/tools/build.sh", *m], env=dict(os.environ, ROOT=d), capture_output=True, text=True
        )
        e = run("test", n)
        bau = f"{d}/out/dsd501_conv.bin"
        if "Build fehlgeschlagen" in e.stdout:
            res = "baut nicht"
        elif os.path.exists(bau) and open(bau, "rb").read() == gut:
            res = "ohne Wirkung"
        elif e.returncode:
            res = "gefunden"
        elif run("deep", n).returncode or a.lauf and run("lauf", "-s", "1").returncode:
            res = "gefunden"
        else:
            res = "UEBERSEHEN"
        shutil.rmtree(d, ignore_errors=True)
        return n, res, wo

    namen = a.namen or r.sample(sorted(F), min(a.n, len(F)))
    Z = {}
    with ThreadPoolExecutor(4) as P:
        for n, res, wo in P.map(eins, namen):
            Z[res] = Z.get(res, 0) + 1
            print(f"{res:13s}{n:28s}{wo}", flush=True)
    print("Gegenprobe:", ", ".join(f"{v} {k}" for k, v in sorted(Z.items())))


if __name__ == "__main__":
    main()
