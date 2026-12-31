#!/usr/bin/env python3
"""simtest.py -- eigenen Emulator (emu.py) gegen Microchips Simulator sim30 pruefen.

  simtest.py <raw.dis> <neu.dis> <arbeitsordner unter build/> [LAEUFE]

Jede Befehlsform, die in einem der beiden Images vorkommt, laeuft mit zufaelligen Registern, Flags und
Speicherinhalten in beiden Simulatoren.  Verglichen werden W0-W14, C/Z/OV/N und der beschriebene Speicher.
Nicht enthalten: Spruenge/Aufrufe, Stackbefehle mit W15, Table-Zugriffe, disi, reset.
"""

import os, random, re, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emu import *
from stocklib import load_dis

R = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../.."))
SCR, RES, END = 0x0900, 0x1000, 0x7F00
SKIPOP = {
    "bra",
    "call",
    "goto",
    "rcall",
    "return",
    "retfie",
    "retlw",
    "reset",
    "disi",
    "lnk",
    "ulnk",
    "push",
    "pop",
    "tblrdl",
    "tblrdh",
    "tblwtl",
    "tblwth",
    "break",
    ".pword",
    "msc",
    "...",
    "nop",
    "nopr",
    "repeat",
    "div",
}


class C2(CPU):
    def load(s, a, b):
        if a & 0xFFFE == 0x42:
            return s.C | s.Z << 1 | s.OV << 2 | s.N << 3
        return super().load(a, b)

    def store(s, a, v, b):
        if a & 0xFFFE == 0x42:
            s.C, s.Z, s.OV, s.N = v & 1, v >> 1 & 1, v >> 2 & 1, v >> 3 & 1
            return
        super().store(a, v, b)


def forms(files):
    F = {}
    rep = set()
    for f in files:
        D = load_dis(f)
        prev = ""
        for pa in sorted(D):
            t = re.sub(r"\s+", " ", (D[pa][1] or "").strip().lower())
            if not t:
                continue
            op = t.split()[0].split(".")[0]
            if (
                prev.startswith("repeat #")
                and op != "div"
                and op not in SKIPOP
                and "w15" not in t
                and int(prev.split("#")[1], 0) <= 20
            ):
                rep.add((prev, t))
            prev = t
            if op == "div":
                F["repeat #17\n " + t] = 1
                continue
            if op in SKIPOP or "w15" in t or not re.match(r"[a-z0-9]+(\.[a-z]+)?$", t.split()[0]):
                continue
            F[re.sub(r"(?<![#\w+-])0x([0-9a-f]+)", lambda m: "ODD" if int(m[1], 16) & 1 else "EVN", t)] = 1
    for a, b in rep:
        F[a + "\n " + re.sub(r"(?<![#\w+-])0x([0-9a-f]+)", lambda m: "ODD" if int(m[1], 16) & 1 else "EVN", b)] = 1
    for c in "z nz c nc n nn ov nov gt ge lt le gtu leu".split():
        F[f"bra {c}, 1f\n mov #0x5555, w13\n1:"] = 1
    return sorted(F)


def case(t, r):
    w = [
        r.choice([0, 1, 2, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFF, r.randrange(65536), r.randrange(65536)])
        for _ in range(15)
    ]
    byte = ".b" in t
    for m in re.finditer(r"\[(?:\+\+|--)?w(\d+)(?:\+\+|--)?(?:[+-](?:w(\d+)|0x[0-9a-f]+|\d+))?\]", t):
        w[int(m[1])] = SCR + 0x200 + 2 * r.randrange(0x100) + (byte and r.randrange(2) and "w" not in (m[2] or ""))
        if m[2]:
            w[int(m[2])] = 2 * r.randrange(16) if m[2] != m[1] else w[int(m[1])]
    m = re.search(r"div\.(\w+) w(\d+), w(\d+)", t)
    if m:
        d = int(m[3])
        n = int(m[2])
        w[d] = r.randrange(1, 0x7FFF)
        if m[1][1:] == "d":
            w[n + 1] = r.randrange(w[d]) // (4 if m[1][0] == "s" else 1)
    # Ziele, die als Zeiger dienen und zugleich Daten sind, bleiben unveraendert
    t = re.sub("EVN", lambda m: hex(SCR + 2 * r.randrange(0x300)), t)
    t = re.sub("ODD", lambda m: hex(SCR + 1 + 2 * r.randrange(0x300)), t)
    return w, r.randrange(16), t


