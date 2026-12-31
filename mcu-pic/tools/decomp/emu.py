"""emu.py -- PIC24F-Emulator auf Basis der objdump-Disassembly.

Zweck ist der Differenztest: eine Funktion laeuft mit festem Startzustand, alle
beobachtbaren Effekte (SFR-Zugriffe, Aufrufe) werden als Spur aufgezeichnet.
Fluechtige SFRs liefern eine reproduzierbare Pseudozufallsfolge je Adresse.
"""

import re, zlib


class EmuError(Exception):
    pass


# Register, deren Lesewert von der Hardware kommt
VOLATILE = {
    0x200,
    0x206,
    0x208,
    0x210,
    0x216,
    0x218,
    0x222,
    0x226,
    0x232,
    0x236,
    0x240,
    0x248,
    0x2CA,
    0x2D2,
    0x2DA,
    0x2E2,
    0x2EA,
    0x2F2,
    0x84,
    0x86,
    0x760,
    0x100,
    0x106,
    0x10A,
    0x114,
    0x118,
}
STACK = 0x4000

_op = re.compile(r"\[(\+\+|--)?w(\d+)(\+\+|--)?(?:([+-])(?:w(\d+)|(0x[0-9a-f]+|\d+)))?\]$")


def parse_operand(s):
    s = s.strip().lower()
    if s == "wreg":
        return ("wreg",)
    if s == "splim":
        return ("f", 0x20)
    m = re.match(r"w(\d+)$", s)
    if m:
        return ("w", int(m[1]))
    if s[0] == "#":
        return ("#", int(s[1:], 0))
    m = _op.match(s)
    if m:
        pre, r, post, sg, ri, off = m.groups()
        if ri:
            return ("x", int(r), int(ri))
        if off:
            return ("o", int(r), int(off, 0) * (-1 if sg == "-" else 1))
        return ("i", int(r), pre or "", post or "")
    if re.match(r"(0x[0-9a-f]+|\d+)$", s):
        return ("f", int(s, 0))
    raise EmuError("Operand " + s)


class Prog:
    """Programmspeicher + Disassembly eines Images."""

    def __init__(self, dis, words=None):
        self.d = dict(dis)
        if words:
            for pa, w in words.items():
                self.d.setdefault(pa, (w, "nop" if w == 0 else None))
        self.cache = {}

    def word(self, pa):
        e = self.d.get(pa & ~1)
        return e[0] if e else 0

    def ins(self, pa):
        c = self.cache.get(pa)
        if c:
            return c
        e = self.d.get(pa)
        if e is None or e[1] is None:
            raise EmuError(f"kein Code bei {pa:#x}")
        t = e[1]
        p = t.split(None, 1)
        mn = p[0].lower()
        ops = []
        if len(p) > 1:
            for o in p[1].split(","):
                o = o.strip()
                ops.append(
                    ("cc", o.lower())
                    if mn == "bra" and re.match(r"[A-Za-z]{1,3}$", o) and not re.match(r"[wW]\d", o)
                    else parse_operand(o)
                )
        size = 2
        if mn in ("mov.b", "mov.w") or "." in mn:
            base, suf = mn.split(".", 1)
        else:
            base, suf = mn, "w"
        n = 4 if base in ("call", "goto") and ops and ops[0][0] == "f" else 2
        c = self.cache[pa] = (base, suf, ops, n, t)
        return c


