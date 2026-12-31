#!/usr/bin/env python3
"""check_docs.py -- prueft, ob Register, Kommandos, Seiten, Anschluesse und Funktionen aus src/ in docs/ vorkommen.
Geprueft wird das Vorkommen der Werte, nicht die Beschreibung ihrer Wirkung."""

import re, glob, os

S = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
src = S + "/src/"
D = S + "/docs/"
R = lambda f: open(f).read()
code = {os.path.basename(f): R(f) for f in sorted(glob.glob(src + "*.c"))}
allc = "\n".join(code.values())
glb = R(src + "globals.h")
regs = {m[1]: int(m[2], 16) for m in re.finditer(r"#define (\w+)\s+(0x[0-9a-f]+)\s*$", R(src + "regs.h"), re.M)}
doc = {os.path.basename(f): re.sub(r"(?ms)^```.*?^```", "", R(f)) for f in glob.glob(D + "*.md")}
d3 = doc["register.md"]
# Funktionskoerper zeilenweise
bodies = {}
loc = {}
cur = None
for f, t in code.items():
    prev = ""
    cur = None
    for l in t.split("\n"):
        if l == "{":
            m = re.search(r"(\w+)\((?!.*\w\()", prev)
            cur = prev.split("(")[0].split()[-1].lstrip("*")
            bodies[cur] = []
            loc[cur] = f
        elif l == "}":
            cur = None
        elif cur:
            bodies[cur].append(l)
        if cur is None or not bodies.get(cur):
            if l.strip() and l[0] not in " \t{}":
                prev = l if "(" in l else prev
body = lambda f: "\n".join(bodies[f])


def val(x):
    x = x.strip().rstrip("uUlL")
    if x in regs:
        return regs[x]
    try:
        return int(x, 0)
    except ValueError:
        return None


H = r"(?<![0-9A-Za-z])[0-9A-F]{2}(?![0-9A-Za-z])"


def sec(a, b):
    i = d3.index(a)
    return d3[i : d3.index(b, i + 5)]


def cells(t, n=0):
    s = set()
    for l in t.split("\n"):
        if l.startswith("|"):
            c = [y.strip() for y in l.strip("|").split("|")]
            if len(c) > n:
                s |= {int(h, 16) for h in re.findall(H, c[n])}
    return s


err = 0


def chk(name, need, have):
    global err
    miss = sorted((x for x in need if x not in have), key=str)
    err += len(miss)
    print(f"{name}: {len(need)} geprueft, fehlt:", [hex(x) if isinstance(x, int) else x for x in miss])


s1, s2, s3 = (
    sec("## Register schreiben", "## DRC-Codes"),
    sec("## DRC-Codes", "## Blöcke und Anfragen"),
    sec("## Blöcke und Anfragen", "## Register F1"),
)
have = set()
for l in s1.split("\n"):
    if l.startswith("|"):
        r = [y.strip() for y in l.strip("|").split("|")]
        for p in re.findall(r"([0-9A-F]{2}) (\w+)", r[1]):
            have.add((r[0],) + p)
trip = set()
drc = set()
rw = set()
for m in re.finditer(r"\breg_write\(([^,;]+), ([^,;]+), (.+?)\);", allc):
    a, b, c = map(val, m.groups())
    rw.add(a)
    if a == 0x48:
        drc.add(b)
    elif b is not None:
        trip.add((f"{a:02X}", f"{b:02X}", f"{c:02X}" if c is not None else "var"))
two = {t[:2] for t in have}
chk("reg_write-Tripel", {t if t[2] != "var" else t[:2] for t in trip}, have | two)
chk("reg_write-Register", rw - {None}, cells(s1))
chk("DRC-Codes", drc - {None}, cells(s2))
print(
    "  DRC nur in Doku:",
    [hex(x) for x in cells(s2) - drc],
    "| Tripel nur in Doku:",
    sorted(t for t in have if t not in trip and t[0] != "48"),
)
blk = {val(m[2]) for m in re.finditer(r"\b(reg_write_block|link_send_long|cne_write)\(([^,;)]+)", allc)} - {None}
p0, p1 = s3.split("Angefordert werden:")
chk("Block-Register", blk, cells(p0))
rd = {
    ("03" if m[1] == "1" else "01", val(m[2]))
    for m in re.finditer(r"\blink_request_and_dispatch\((\d), ([^)]+)\)", allc)
}
rd |= {
    ("01" if m[1] == "reg_read" else "03", val(m[2]))
    for m in re.finditer(r"\b(reg_read|block_read)_req\(([^)]+)\);", allc)
    if val(m[2]) is not None
}
chk("Anfragen", rd, {(a, int(b, 16)) for a, b in re.findall(r"\| (0[13]) \| ([0-9A-F]{2}) \|", p1)})


def cases(t):
    r = {}
    for l in t.split("\n"):
        for m in re.finditer(r"\bcase ([^:]+):", l):
            r.setdefault(len(l) - len(l.lstrip()), []).append(val(m[1]))
    return r