def main():
    raw, new, wd = sys.argv[1:4]
    runs = int(sys.argv[4]) if len(sys.argv) > 4 else 4
    os.makedirs(wd, exist_ok=True)
    F = forms([raw, new])
    r = random.Random(5)
    jobs = [(t, *case(t, r)) for t in F for _ in range(runs)]
    per = (END - RES) // 32
    print(len(F), "Befehlsformen,", len(jobs), "Faelle")
    progs = [jobs[i : i + per] for i in range(0, len(jobs), per)]
    for k, J in enumerate(progs):
        L = [
            ".text",
            ".global __reset",
            "__reset:",
            f"mov #{SCR},w1",
            "mov #0x1357,w2",
            f"mov #{(RES - SCR) // 2},w3",
            "7: mov #25173,w4",
            "mul.uu w2,w4,w4",
            "mov #13849,w2",
            "add w4,w2,w2",
            "mov w2,[w1++]",
            "dec w3,w3",
            "bra nz,7b",
        ]
        for i, (f, w, sr, t) in enumerate(J):
            a = RES + 32 * i
            L += (
                [f"mov #{sr},w0", "mov w0,0x42"]
                + [f"mov #{v},w{n}" for n, v in enumerate(w)]
                + [t]
                + [f"mov w{n},{a + 2 * n}" for n in range(15)]
                + ["mov 0x42,w0", f"mov w0,{a + 30}"]
            )
        open(f"{wd}/s{k}.s", "w").write("\n".join(L + [".global done", "done: bra done", ".end"]) + "\n")
    rel = os.path.relpath(os.path.realpath(wd), R)
    sh = f"""for k in $(seq 0 {len(progs) - 1}); do xc16-gcc -mcpu=24FJ256GA106 -nostartfiles -nostdlib -T /opt/microchip/xc16/v2.10/support/PIC24F/gld/p24FJ256GA106.gld s$k.s -o s$k.elf 2>&1 | grep -iE 'error' | head -5
xc16-objdump -d s$k.elf > s$k.dis; A=$(xc16-nm s$k.elf | awk '$3=="done"{{print $1}}'); printf "LD pic24super\\nLC s$k.elf\\nRP\\nBS $A\\nE\\nDF {SCR:x} {END:x}\\nQ\\n" > s$k.cmd; timeout 300 sim30 s$k.cmd > s$k.out 2>&1; done"""
    subprocess.run(
        [
            "docker",
            "run",
            "--rm",
            "--network",
            "none",
            "--platform",
            "linux/amd64",
            "-v",
            f"{R}:/work",
            "-w",
            f"/work/{rel}",
            os.environ.get("XC16_IMAGE", "dsd501-xc16"),
            "bash",
            "-c",
            sh,
        ],
        check=True,
    )
    bad = {}
    n = 0
    for k, J in enumerate(progs):
        D = load_dis(f"{wd}/s{k}.dis")
        txt = open(f"{wd}/s{k}.dis").read()
        start, done = (int(re.search(rf"^([0-9a-f]+) <{q}>:", txt, re.M)[1], 16) for q in ("__reset", "_?done"))
        D[done] = (0x060000, "return")
        c = C2(Prog(D), bytearray(0x10010))
        c.W[15] = 0x8000 - 0x80
        c.run(start, 10**7)
        M = {}
        for l in open(f"{wd}/s{k}.out"):
            m = re.match(r".*Loc <([0-9a-f]+)>\s+((?:[0-9a-f]{4}\s*)+)", l)
            if m:
                a = int(m[1], 16)
                for x in m[2].split():
                    M[a] = int(x, 16)
                    a += 2
        if len(M) < 1000:
            raise SystemExit(f"sim30-Ausgabe s{k}.out nicht lesbar")
        g = lambda a: c.m[a] | c.m[a + 1] << 8
        for i, (f, w, sr, t) in enumerate(J):
            a = RES + 32 * i
            n += 1
            d = [(f"w{q}", hex(M[a + 2 * q]), hex(g(a + 2 * q))) for q in range(15) if M[a + 2 * q] != g(a + 2 * q)]
            x, y = M[a + 30] & 15, g(a + 30) & 15
            if x != y:
                d.append(("NVZC", f"{x:04b}", f"{y:04b}"))
            if d:
                bad.setdefault(f.split()[0] if not f.startswith("repeat") else f, []).append(
                    (t, [hex(v) for v in w[:6]], d)
                )
        e = [a for a in range(SCR, RES, 2) if M[a] != g(a)]
        if e:
            bad.setdefault("SPEICHER", []).append((f"s{k}", len(e), [(hex(a), hex(M[a]), hex(g(a))) for a in e[:4]]))
    print(f"{n} Faelle verglichen, {sum(map(len, bad.values()))} Abweichungen")
    for f, l in bad.items():
        print(f"  {f!r}: {len(l)}x, z. B. (sim30/emu)", *l[:2], sep="\n      ")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
