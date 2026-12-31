"""geraet.py -- Python-Seite des Geraetesimulators geraet.c.

Dev(prog) startet ein Abbild ab Reset; Modul() spielt das CX870-Modul (docs/protokoll.md, docs/register.md).
"""

import ctypes as C, os, re, struct, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from stocklib import *
from emu import parse_operand

HERE = os.path.dirname(os.path.abspath(__file__))
WORDS = 0x16000
MHZ = 4000000
OPS = "bad mov mov.d add addc sub subb subr subbr and ior xor cp cpb cp0 inc inc2 dec dec2 com neg clr setm bra braw brac goto gotow call callw return retfie retlw lnk ulnk push pop ze se sl lsr asr rrc rlc rrnc rlnc mulf mul.uu mul.ss mul.su mul.us repeat div.uw div.sw div.ud div.sd bset bclr btg btst.c btst.z btss btsc cpseq cpsne cpsgt cpslt exch swap tblrdl tblrdh tblwtl tblwth nop disi reset".split()
CC = {c: i for i, c in enumerate("z nz c nc n nn ov nov gt ge lt le gtu leu".split())}
CC.update(geu=2, ltu=3)
KIND = {1: "LAT", 2: "I2C1", 3: "I2C2", 4: "SPI", 5: "UART1", 6: "FRAME", 7: "RESET", 8: "NVM", 9: "WARN"}


def _opd(o):
    k = o[0]
    pp = {"": 0, "++": 1, "--": 2}
    if k == "w":
        return (1, o[1], 0, 0, 0)
    if k == "wreg":
        return (2, 0, 0, 0, 0)
    if k == "#":
        return (3, 0, 0, 0, o[1])
    if k == "f":
        return (4, 0, 0, 0, o[1])
    if k == "o":
        return (5, o[1], 0, 0, o[2])
    if k == "x":
        return (6, o[1], 0, 0, o[2])
    if k == "i":
        return (7, o[1], pp[o[2]], pp[o[3]], 0)
    if k == "cc":
        return (3, 0, 0, 0, CC[o[1]])


def encode(t):
    """Disassemblerzeile -> gepackter Befehl fuer geraet.c"""
    p = t.split(None, 1)
    mn = p[0].lower()
    ops = []
    if mn in ("nopr", "clrwdt"):
        mn = "nop"
    for o in p[1].split(",") if len(p) > 1 else []:
        o = o.strip()
        ops.append(
            ("cc", o.lower()) if mn == "bra" and o.lower() in CC and not re.match(r"0x", o) else parse_operand(o)
        )
    base, suf = mn.split(".", 1) if "." in mn else (mn, "w")
    n = 4 if base in ("call", "goto") and ops[0][0] == "f" else 2
    name = mn if mn in OPS else base
    if base == "rcall":
        name = "call"
    if base == "mul" and mn not in OPS:
        name = "mulf"
    if base in ("bra", "goto", "call", "rcall") and ops:
        if ops[0][0] == "cc":
            name = "brac"
        elif ops[0][0] == "w":
            name += "w"
        if name == "callw" or base != "rcall":
            pass
    if base == "btst" and suf not in ("c", "z"):
        name = "btst.z"
    if name not in OPS:
        return None
    b = int(suf == "b" or base == "btst" and suf == "b")
    q = [_opd(o) for o in ops] + [(0, 0, 0, 0, 0)] * (3 - len(ops))
    return struct.pack("<4B", OPS.index(name), b, n, len(ops)) + b"".join(struct.pack("<4Bi", *x) for x in q)


class Log(C.Structure):
    _fields_ = [("t", C.c_uint64), ("kind", C.c_uint32), ("a", C.c_uint32), ("v", C.c_uint32)]


_lib = None


def lib():
    global _lib
    if _lib:
        return _lib
    src = f"{HERE}/geraet.c"
    out = os.path.join(HERE, "..", "..", "build", "work", "geraet.so")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    if not os.path.exists(out) or os.path.getmtime(out) < os.path.getmtime(src):
        subprocess.run(["cc", "-O2", "-shared", "-fPIC", "-Wall", "-o", f"{out}.{os.getpid()}", src], check=True)
        os.replace(f"{out}.{os.getpid()}", out)
    L = C.CDLL(out)
    V, U, U64, I = C.c_void_p, C.c_uint32, C.c_uint64, C.c_int
    for n, r, a in (
        ("new", V, [V, V, U]),
        ("free", None, [V]),
        ("run", I, [V, U64]),
        ("queue", None, [V, C.c_char_p, I]),
        ("queued", I, [V]),
        ("event", None, [V, U64, I, I]),
        ("cyc", U64, [V]),
        ("pc", U, [V]),
        ("mem", V, [V]),
        ("flash", V, [V]),
        ("gram", V, [V]),
        ("touch", V, [V]),
        ("rtc", V, [V]),
        ("amp", V, [V]),
        ("dsp", V, [V]),
        ("pin", V, [V]),
        ("err", C.c_char_p, [V]),
        ("frame", I, [V, C.c_char_p]),
        ("logn", I, [V]),
        ("log", C.POINTER(Log), [V]),
        ("set", None, [V, I, U]),
        ("stat", U64, [V, I]),
        ("prof", C.POINTER(C.c_uint32), [V]),
        ("zweig", V, [V]),
        ("clone", V, [V]),
        ("nolog", None, [V]),
        ("neu", I, [V, V, I]),
        ("abbild", None, [V, V, V]),
        ("ruf", I, [V, U, V, U64]),
        ("w", C.c_uint16, [V, I]),
        ("prog", U, [V, U]),
    ):
        f = getattr(L, "dev_" + n)
        f.restype = r
        f.argtypes = a
    _lib = L
    return L