class CPU:
    def __init__(self, prog, mem, seed=0, hook=None, psvpag=1, pmap=None):
        self.p, self.m, self.seed, self.hook = prog, mem, seed, hook
        self.W = [0] * 16
        self.C = self.Z = self.N = self.OV = 0
        self.cov = set()
        self.src = {}
        self.cmps = []
        self.trace = []
        self.rd = {}
        self.steps = 0
        self.psv = psvpag
        self.accessed = set()
        self.wild = None
        self.strict = False
        self.okind = set()
        self.lo = self.hi = None
        self.frame = None
        self.top = None
        self.rpool = None
        self.rset = {}
        self.watch = None
        self.snap = []
        self.recent = []
        self.ncall = 0
        self.pmap = pmap or {}

    # -- Speicher -----------------------------------------------------------
    def rword(self, a):
        n = self.rd.get(a, 0)
        self.rd[a] = n + 1
        if self.watch is not None:
            self.recent.append((self.steps, "r", a, n))
        if (a, n) in self.rset:
            self.trace.append(("R", a))
            return self.rset[a, n]
        v = zlib.crc32(f"{self.seed}:{a}:{n}".encode())
        self.trace.append(("R", a))
        r = (v ^ v >> 16) & 0xFFFF
        if self.rpool and v >> 20 & 3:
            r = self.rpool[(v >> 4 & 0xFFFF) % len(self.rpool)] | (r & 0xFF00 if v & 1 else 0)
        return r

    def load(self, a, b):
        a &= 0xFFFF
        if a >= 0x8000:
            pa = self.psv << 15 | a & 0x7FFF
            w = self.p.word(pa)
            return (w >> 8 * (a & 1)) & 0xFF if b else w & 0xFFFF
        if not b and a & 1:
            raise EmuError(f"unausgerichtetes Lesen {a:#x}")
        if a < 0x20:
            return self.W[a >> 1] >> (8 * (a & 1)) & (0xFF if b else 0xFFFF)
        if a < 0x800 and a & ~1 in VOLATILE:
            v = self.rword(a & ~1)
            return (v >> 8 * (a & 1)) & 0xFF if b else v
        v = self.m[a] if b else self.m[a] | self.m[a + 1] << 8
        if 0x800 <= a < STACK:
            self.src[v] = a
            if self.watch is not None:
                self.recent.append((self.steps, "m", a, b))
        return v

    def store(self, a, v, b):
        a &= 0xFFFF
        if a >= 0x8000:
            raise EmuError(f"Schreiben in PSV {a:#x}")
        if not b and a & 1:
            raise EmuError(f"unausgerichtetes Schreiben {a:#x}")
        if a < 0x20:
            r = a >> 1
            if b:
                s = 8 * (a & 1)
                self.W[r] = self.W[r] & ~(0xFF << s) | (v & 0xFF) << s
            else:
                self.W[r] = v & 0xFFFF
            return
        if a < 0x800:
            v = v & 0xFF if a == 0x32 else v
            self.trace.append(("W", a, v & (0xFF if b else 0xFFFF), "b" if b or a == 0x32 else "w"))
            if a == 0x34:
                self.psv = v & 0xFF
        self.m[a] = v & 0xFF
        if not b:
            self.m[a + 1] = v >> 8 & 0xFF

    # -- Operanden ----------------------------------------------------------
    def ea(self, o, b):
        k = o[0]
        if k == "f":
            return o[1]
        if k == "o":
            return self.chk(self.W[o[1]] + o[2] & 0xFFFF, o[1])
        if k == "x":
            return self.chk(self.W[o[1]] + self.W[o[2]] & 0xFFFF, 14 if o[2] == 14 else o[1])
        if k == "i":
            r, pre, post = o[1], o[2], o[3]
            s = 1 if b else 2
            if pre:
                self.W[r] = self.W[r] + (s if pre == "++" else -s) & 0xFFFF
            a = self.chk(self.W[r], r)
            if post:
                self.W[r] = self.W[r] + (s if post == "++" else -s) & 0xFFFF
            return a
        raise EmuError(f"EA {o}")

    def chk(self, a, r):
        """Zeiger aus Zufallsdaten erkennen: Register-/SFR-Bereich, fremder Stack."""
        if r < 14 and (
            a < 0x20
            or a < 0x800
            and a & ~1 not in self.okind
            or a >= 0xFD80
            or 0x3FC0 <= a < STACK
            or STACK <= a < 0x8000
            and self.strict
        ):
            self.wild = a
        if (
            self.top
            and r < 14
            and STACK <= a < 0x8000
            and self.W[14] == self.top[0]
            and not self.top[0] <= a < self.top[1]
        ):
            self.wild = a
        if self.lo is not None and r < 14 and STACK <= a < 0x8000 and not self.lo <= a < self.hi:
            self.wild = a  # Ueberlauf eines lokalen Puffers
        return a

    def get(self, o, b):
        k = o[0]
        if k == "w":
            return self.W[o[1]] & (0xFF if b else 0xFFFF)
        if k == "wreg":
            return self.W[0] & (0xFF if b else 0xFFFF)
        if k == "#":
            return o[1] & (0xFF if b else 0xFFFF)
        return self.load(self.ea(o, b), b)

    def put(self, o, v, b):
        k = o[0]
        if k in ("w", "wreg"):
            r = o[1] if k == "w" else 0
            self.W[r] = self.W[r] & 0xFF00 | v & 0xFF if b else v & 0xFFFF
        else:
            self.store(self.ea(o, b), v, b)

    # -- ALU ----------------------------------------------------------------
    def nz(self, v, b, sticky=False):
        v &= 0xFF if b else 0xFFFF
        z = int(v == 0)
        self.Z = self.Z & z if sticky else z
        self.N = v >> (7 if b else 15) & 1
        return v

    def add(self, x, y, c, b, st=False):
        m = 0xFF if b else 0xFFFF
        h = 0x80 if b else 0x8000
        r = x + y + c
        self.C = int(r > m)
        self.OV = int(bool((x ^ r) & (y ^ r) & h))
        return self.nz(r, b, st)

    def sub(self, x, y, bw, b, st=False):
        m = 0xFF if b else 0xFFFF
        return self.add(x, ~y & m, 1 - bw, b, st)

    def cond(self, c):
        C, Z, N, V = self.C, self.Z, self.N, self.OV
        return {
            "z": Z,
            "nz": not Z,
            "c": C,
            "nc": not C,
            "geu": C,
            "ltu": not C,
            "n": N,
            "nn": not N,
            "ov": V,
            "nov": not V,
            "gt": not Z and N == V,
            "ge": N == V,
            "lt": N != V,
            "le": Z or N != V,
            "gtu": C and not Z,
            "leu": not C or Z,
        }[c]

    # -- Ausfuehrung --------------------------------------------------------
    def push(self, v):
        self.m[self.W[15]] = v & 0xFF
        self.m[self.W[15] + 1] = v >> 8 & 0xFF
        self.W[15] += 2

    def pop(self):
        self.W[15] -= 2
        return self.m[self.W[15]] | self.m[self.W[15] + 1] << 8

    def docall(self, tg, ret):
        if self.hook and self.hook(self, self.pmap.get(tg, tg)):
            return ret  # hook sieht die Originaladresse
        self.push(ret & 0xFFFF)
        self.push(ret >> 16)
        return tg

    def run(self, pc, limit=60000):
        self.push(0xFFFE)
        self.push(0x7F)
        while True:
            self.steps += 1
            if self.steps > limit:
                raise EmuError(f"Schrittlimit bei {pc:#x}")
            if pc == self.watch:
                self.snap.append(
                    (self.steps, self.ncall, [x for x in self.recent if x[0] > self.steps - 40], self.cmps[-1:])
                )
                self.recent = self.recent[-60:]
            self.cov.add(pc)
            op, sf, o, n, t = self.p.ins(pc)
            nx = pc + n
            b = sf == "b"
            nx = self.step(op, sf, o, b, pc, nx, t)
            if nx == 0x7FFFFE:
                return
            pc = nx

    def step(self, op, sf, o, b, pc, nx, t):
        W = self.W
        if op == "mov":
            if sf == "d":
                if o[0][0] == "w":
                    lo, hi = W[o[0][1]], W[o[0][1] + 1]
                else:
                    k, r, pre, post = o[0]
                    if pre == "--":
                        W[r] = W[r] - 4 & 0xFFFF
                    elif pre:
                        W[r] = W[r] + 4 & 0xFFFF
                    a = W[r]
                    lo, hi = self.load(a, 0), self.load(a + 2, 0)
                    if post:
                        W[r] = W[r] + (4 if post == "++" else -4) & 0xFFFF
                if o[1][0] == "w":
                    W[o[1][1]], W[o[1][1] + 1] = lo, hi
                else:
                    k, r, pre, post = o[1]
                    if pre:
                        W[r] = W[r] + (4 if pre == "++" else -4) & 0xFFFF
                    a = W[r]
                    self.store(a, lo, 0)
                    self.store(a + 2, hi, 0)
                    if post:
                        W[r] = W[r] + (4 if post == "++" else -4) & 0xFFFF
            else:
                v = self.get(o[0], b)
                if len(o) == 1:
                    self.nz(v, b)
                else:
                    if o[1][0] == "wreg" and o[0][0] == "f":
                        self.nz(v, b)
                    self.put(o[1], v, b)
        elif op in ("add", "addc", "sub", "subb", "subr", "subbr", "and", "ior", "xor"):
            if o[0][0] == "f":  # f {,WREG}
                x, y = self.get(o[0], b), W[0] & (0xFF if b else 0xFFFF)
                d = o[1] if len(o) > 1 else o[0]
            elif o[0][0] == "#":
                x, y, d = self.get(o[1], b), self.get(o[0], b), o[1]
            elif len(o) == 2:
                x, y, d = self.get(o[1], b), self.get(o[0], b), o[1]
            else:
                x, y, d = self.get(o[0], b), self.get(o[1], b), o[2]
            if op == "add":
                r = self.add(x, y, 0, b)
                (self.cmps.append((x, -y & (0xFF if b else 0xFFFF))) if d == ("i", 15, "", "") else None)
            elif op == "addc":
                r = self.add(x, y, self.C, b, True)
            elif op == "sub":
                r = self.sub(x, y, 0, b)
                (self.cmps.append((x, y)) if d == ("i", 15, "", "") else None)
            elif op == "subb":
                r = self.sub(x, y, 1 - self.C, b, True)
            elif op == "subr":
                r = self.sub(y, x, 0, b)
                (self.cmps.append((y, x)) if d == ("i", 15, "", "") else None)
            elif op == "subbr":
                r = self.sub(y, x, 1 - self.C, b, True)
            else:
                r = self.nz(x & y if op == "and" else x | y if op == "ior" else x ^ y, b)
            self.put(d, r, b)
        elif op in ("cp", "cpb"):
            x = self.get(o[0], b)
            y = self.get(o[1], b) if len(o) > 1 else W[0] & (0xFF if b else 0xFFFF)
            self.sub(x, y, 0 if op == "cp" else 1 - self.C, b, op == "cpb")
        elif op == "cp0":
            x = self.get(o[0], b)
            self.cmps.append((x, 0))
            self.sub(x, 0, 0, b)
        elif op in ("inc", "inc2", "dec", "dec2", "com", "neg"):
            if o[0][0] == "f":
                d = o[1] if len(o) > 1 else o[0]
            else:
                d = o[1]
            x = self.get(o[0], b)
            k = 2 if op[-1] == "2" else 1
            r = (
                self.add(x, k, 0, b)
                if op[:3] == "inc"
                else self.sub(x, k, 0, b)
                if op[:3] == "dec"
                else self.nz(~x, b)
                if op == "com"
                else self.sub(0, x, 0, b)
            )
            self.put(d, r, b)
        elif op == "clr":
            self.put(o[0], 0, b)
        elif op == "setm":
            self.put(o[0], 0xFFFF, b)
        elif op == "bra":
            if o[0][0] == "cc":
                return o[1][1] if self.cond(o[0][1]) else nx
            if o[0][0] == "w":
                v = W[o[0][1]]
                return nx + 2 * (v - 0x10000 if v & 0x8000 else v)
            return o[0][1]
        elif op == "goto" and o[0][0] == "f" and o[0][1] < 0x5100:
            self.trace.append(("JUMP", o[0][1]))
            return 0x7FFFFE
        elif op == "goto":
            return o[0][1] if o[0][0] == "f" else W[o[0][1]]
        elif op in ("call", "rcall"):
            return self.docall(o[0][1] if o[0][0] == "f" else W[o[0][1]], nx)
        elif op in ("return", "retfie", "retlw"):
            if op == "retlw":
                self.put(o[1], o[0][1], b)
            hi = self.pop()
            lo = self.pop()
            return (hi & 0x7F) << 16 | lo & 0xFFFE
        elif op == "lnk":
            self.push(W[14])
            W[14] = W[15]
            W[15] += o[0][1]
            (
                setattr(self, "lo", W[14]),
                setattr(self, "hi", W[15] if self.frame is None else W[14] + self.frame),
            ) if self.lo is None else None
        elif op == "ulnk":
            W[15] = W[14]
            W[14] = self.pop()
        elif op == "push":
            self.push(self.get(o[0], 0))
        elif op == "pop":
            v = self.pop()
            self.put(o[0], v, 0)
        elif op == "ze":
            v = self.get(o[0], 1)
            self.nz(v, 0)
            self.C = 1
            self.put(o[1], v, 0)
        elif op == "se":
            v = self.get(o[0], 1)
            v |= 0xFF00 if v & 0x80 else 0
            self.nz(v, 0)
            self.C = 1 - self.N
            self.put(o[1], v, 0)
        elif op in ("sl", "lsr", "asr"):
            bits = 8 if b else 16
            m = (1 << bits) - 1
            if len(o) == 3:
                x = self.get(o[0], 0)
                k = o[1][1] if o[1][0] == "#" else W[o[1][1]] & 31
                if op == "asr":
                    x = x - 0x10000 if x & 0x8000 else x
                r = x << k if op == "sl" else x >> k
                self.put(o[2], self.nz(r, 0), 0)
            else:
                x = self.get(o[0], b)
                d = o[1] if len(o) > 1 else o[0]
                if op == "sl":
                    self.C = x >> bits - 1
                    r = x << 1
                else:
                    self.C = x & 1
                    r = x >> 1
                    if op == "asr":
                        r |= x & 1 << bits - 1
                self.put(d, self.nz(r, b), b)
        elif op in ("rrc", "rlc", "rrnc", "rlnc"):
            bits = 8 if b else 16
            x = self.get(o[0], b)
            d = o[1] if len(o) > 1 else o[0]
            if op == "rrc":
                r = x >> 1 | self.C << bits - 1
                self.C = x & 1
            elif op == "rlc":
                r = x << 1 | self.C
                self.C = x >> bits - 1
            elif op == "rrnc":
                r = x >> 1 | (x & 1) << bits - 1
            else:
                r = x << 1 | x >> bits - 1
            self.put(d, self.nz(r, b), b)
        elif op == "mul":
            if o[0][0] == "f":
                r = self.get(o[0], b) * (W[0] & (0xFF if b else 0xFFFF))
                W[2] = r & 0xFFFF
                W[3] = r >> 16 if not b else W[3]
            else:
                x, y = self.get(o[0], 0), self.get(o[1], 0)
                s = lambda v: v - 0x10000 if v & 0x8000 else v
                r = (s(x) if sf[0] == "s" else x) * (s(y) if sf[1] == "s" and o[1][0] != "#" else y)
                d = o[2][1]
                W[d] = r & 0xFFFF
                W[d + 1] = r >> 16 & 0xFFFF
        elif op == "repeat":
            k = (o[0][1] if o[0][0] == "#" else W[o[0][1]]) + 1
            op2, s2, o2, n2, t2 = self.p.ins(nx)
            if op2 == "div":
                k = 1
            for _ in range(k):
                self.step(op2, s2, o2, s2 == "b", nx, nx + n2, t2)
            return nx + n2
        elif op == "div":
            sg = sf[0] == "s"
            dbl = sf[1:] == "d"
            r = o[0][1]
            x = W[r] | W[r + 1] << 16 if dbl else W[r]
            y = W[o[1][1]]
            if sg:
                bx = 32 if dbl else 16
                x -= (1 << bx) if x >> bx - 1 else 0
                y -= 0x10000 if y & 0x8000 else 0
            if y == 0:
                q, rm = 0, 0
            else:
                q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
                rm = x - q * y
            W[0], W[1] = q & 0xFFFF, rm & 0xFFFF
            self.Z = int(rm == 0)
            self.N = int(rm < 0)
        elif op in ("bset", "bclr", "btg"):
            bit = o[1][1]
            if o[0][0] == "f" and o[0][1] < 0x800:
                a = o[0][1]
                if b and a & 1:
                    a -= 1
                    bit += 8
                if a == 0x42:  # Statusregister
                    v = 1 if op == "bset" else 0
                    if bit == 0:
                        self.C = v
                    elif bit == 1:
                        self.Z = v
                    elif bit == 2:
                        self.OV = v
                    elif bit == 3:
                        self.N = v
                    return nx
                self.trace.append((op, a, bit))
                v = self.m[a] | self.m[a + 1] << 8
                v = v | 1 << bit if op == "bset" else v & ~(1 << bit) if op == "bclr" else v ^ 1 << bit
                self.m[a] = v & 0xFF
                self.m[a + 1] = v >> 8 & 0xFF
            else:
                if o[0][0] == "i":
                    a = self.ea(o[0], b)
                    oo = ("f", a)
                else:
                    oo = o[0]
                v = self.get(oo, b)
                v = v | 1 << bit if op == "bset" else v & ~(1 << bit) if op == "bclr" else v ^ 1 << bit
                self.put(oo, v, b)
        elif op == "btst":
            if o[1][0] == "#":
                v = self.get(o[0], b if o[0][0] == "f" else 0) >> o[1][1] & 1
            else:
                v = self.get(o[0], 0) >> (W[o[1][1]] & 15) & 1
            if sf == "c":
                self.C = v
            else:
                self.Z = 1 - v
        elif op in ("btss", "btsc"):
            v = self.get(o[0], b) >> o[1][1] & 1
            if v == (op == "btss"):
                return nx + self.p.ins(nx)[3]
        elif op in ("cpseq", "cpsne", "cpsgt", "cpslt"):
            x, y = self.get(o[0], b), self.get(o[1], b)
            s = (lambda v: v - 256 if v & 128 else v) if b else (lambda v: v - 65536 if v & 32768 else v)
            if {"cpseq": x == y, "cpsne": x != y, "cpsgt": s(x) > s(y), "cpslt": s(x) < s(y)}[op]:
                return nx + self.p.ins(nx)[3]
        elif op == "exch":
            r, q = o[0][1], o[1][1]
            W[r], W[q] = W[q], W[r]
        elif op == "swap":
            r = o[0][1]
            v = W[r]
            W[r] = v & 0xFF00 | (v & 15) << 4 | v >> 4 & 15 if b else v >> 8 | (v & 0xFF) << 8
        elif op in ("tblrdl", "tblrdh"):
            wl = self.wild
            a = (self.m[0x32] << 16) | self.ea(o[0], b)
            self.wild = wl
            w = self.p.word(a)
            v = w & 0xFFFF if op == "tblrdl" else w >> 16
            if b:
                v = v >> 8 * (a & 1) & 0xFF
            self.put(o[1], v, b)
        elif op in ("tblwtl", "tblwth"):
            v = self.get(o[0], b)
            wl = self.wild
            self.trace.append((op, self.m[0x32] << 16 | self.ea(o[1], b), v))
            self.wild = wl
        elif op in ("nop", "nopr", "clrwdt"):
            pass
        elif op == "disi":
            self.trace.append(("disi", o[0][1]))
        elif op == "reset":
            self.trace.append(("reset",))
            return 0x7FFFFE
        else:
            raise EmuError(f"{pc:#x}: {t}")
        return nx