A, B = body("link_dispatch").split("} else if (g_rx_type == 3) {")
ca, cb = cases(A), cases(B)
s4, s5, s6, s7 = (
    sec("## Register F1", "## Register F0"),
    sec("## Register F0", "## Kurzantworten"),
    sec("## Kurzantworten", "## Blöcke vom Modul"),
    sec("## Blöcke vom Modul", "## Codes"),
)
top = min(ca)
chk("Typ 1 Register", set(ca[top]), cells(s6) | {int(x, 16) for x in re.findall(r"### Register ([0-9A-F]{2})", s6)})
chk("Typ 3 Register", set(cb[min(cb)]), cells(s7[: s7.index("### Externe")]))
chk(
    "Typ 1 Unterwerte",
    {x for k in ca if k > top for x in ca[k]} | {val(x) for x in re.findall(r"g_rx_v[12] == (\w+)", A)},
    cells(s6) | cells(s6, 1) | cells(s6, 2) | {int(x, 16) for x in re.findall(H, s6)},
)
f1 = B[B.index("case 0xf1:") : B.index("case 0xf0:")]
cf = cases(f1)
i4 = s4.index("### Modul → PIC")
chk("F1 Kommandos", {x + 2 for x in cf[sorted(cf)[1]]}, cells(s4[i4:]))
fs = {val(m[1]) for m in re.finditer(r"g_ctl_reply0 = (\w+);", allc)} - {None, 0}
chk("F1 Meldungen", fs, {int(x, 16) for x in re.findall(r"^\| `([0-9A-F]{2})", s4[:i4], re.M)})
hc = body("handle_remote_command")
ch = cases(hc)
t = min(ch)
tab = s5[s5.index("### Modul → PIC") :]
j = tab.index("**Kommando 06**")
t06 = tab[j:]
tab = tab[:j]
ow = tab[tab.index("Ohne Wirkung") : tab.index("und alles")]
lock = set()
seg = hc[: hc.rindex("goto L_0137ce;")].split("\n")
while seg:
    l = seg.pop().strip()
    if not l:
        continue
    m = re.fullmatch(r"case (\w+):", l)
    if not m:
        break
    lock.add(val(m[1]))
owv = {int(x, 16) for x in re.findall(H, ow)}
chk("F0 Kommandos", set(ch[t]), cells(tab) | owv)
print("  Sperrliste gleich:", lock == owv, len(lock))
ls = hc.split("\n")
pad = " " * t
a6 = ls.index(pad + "case 6:")
a7 = ls.index(pad + "case 7:")
k = cases("\n".join(ls[a6 + 1 : a7]))
chk("Kommando 06", set(k[min(k)]), cells(t06))
u = body("ui_refresh")
ui = cases(u)
up = s5[s5.index("### PIC → Modul") : s5.index("### Modul → PIC")]
chk("ui_refresh Bereiche", set(ui[min(ui)]), cells(up))
chk("ui_refresh Meldungen", {val(m) for m in re.findall(r"g_sys_cmd2 = (\w+);", u)} - {None}, cells(up, 1))
print("module_command:", sorted(set(re.findall(r"module_command\((\d), (\d)\)", allc))))
tx = {m[1]: m[2] for m in re.finditer(r'#define (TXT_\w+)\s+\S+\s+/\* "(.*)"', R(src + "texts.h"))}
chk(
    "CnE-Schluessel",
    {tx[m] for m in re.findall(r"cne_command\((TXT_\w+)", allc)},
    {x for x in tx.values() if x in d3 or "…/" + x.split("/")[-1] + "`" in d3},
)
seq = [tx[m] for m in re.findall(r"cne_command\((TXT_\w+), 1", A)]
dseq = re.findall(r"^\| \d+ \| `([^`]+/[^`]+)`", d3, re.M)
print("  CnE-Reihenfolge gleich:", seq == dseq, len(seq))
print("  ", [x for x in zip(seq, dseq) if x[0] != x[1]][:4], len(dseq)) if seq != dseq else None
d4 = doc["hardware.md"]
chk(
    "Konsole",
    {tx[m] for m in re.findall(r"STR_EQ\(console_line, (TXT_\w+)\)", allc)} | set("1234567"),
    set(re.findall(r"`([^`]+)`", d4)),
)
chk(
    "IR-Codes",
    {v for k, v in regs.items() if k.startswith("IR_")},
    {int(x, 16) for x in re.findall(r"^\| (4[0-9A-F]{2}) \|", d4, re.M)},
)
pg = doc["ablaeufe.md"]
pg = pg[pg.index("| Seite | Funktion") : pg.index("Einige Namen der")]
chk("Seiten", {v for k, v in regs.items() if k.startswith("PAGE_")}, {int(x, 16) for x in re.findall(H, pg)})
pins = re.findall(r"#define (\w+)\s+(?:LAT|PORT)([A-G]), (\d+)", R(src + "regs.h"))
chk(
    "Ausgaenge",
    {f"R{b}{c} | `{a}`" for a, b, c in pins},
    {f"R{x[0]} | `{x[1]}`" for x in re.findall(r"^\| R(\w+) \| `(\w+)`", d4, re.M)},
)
fn = (
    set(re.findall(r"\b(\w+)\(", R(src + "functions.h")))
    | set(bodies)
    | set(re.findall(r"#define (\w+)\(", R(src + "fw.h")))
)
for f, t in doc.items():
    for m in re.finditer(r"`(?:(\w+\.c): )?(\w+)\(", t):
        if m[2] not in fn:
            print("unbekannte Funktion", f, m[2])
        elif m[1] and loc.get(m[2]) not in (None, m[1]):
            print("falsche Datei", f, m[0], loc[m[2]])
    for l in re.findall(r"\]\(([\w-]+\.md)", t):
        if l not in doc:
            print("toter Link", f, l)
    if t.count("```") % 2:
        print("Codeblock offen", f)
    for m in set(re.findall(r"\b(g_\w+|g(?:8|16|32)_[0-9a-f]{4})\b", t)):
        if m not in glb:
            print("unbekannte Variable", f, m)
print("Luecken gesamt:", err)
