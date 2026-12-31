#!/usr/bin/env python3
"""gen_addr.py -- erzeugt src/globals_addr.s: die Adressen der in src/globals.h mit RAM_AT(...) deklarierten Variablen.
tools/gen_addr.py [src-verzeichnis]      (build.sh ruft es bei jedem Bau auf)"""

import os, re, sys

src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src")
h = open(f"{src}/globals.h").read()
v = re.findall(r"^extern volatile u?int(?:16|32)_t\s+(\w+)\s+RAM_AT\((0x[0-9a-f]+)\);", h, re.M)
if len(v) != len(re.findall(r"\bRAM_AT\(0x", h)) or len({n for n, _ in v}) != len(v):
    raise SystemExit("FEHLER: globals.h: Zeile mit RAM_AT unverstaendlich oder Name doppelt")
t = (
    "; globals_addr.s -- von tools/gen_addr.py aus globals.h erzeugt, nicht von Hand aendern\n"
    + "".join(f"        .global _{n}\n        .equ    _{n}, {a}\n" for n, a in v)
    + "        .end\n"
)
p = f"{src}/globals_addr.s"
if not os.path.exists(p) or open(p).read() != t:
    open(p, "w").write(t)
