#!/usr/bin/env python3
"""difftest.py -- Aequivalenztest C-Funktion gegen Original.

  difftest.py <image.bin> <raw.dis> <neu.dis> <symbols.csv> [-n LAEUFE] [name ...]

Je Lauf gleicher Zufallszustand fuer beide Seiten; verglichen werden
  * Reihenfolge und Inhalt aller SFR-Zugriffe (inkl. Lesen fluechtiger SFRs),
  * jeder Funktionsaufruf mit Argumenten (Unterfunktionen werden durch
    Zufalls-Rueckgaben ersetzt und veraendern dabei Globale der Funktion),
  * RAM-Endzustand 0x800..0x3FFF, Rueckgabewert und gerettete Register.

Signatur `ret:args`:  v void, b Byte, w Wort, l 32 Bit, p Zeiger (Stack-Zeiger
werden nur als solche verglichen), iN/oN Zeiger auf N gelesene/geschriebene
Bytes, V printf-artige Argumente auf dem Stack.
Optionen in sig nach '|':  addr=w/w setzt Startwerte; arg0=lo-hi begrenzt; frame=n: Puffer des Originals
enden bei Frame-Offset n, Laeufe mit Schreiben dahinter (Ueberlauf) werden verworfen.
"""

import argparse, os, random, re, sys, zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from stocklib import *
from emu import *
import presets


def parse_sig(s):
    core, *opts = (s or "v:").split("|")
    ret, _, a = core.partition(":")
    args = re.findall(r"[io]\d+|[bwlpV]", a)
    return ret or "v", args, dict(x.split("=") for x in opts)


# Pufferinhalt mitvergleichen: Funktion -> (Argument Zeiger, Argument Laenge) bzw. Zeichenketten bis zur Null
BUFLEN = {
    "reg_write_block": (2, 1),
    "link_send_long": (2, 1),
    "i2c1_write": (4, 2),
    "i2c1_write_ack": (4, 2),
    "extflash_program": (2, 3),
    "extflash_verify": (2, 3),
}
BITMAP = {
    "oled_draw_bitmap8": (0, 3, 1),
    "oled_draw_bitmap16": (0, 3, 2),
    "oled_draw_bitmap16_invert": (0, 3, 2),
}  # Zeiger, Breite, Bytes je Spalte
STRARG = {
    "uart1_puts": (0,),
    "cne_command": (0, 2),
    "oled_draw_text_ram": (1,),
    "oled_text_width_ram": (0,),
    "draw_text_centered": (0,),
}


def content(cpu, name):
    """Inhalt uebergebener Stackpuffer; feste Adressen deckt der RAM-Vergleich ab."""
    W = cpu.W
    o = []
    st = lambda v: STACK <= v < 0x7F00
    if name in BUFLEN:
        p, n = BUFLEN[name]
        if st(W[p]) and (W[n] & 0xFF) <= 0x40:
            o.append(bytes(cpu.m[W[p] : W[p] + (W[n] & 0xFF)]))
    if name in BITMAP:
        p, n, k = BITMAP[name]
        w = W[n] & 0xFF
        if st(W[p]) and w <= 128:
            o.append(bytes(cpu.m[W[p] : W[p] + (w + 1) * k]))  # gezeichnet wird eine Spalte mehr als die Breite
    for p in STRARG.get(name, ()):
        if st(W[p]):
            b = bytes(cpu.m[W[p] : W[p] + 100])
            o.append(b[: b.index(0)] if 0 in b else b"...")
    return o


def fmtargs(cpu, w15):
    """printf: letzter Push = Format, davor die Argumente."""
    f = cpu.m[w15 - 2] | cpu.m[w15 - 1] << 8
    s = ""
    e = f
    while len(s) < 200:
        c = cpu.load(e, 1) if e >= 0x8000 or e < 0x800 or e >= 0x800 else 0
        if not c:
            break
        s += chr(c)
        e += 1
    out = [f if f >= 0x8000 or f < STACK else "S"]
    p = w15 - 4
    for m in re.finditer(r"%[-0-9. ]*(l?)([a-zA-Z%])", s):
        if m[2] == "%":
            continue
        for _ in range(2 if m[1] else 1):
            v = cpu.m[p] | cpu.m[p + 1] << 8
            out.append("S" if m[2] == "s" and STACK <= v < 0x8000 else v)
            p -= 2
    return out