class Prog:
    """Abbild mit Befehlen; labels: Name -> Adresse"""

    def __init__(s, dis, words=None, labels=None):
        d = load_dis(dis) if isinstance(dis, str) else dis
        w = (C.c_uint32 * WORDS)(*[0xFFFFFF] * WORDS)
        ins = bytearray(28 * WORDS)
        for pa, x in (words or {}).items():
            w[pa >> 1] = x
        for pa, (x, t) in d.items():
            if pa >= 2 * WORDS:
                continue
            if not words or pa not in words:
                w[pa >> 1] = x
            if t:
                try:
                    e = encode(t)
                except Exception:
                    e = None
                if e:
                    ins[28 * (pa >> 1) : 28 * (pa >> 1) + 28] = e
        s.w, s.ins, s.labels = w, bytes(ins), labels or {}


class Dev:
    def __init__(s, prog, seed=1, d=None):
        s.L = lib()
        s.p = prog
        s.d = d or s.L.dev_new(C.cast(prog.w, C.c_void_p), prog.ins, seed)
        n = lambda f, k, t=C.c_uint8: C.cast(getattr(s.L, "dev_" + f)(s.d), C.POINTER(t * k)).contents
        s.m = n("mem", 0x10000)
        s.flash = n("flash", 0x400000)
        s.gram = n("gram", 8 * 132)
        s.touch = n("touch", 8)
        s.rtc = n("rtc", 16)
        s.amp = n("amp", 128)
        s.dsp = n("dsp", 0x2000, C.c_uint16)
        s.pins = n("pin", 7, C.c_uint16)

    def prog_wort(s, pa):
        return s.L.dev_prog(s.d, pa)

    def kopie(s):
        return Dev(s.p, d=s.L.dev_clone(s.d))

    def abbild(s, prog):
        s.L.dev_abbild(s.d, C.cast(prog.w, C.c_void_p), prog.ins)
        s.p = prog

    def ruf(s, pc, *w, takte=40000000):
        return s.L.dev_ruf(s.d, pc, C.cast((C.c_uint16 * 8)(*w), C.c_void_p), takte)

    def close(s):
        if s.d:
            s.L.dev_free(s.d)
            s.d = None

    @property
    def t(s):
        return s.L.dev_cyc(s.d)

    @property
    def ms(s):
        return s.t / (MHZ / 1000)

    def pin(s, port, bit, v, at=None):
        s.L.dev_event(s.d, s.t if at is None else int(at), "ABCDEFG".index(port), bit << 1 | v)

    def uart(s, u, data, at=None, gap=360):
        t = s.t if at is None else int(at)
        for i, b in enumerate(data):
            s.L.dev_event(s.d, t + i * gap, 15 + u, b)

    def run(s, until):
        return s.L.dev_run(s.d, int(until))

    def frame(s):
        b = C.create_string_buffer(4096)
        n = s.L.dev_frame(s.d, b)
        return b.raw[:n]

    def queue(s, b):
        s.L.dev_queue(s.d, bytes(b), len(b))

    def queued(s):
        return s.L.dev_queued(s.d)

    def set(s, i, v):
        s.L.dev_set(s.d, i, v)

    def stat(s, i):
        return s.L.dev_stat(s.d, i)

    def err(s):
        return s.L.dev_err(s.d).decode()

    def log(s, start=0):
        n = s.L.dev_logn(s.d)
        p = s.L.dev_log(s.d)
        return [(p[i].t, p[i].kind, p[i].a, p[i].v) for i in range(start, n)]

    def u8(s, a):
        return s.m[a]

    def u16(s, a):
        return s.m[a] | s.m[a + 1] << 8

    def screen(s):
        """Anzeigeinhalt als Text, 24 Zeilen; Spalten 4..131 sichtbar"""
        s.L.dev_gram(s.d)
        return [
            "".join("#" if s.gram[p * 132 + x] >> b & 1 else "." for x in range(4, 132))
            for p in range(3)
            for b in range(8)
        ]

    # -- Fernbedienung: 48 Bit im Kaseikyo-Format, T = 432 us; RF6 ruht auf high
    def ir(s, code6, at=None, repeat=1, period=0.13):
        t0 = s.t if at is None else int(at)
        T = 432e-6 * MHZ
        for k in range(repeat):
            t = t0 + k * period * MHZ
            lv = 0
            for d in [8, 4] + [x for by in code6 for b in range(8) for x in (1, 3 if by >> b & 1 else 1)] + [1]:
                s.L.dev_event(s.d, int(t), 5, 6 << 1 | lv)
                t += d * T
                lv ^= 1
            s.L.dev_event(s.d, int(t), 5, 6 << 1 | 1)


def ircode(code):
    v = code << 4 | 9
    b3, b4 = v & 255, v >> 8
    return [0x54, 0x32, 0x50, b3, b4, 0x50 ^ b3 ^ b4]


def stuff(b):
    return b"".join(b"\x27\x27" if x == 0x27 else b"\x27\x01" if x == 0xFF else bytes([x]) for x in b)


def unstuff(b):
    o = bytearray()
    i = 0
    while i < len(b):
        if b[i] == 0x27 and i + 1 < len(b):
            i += 1
            o.append(0xFF if b[i] == 1 else b[i])
        else:
            o.append(b[i])
        i += 1
    return bytes(o)
