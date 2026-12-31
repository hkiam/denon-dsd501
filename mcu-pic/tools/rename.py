#!/usr/bin/env python3
"""rename.py -- Variable oder Funktion im gesamten C-Code umbenennen.

  tools/rename.py <alt> <neu> ["Beschreibung"]

Aendert src/*.c und src/*.h sowie bei Funktionen config/symbols.csv (der Prueftstand
ordnet ueber die Adresse zu, Tests laufen also unveraendert weiter)."""

import csv, glob, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")


def rename(old, new, desc=None):
    if not re.match(r"[A-Za-z_]\w*$", new):
        raise SystemExit(f"ungueltiger Name {new}")
    files = {f: open(f).read() for f in glob.glob(f"{ROOT}/src/*.[ch]")}
    if any(re.search(rf"\b{new}\b", t) for t in files.values()):
        raise SystemExit(f"{new} wird schon verwendet")
    n = 0
    for f, t in files.items():
        t2, k = re.subn(rf"\b{old}\b", new, t)
        n += k
        if desc and f.endswith("globals.h"):
            t2 = re.sub(
                rf"(?m)^(extern volatile \w+\s+{new}\s+RAM_AT\([^)]*\);)(?:\s*/\*.*\*/)?$",
                lambda m: f"{m[1]}   /* {desc} */",
                t2,
            )
            t2 = re.sub(rf"(?m)^(#define {new}\s+\S.*?u\))(?:\s*/\*.*\*/)?$", lambda m: f"{m[1]}   /* {desc} */", t2)
        if t2 != t:
            open(f, "w").write(t2)
    if not n:
        raise SystemExit(f"{old} nicht gefunden")
    p = f"{ROOT}/config/symbols.csv"
    rows = list(csv.DictReader(open(p)))
    if any(r["name"] == old for r in rows):
        for r in rows:
            if r["name"] == old:
                r["name"] = new
                r["desc"] = desc or r["desc"]
        with open(p, "w", newline="") as f:
            w = csv.DictWriter(f, list(rows[0]), lineterminator="\n")
            w.writeheader()
            w.writerows(rows)
    return n


if __name__ == "__main__":
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    print(rename(*sys.argv[1:4]), "Stellen geaendert")