class Tester:
    def __init__(self, image, sdis, ndis, syms):
        W = load_words(image)
        self.S = syms
        self.old = Prog(load_dis(sdis), W)
        self.new = Prog(load_dis(ndis))
        self.pmap = {}
        self.entry = {}
        lab = load_labels(ndis)
        for a, s in syms.items():
            if s["module"]:
                if s["name"] not in lab:
                    raise SystemExit(f"{s['name']}: nicht im Listing")
                self.pmap[lab[s["name"]]] = a
                self.entry[a] = lab[s["name"]]
        # Von der Originalfunktion direkt adressierte Globale (fuer Seiteneffekte)
        self.stops = sorted(syms)
        self.budget = int(os.environ.get("BUDGET", 20))

    def globals_of(self, a):
        g = set()
        seen = set()
        st = [a]
        while st:
            pa = st.pop()
            while pa not in seen:
                seen.add(pa)
                e = self.old.d.get(pa)
                if not e or not e[1]:
                    break
                t = e[1]
                for h in re.findall(r"0x([0-9a-f]+)", "" if target(t) else t):
                    v = int(h, 16)
                    if 0x800 <= v < 0x3D32:
                        g.add(v)
                if t.startswith("bra"):
                    x = target(t)
                    if x:
                        st.append(x)
                    if re.match(r"bra\s+w", t):
                        q = pa + 2
                        while re.match(r"bra\s+0x", self.old.d[q][1] or ""):
                            st.append(q)
                            q += 2
                if is_end(t):
                    break
                pa += 4 if re.match(r"(call|goto)\s+0x", t) else 2
        return sorted(g)

    def one(self, prog, entry, sig, seed, init, regs, glob, strict=False, limit=8000, ov=None, watch=None):
        ret, args, _ = sig
        m = bytearray(init)
        ncall = [0]

        def hook(cpu, tg):
            if 0x51B0 < tg < 0x5E78:  # C-Runtime laeuft echt mit
                if cpu.watch is not None and tg in (0x51C2, 0x5260):
                    cpu.recent.append((cpu.steps + 30, "s", cpu.W[0], cpu.W[1]))
                return False
            k = ncall[0]
            ncall[0] += 1
            s = self.S.get(tg)
            w15 = cpu.W[15]
            only = None
            r = random.Random(zlib.crc32(f"{seed}/{k}/{tg}".encode()))
            ev = ["CALL", s["name"] if s else f"{tg:06x}"]
            outs = []
            if s and s["sig"]:
                n = 0
                only = parse_sig(s["sig"])[2].get("only")  # only=i:j:wert -> arg i zaehlt nur bei arg j == wert
                for a in parse_sig(s["sig"])[1]:
                    if a == "V":
                        ev.append(tuple(fmtargs(cpu, w15)))
                        continue
                    if a == "l":
                        n += n & 1
                        ev.append(cpu.W[n] | cpu.W[n + 1] << 16)
                        n += 2
                        continue
                    v = cpu.W[n]
                    n += 1
                    if a == "b":
                        ev.append(v & 0xFF)
                    elif a == "w":
                        ev.append("S" if STACK <= v < STACK + 0x800 else v)
                    else:
                        ev.append(v if not STACK <= v < 0x8000 else "S")
                        if a[0] == "i":
                            ev.append(bytes(cpu.load(v + i, 1) for i in range(int(a[1:]))))
                        if a[0] == "o":
                            outs.append((v, int(a[1:])))
            if only:
                i, j, v = only.split(":")
                if ev[2 + int(j)] != int(v, 16):
                    ev[2 + int(i)] = "*"
            if s:
                ev += content(cpu, s["name"])
            ev.append(("ram", zlib.crc32(cpu.m[0x800:STACK])))  # Speicherstand beim Aufruf
            cpu.trace.append(tuple(ev))
            for v, n in outs:
                for i in range(n):
                    cpu.m[v + i & 0x7FFF] = r.randrange(256)
            for i in range(8):
                cpu.W[i] = r.randrange(65536)
            rt = parse_sig(s["sig"])[0] if s and s["sig"] else "w"
            if rt == "b" or r.random() < 0.5:
                cpu.W[0] = cpu.W[0] & 0xFF00 | r.choice([0, 1, 2, 0xFF, cpu.W[0] & 0xFF])
            if rt == "l" and r.random() < 0.5:
                cpu.W[0], cpu.W[1] = r.choice([0, 0, 1]), 0
            if rt == "w" and r.random() < 0.5:
                cpu.W[0] = r.choice([0, 0, 1, 2])
            if rt != "v" and r.random() < 0.3:
                q = r.choice(self.pool)
                cpu.W[0] = q if rt != "b" else cpu.W[0] & 0xFF00 | q & 0xFF
            if glob and r.random() < 0.5:
                cpu.m[r.choice(glob)] = r.choice(self.pool) & 0xFF
            if ov:
                for ad, v in ov["poke"].get(k, ()):
                    cpu.m[ad] = v
                if k in ov["ret"]:
                    cpu.W[0], cpu.W[1] = ov["ret"][k], 0
            if cpu.watch is not None:
                cpu.recent.append((cpu.steps, "c", k, 0))
            cpu.ncall = k + 1
            return True

        c = CPU(prog, m, seed, hook, pmap=self.pmap if prog is self.new else None)
        c.W = list(regs)
        c.W[15] = STACK
        c.m[0x32] = 0
        c.strict = strict
        c.okind = self.okind
        c.rpool = self.rpool
        c.frame = int(sig[2]["frame"], 16) if strict is not None and "frame" in sig[2] and prog is self.old else None
        c.watch = watch
        if ov:
            c.rset = ov["rset"]
        err = None
        try:
            c.run(entry if prog is self.old else self.entry.get(entry, entry), limit)
        except EmuError as e:
            err = str(e)
        rv = {"v": None, "b": c.W[0] & 0xFF, "w": c.W[0], "p": c.W[0], "l": c.W[0] | c.W[1] << 16}[ret]
        return c, rv, err

    def compare(self, a, sig, hs, init, regs, glob, strict, ov, A, limit=8000):
        """Neue Funktion im selben Zustand ausfuehren; None = gleich, sonst Beschreibung."""
        if A[0].wild is not None:
            return "skip"
        B = self.one(self.new, a, sig, hs, init, regs, glob, limit=limit, ov=ov)
        la, lb = ("Schrittlimit" in (x[2] or "") for x in (A, B))
        if la != lb:  # langsamere Seite mit mehr Schritten wiederholen
            if la:
                A = self.one(self.old, a, sig, hs, init, regs, glob, strict, 300000, ov)
            else:
                B = self.one(self.new, a, sig, hs, init, regs, glob, False, 300000, ov)
            if A[0].wild is not None:
                return "skip"
        ka, kb = (re.sub(r" bei.*| 0x.*", "", e) if e else None for e in (A[2], B[2]))
        TA, TB = A[0].trace, B[0].trace
        if ka and ka == kb:  # beide enden gleichartig (z. B. Endlosschleife)
            k = min(len(TA), len(TB))
            if TA[:k] == TB[:k]:
                if (
                    "Schrittlimit" in ka and limit < 60000 and zlib.crc32(bytes(init[0x800:0xA00])) % 6 == 0
                ):  # stichprobenweise laenger laufen lassen
                    return self.compare(
                        a,
                        sig,
                        hs,
                        init,
                        regs,
                        glob,
                        strict,
                        ov,
                        self.one(self.old, a, sig, hs, init, regs, glob, strict, 60000, ov),
                        60000,
                    )
                return None
        if ka != kb:
            return f"Fehler alt={A[2]} neu={B[2]}"
        if TA != TB:
            for i in range(max(len(TA), len(TB))):
                x = TA[i] if i < len(TA) else None
                y = TB[i] if i < len(TB) else None
                if x != y:
                    return f"Spur[{i}] alt={fmt(x)} neu={fmt(y)} davor={[fmt(q) for q in TA[max(0, i - 3) : i]]}"
        if A[1] != B[1]:
            return f"Rueckgabe alt={A[1]:#x} neu={B[1]:#x}"
        if A[0].m[0x800:STACK] != B[0].m[0x800:STACK]:
            return (
                "RAM "
                + ", ".join(
                    f"{i:#x}:{A[0].m[i]:02x}/{B[0].m[i]:02x}" for i in range(0x800, STACK) if A[0].m[i] != B[0].m[i]
                )[:160]
            )
        if TA and TA[-1][0] in ("reset", "JUMP"):
            return None
        return "gerettete Register" if A[0].W[8:16] != B[0].W[8:16] else None

    def test(self, a, runs, verbose=True):
        s = self.S[a]
        sig = parse_sig(s["sig"])
        ret, args, opt = sig
        glob = [g for g in self.globals_of(a) if f"{g:04x}" not in opt]
        cov, errs = 0, 0
        nx = min((x for x in self.stops if x > a), default=CONFIG)
        strict = not any(
            re.search(r"(add|inc2?|mov)\S*\s+(w\d+, )?w14\b", self.old.d[p][1] or "")
            for p in range(a, nx, 2)
            if p in self.old.d
        )
        allpc = set()
        st = [a]
        pool = {0, 1, 2, 0xFF}  # erreichbare Befehle und Vergleichskonstanten
        while st:
            p = st.pop()
            while p not in allpc and p in self.old.d and a <= p < nx:
                allpc.add(p)
                t = self.old.d[p][1] or ""
                for h in re.findall(r"#0x([0-9a-f]+)", t):
                    v = int(h, 16)
                    pool.add(v)
                    pool.add(-v & 0xFF)
                    pool.add(v + 1 & 0xFFFF)
                x = target(t)
                if x and not t.startswith(("call", "rcall")):
                    st.append(x)
                if re.match(r"bra\s+w", t):
                    q = p + 2
                    while re.match(r"bra\s+0x", self.old.d[q][1] or ""):
                        st.append(q)
                        q += 2
                if is_end(t):
                    break
                p += 4 if re.match(r"(call|goto)\s+0x", t) else 2
        pairs = set()
        order = sorted(allpc)
        gset = set(glob)
        for i, p in enumerate(order):
            t = self.old.d[p][1] or ""
            if not re.match(r"(sub|subr|add|cp0|cp|and|btst)", t):
                continue
            gs, ks = set(), {0}
            for q in order[max(0, i - 6) : i + 1]:
                for h, v in re.findall(r"(#?)0x([0-9a-f]+)", self.old.d[q][1] or ""):
                    v = int(v, 16)
                    if v in gset:
                        gs.add(v)
                    elif h:
                        ks |= {v, -v & 0xFFFF, v + 1 & 0xFFFF}
            pairs |= {(g, k) for g in gs for k in ks}
        pairs = sorted(pairs)
        corpus = []
        pool = sorted(pool)
        self.pool = pool
        self.rpool = [x for x in pool if x < 0x100]
        covd = set()
        idle = 0
        self.skipped = 0
        self.okind = {
            int(h, 16) & ~1
            for p in range(a, nx, 2)
            if p in self.old.d
            for h in re.findall(r"#0x([0-9a-f]{2,3}),", self.old.d[p][1] or "")
            if 0x20 <= int(h, 16) < 0x800
        }
        import time

        t0 = time.time()
        for seed in range(runs * 400):
            if time.time() - t0 > self.budget:
                break
            if cov >= runs and (allpc <= covd or idle > runs * 15):
                break
            r = random.Random(seed * 7919 + a)
            init = bytearray(0x10010)
            mode = seed % 4
            for i in range(0x800, 0x4000):
                init[i] = r.randrange(256)
            if seed % 5 == 4:  # duenn besetzter Speicher: Suchschleifen laufen weiter
                for i in range(0x800, 0x3FC0):
                    init[i] = init[i] if r.random() < 0.15 else 0
            for i in range(0x40, 0x800):
                init[i] = r.randrange(256) if mode & 1 else 0
            for g in glob:
                init[g] = (
                    r.choice(pool) & 0xFF
                    if r.random() < 0.6
                    else r.choice([0, 0, 1, 2, 3, 4, 5, 8, 0x27, 0xFF, r.randrange(256)])
                )
                if r.random() < 0.7:
                    init[g ^ 1 if g ^ 1 not in glob else g] = init[g] if g ^ 1 in glob else 0
                elif g & 1 == 0 and r.random() < 0.5:
                    q = r.choice(pool)
                    init[g] = q & 0xFF
                    init[g + 1] = q >> 8
            for o, v in opt.items():
                if re.match(r"[0-9a-f]{3,4}$", o):
                    vals = [int(x, 16) for x in v.split("/")]
                    init[int(o, 16)] = r.choice(vals)
            regs = [r.randrange(65536) for _ in range(16)]
            n = 0
            fixed = {int(o, 16) for o in opt if re.match(r"[0-9a-f]{3,4}$", o)}
            for i, x in enumerate(args):
                if x == "l":
                    n += n & 1
                rg = opt.get(f"arg{i}")
                if rg:
                    if "/" in rg:
                        v = int(r.choice(rg.split("/")), 16)
                    else:
                        lo, hi = (int(q, 16) for q in rg.split("-"))
                        v = r.randint(lo, hi)
                elif x == "b" and r.random() < 0.6:
                    v = r.choice(pool) & 0xFF | r.randrange(256) << 8
                elif x == "b":
                    v = r.choice([0, 1, 2, 0x27, 0xFF, r.randrange(256)]) | r.randrange(256) << 8
                elif x == "w":
                    v = r.choice([0, 1, 5, 0x27, 0xFF, 0x100, 0xFFFF, r.randrange(0x3800), r.randrange(0x8000, 65536)])
                elif x == "l":
                    v = r.choice([0, 1, 0xFFFF, 0x10000, r.randrange(1 << 32)])
                elif x[0] in "pio":
                    v = 0x3E00 + 0x40 * i
                    for q in range(0x40):
                        init[v + q] = r.choice([0x27, 0xFF, 0, 1, r.randrange(256), r.randrange(256)])
                    if x == "p":
                        init[v + r.randrange(1, 0x3F)] = 0
                        init[v + 0x3F] = 0
                else:
                    v = 0
                regs[n] = v & 0xFFFF
                n += 1
                if x == "l":
                    regs[n] = v >> 16
                    n += 1
            hs = seed
            if corpus and r.random() < 0.75:  # Zustand mit neuer Abdeckung weiter veraendern
                hs, i0, r0, dyn = r.choice(corpus[-40:]) if r.random() < 0.6 else r.choice(corpus)
                init = bytearray(i0)
                regs = list(regs if r.random() < 0.15 else r0)
                if r.random() < 0.3:
                    hs = seed
                for _ in range(r.choice([1, 1, 2, 3, 6])):
                    if dyn and r.random() < 0.6:  # beobachteter Vergleich: Quelle auf Vergleichswert setzen
                        g, k = r.choice(dyn)
                        k = k + r.choice([0, 0, 0, 1, -1]) & 0xFFFF
                        if g < 0:
                            regs[-g - 1] = k
                        else:
                            init[g] = k & 0xFF
                            if g & 1 == 0 and k > 255:
                                init[g + 1] = k >> 8
                    elif pairs and r.random() < 0.85:
                        g, k = r.choice(pairs)
                        init[g] = k & 0xFF
                        if g & 1 == 0 and (k > 255 or r.random() < 0.5):
                            init[g + 1] = k >> 8
                    elif glob:
                        init[r.choice(glob)] = r.choice(pool) & 0xFF
                for o, v in opt.items():
                    if re.match(r"[0-9a-f]{3,4}$", o):
                        init[int(o, 16)] = int(r.choice(v.split("/")), 16)
            if "preset" in opt and (hs == seed or r.random() < 0.4):
                getattr(presets, opt["preset"])(r, init, regs)
            init0 = bytes(init)
            A = self.one(self.old, a, sig, hs, init, regs, glob, strict)
            if A[0].wild is not None or "kein Code" in (A[2] or ""):
                self.skipped += 1
                continue  # auch: Original stuerzt selbst ab
            new = (A[0].cov & allpc) - covd
            idle = 0 if new else idle + 1
            covd |= new
            if new:
                dyn = set()
                for x, y in A[0].cmps:
                    if x in A[0].src:
                        dyn.add((A[0].src[x], y))
                    if y in A[0].src:
                        dyn.add((A[0].src[y], x))
                    for q in range(min(8, len(args))):
                        if args[q] in "bw" and x == regs[q] & (0xFF if args[q] == "b" else 0xFFFF):
                            dyn.add((-q - 1, y))
                corpus.append((hs, init0, list(regs), sorted(dyn)))
            why = self.compare(a, sig, hs, init, regs, glob, strict, None, A)
            if why == "skip":
                self.skipped += 1
                continue
            if why:
                errs += 1
                if verbose:
                    print(f"  FEHLER {s['name']} seed={seed}: {why}")
                if errs >= 2:
                    break
            else:
                cov += 1
        # Zweite Phase: nie genommene Verzweigungen gezielt ansteuern
        reach = {}
        states = [(h, i0, r0, {"poke": {}, "ret": {}, "rset": {}}) for h, i0, r0, _ in corpus]
        r = random.Random(a)
        tries = {}

        def note(st, cv):
            for q in cv:
                reach.setdefault(q, []).append(st) if len(reach.get(q, ())) < 6 else None

        for st in states:
            note(st, self.one(self.old, a, sig, st[0], st[1], st[2], glob, strict, ov=st[3])[0].cov)
        t1 = time.time()
        while not errs and time.time() - t1 < self.budget:
            fr = []
            for p in covd:
                tx = self.old.d[p][1] or ""
                if not tx.startswith("bra") or p not in reach:
                    continue
                x = target(tx)
                succ = {x} if x and is_end(tx) else {x, p + 2} if x else set()
                if re.match(r"bra\s+w", tx):
                    q = p + 2
                    while re.match(r"bra\s+0x", self.old.d[q][1] or ""):
                        succ.add(q)
                        q += 2
                fr += [(p, q) for q in succ if q in allpc and q not in covd and tries.get((p, q), 0) < 60]
            if not fr:
                break
            p, q = min(r.sample(fr, min(len(fr), 4)), key=lambda z: tries.get(z, 0))
            tries[p, q] = tries.get((p, q), 0) + 1
            st = r.choice(reach[p])
            A = self.one(self.old, a, sig, st[0], st[1], st[2], glob, strict, ov=st[3], watch=p)[0]
            if not A.snap:
                continue
            stp, nc, rec, cm = r.choice(A.snap[:2] + A.snap[-2:])
            vals = {0, 1}
            for x, y in cm:
                vals |= {x, y, y + 1 & 0xFFFF, y - 1 & 0xFFFF}
            for z in range(p - 24, p, 2):
                for h in re.findall(r"#0x([0-9a-f]+)", self.old.d.get(z, (0, ""))[1] or ""):
                    vals |= {int(h, 16), 1 << (int(h, 16) & 15)}
            if re.match(r"bra\s+w", self.old.d[p][1]):
                vals |= {(q - p) // 2 - 1, (q - p) // 2}
            rec = [x for x in rec if x[0] > stp - r.choice([8, 14, 40])]
            if not rec or tries[p, q] % 20 == 7:  # reine Zaehlschleife: mit mehr Schritten weiterlaufen
                A2 = self.one(self.old, a, sig, st[0], st[1], st[2], glob, strict, 400000, ov=st[3])
                new = (A2[0].cov & allpc) - covd
                if new and A2[0].wild is None and "kein Code" not in (A2[2] or ""):
                    B = self.one(self.new, a, sig, st[0], st[1], st[2], glob, False, 400000, ov=st[3])
                    k = min(len(A2[0].trace), len(B[0].trace))
                    if A2[0].trace[:k] == B[0].trace[:k] and (
                        A2[2] or A2[0].m[0x800:STACK] == B[0].m[0x800:STACK] and A2[1] == B[1]
                    ):
                        covd |= new
                        cov += 1
                        note(st, A2[0].cov)
                    else:
                        errs += 1
                        print(f"  FEHLER {s['name']} Langlauf {p:06x}")
                continue
            for _ in range(10):
                ov = {
                    "poke": {k: list(v) for k, v in st[3]["poke"].items()},
                    "ret": dict(st[3]["ret"]),
                    "rset": dict(st[3]["rset"]),
                }
                init = bytearray(st[1])
                regs = list(st[2])
                for _ in range(r.choice([1, 1, 2])):
                    _, kd, u, w = r.choice(rec[-r.choice([2, 4, 40]) :])
                    v = r.choice(sorted(vals))
                    if kd == "r":
                        ov["rset"][u, w] = v | (v << 8 & 0xFF00 if v < 256 else 0)
                    elif kd == "c":
                        ov["ret"][u] = v
                    else:
                        if kd == "s":  # Zeichenkettenvergleich: RAM-Seite angleichen
                            d, sr = (u, w) if u < 0x8000 else (w, u)
                            wr = []
                            for z in range(40):
                                c = A.load(sr + z & 0xFFFF, 1)
                                wr.append((d + z, c))
                                if not c:
                                    break
                        else:
                            wr = [(u, v & 0xFF)] + ([] if w else [(u + 1, v >> 8)])
                        wr = [(d, c) for d, c in wr if 0x800 <= d < 0x3FC0 and f"{d:04x}" not in opt]
                        if nc and r.random() < 0.6:
                            ov["poke"].setdefault(r.choice([nc - 1, nc - 1, r.randrange(nc)]), []).extend(wr)
                        else:
                            for d, c in wr:
                                init[d] = c
                if "preset" in opt and r.random() < 0.15:
                    getattr(presets, opt["preset"])(r, init, regs)
                A2 = self.one(
                    self.old, a, sig, st[0], init, regs, glob, strict, 80000 if tries[p, q] > 20 else 8000, ov=ov
                )
                if A2[0].wild is not None or "kein Code" in (A2[2] or ""):
                    self.skipped += 1
                    continue
                new = (A2[0].cov & allpc) - covd
                if not new and r.random() > 0.05:
                    continue
                why = self.compare(a, sig, st[0], init, regs, glob, strict, ov, A2)
                if why == "skip":
                    continue
                if why:
                    errs += 1
                    if verbose:
                        print(f"  FEHLER {s['name']} Verzweigung {p:06x}->{q:06x}: {why}")
                    break
                cov += 1
                if new:
                    covd |= new
                    ns = (st[0], bytes(init), regs, ov)
                    note(ns, A2[0].cov)
                    break
        # Dritte Phase: Kombinationen.  Alle verglichenen Variablen zugleich auf ihre Vergleichswerte setzen; jeder neue
        # Pfad (Menge der genommenen Befehle) wird verglichen und weiter veraendert.  Volle Befehlsabdeckung allein
        # uebersieht Bedingungen wie "A == 1 && B == 6 && C == 0x10".
        cand = {}
        self.paths = set()
        t2 = time.time()
        r = random.Random(a + 1)
        fixed = {int(o, 16) for o in opt if re.match(r"[0-9a-f]{3,4}$", o)}
        for _, _, _, dy in corpus:
            for g, k in dy:
                cand.setdefault(g, {0, 1}).update((k, k + 1 & 0xFFFF, k - 1 & 0xFFFF))
        for g, k in pairs:
            cand.setdefault(g, {0, 1}).add(k)
        cand = {g: sorted(v) for g, v in cand.items() if g not in fixed}
        keys = sorted(cand)
        pool3 = [x for v in reach.values() for x in v] or states
        seen3 = {id(x): x for x in pool3}
        pool3 = list(seen3.values())
        idle = 0
        while not errs and pool3 and keys and idle < 3000 and time.time() - t2 < self.budget:
            st = r.choice(pool3[-60:]) if r.random() < 0.5 else r.choice(pool3)
            init = bytearray(st[1])
            regs = list(st[2])
            for g in r.sample(keys, min(len(keys), r.choice([1, 2, 3, 4, 6, 10, len(keys)]))):
                k = r.choice(cand[g])
                if g < 0:
                    regs[-g - 1] = k
                    continue
                init[g] = k & 0xFF
                if g & 1 == 0 and (k > 255 or g + 1 not in cand and r.random() < 0.7):
                    init[g + 1] = k >> 8
            if "preset" in opt and r.random() < 0.15:
                getattr(presets, opt["preset"])(r, init, regs)
            A = self.one(self.old, a, sig, st[0], bytes(init), regs, glob, strict, ov=st[3])
            if A[0].wild is not None or "kein Code" in (A[2] or ""):
                self.skipped += 1
                idle += 1
                continue
            h = hash(frozenset(A[0].cov & allpc))
            new = h not in self.paths
            idle = 0 if new else idle + 1
            if not new and r.random() > 0.1:
                continue
            why = self.compare(a, sig, st[0], bytes(init), regs, glob, strict, st[3], A)
            if why == "skip":
                self.skipped += 1
                continue
            if why:
                errs += 1
                if verbose:
                    print(f"  FEHLER {s['name']} Kombination: {why}")
                break
            cov += 1
            if new:
                self.paths.add(h)
                covd |= A[0].cov & allpc
                pool3.append((st[0], bytes(init), regs, st[3]))
        self.front = []  # Verzweigungen mit nie erreichtem Nachfolger
        for p in sorted(covd):
            tx = self.old.d[p][1] or ""
            x = target(tx)
            if tx.startswith("bra") and x:
                for q in {x} if is_end(tx) else {x, p + 2}:
                    if q not in covd:
                        self.front.append((p, q))
        self.erreicht = sorted(covd)
        return errs == 0, cov, len(covd), len(allpc), len(self.paths)


def fmt(e):
    if e is None:
        return "-"
    return "(" + " ".join(hex(x) if isinstance(x, int) else str(x) for x in e) + ")"


def _init(a):
    global _T
    _T = Tester(*a)


def _run(j):
    import io, contextlib

    b = io.StringIO()
    with contextlib.redirect_stdout(b):
        r = _T.test(*j)
    return j[0], r, b.getvalue(), _T.erreicht


def main():
    ap = argparse.ArgumentParser()
    for x in ("image", "sdis", "ndis", "symbols"):
        ap.add_argument(x)
    ap.add_argument("names", nargs="*")
    ap.add_argument("-n", type=int, default=200)
    ap.add_argument("-d", help="erreichte Befehle des Originals in diese Datei schreiben (fuer luecken.py)")
    a = ap.parse_intermixed_args()
    S = load_symbols(a.symbols)
    bad = n = 0
    jobs = []
    for ad, s in sorted(S.items()):
        if not s["module"] or (a.names and s["name"] not in a.names and s["module"] not in a.names):
            continue
        jobs.append((ad, a.n))
    if not jobs:
        raise SystemExit("FEHLER: keine Funktion oder kein Modul mit diesem Namen")
    import multiprocessing as mp

    with mp.Pool(None, _init, ((a.image, a.sdis, a.ndis, S),)) as P:
        res = sorted(P.imap_unordered(_run, jobs), key=lambda x: x[0])
    tc = ta = tp = 0
    if a.d:
        open(a.d, "w").write("\n".join(f"{p:x}" for x in res for p in x[3]))
    for ad, (ok, c, k, m, np), txt, _ in res:
        tc += k
        ta += m
        tp += np
        s = S[ad]
        n += 1
        bad += not ok
        print(txt, end="")
        print(
            f"{'ok    ' if ok else 'FEHLER'} {s['module']:10s} {s['name']:28s} {c:5d} Laeufe  Abdeckung {100 * k // max(1, m):3d}% ({k}/{m}) {np} Pfade"
        )
    print(
        f"{n - bad}/{n} Funktionen aequivalent, Befehlsabdeckung {100 * tc / max(1, ta):.1f}% ({tc}/{ta}), {tp} Pfade"
    )
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
