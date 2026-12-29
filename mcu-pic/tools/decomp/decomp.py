#!/usr/bin/env python3
"""decomp.py -- unoptimierter C30-Code (PIC24) -> C.

Verfahren: Basisbloecke, Lebendigkeit je Registerhaelfte, symbolische Auswertung
im Block (Lesezugriffe werden vor jedem Seiteneffekt materialisiert), danach
Strukturierung nach Quelltextreihenfolge; nicht erkannte Spruenge bleiben goto.
Was nicht sicher uebersetzbar ist, loest Bail aus -- die Funktion bleibt Assembler.
Die Korrektheit prueft difftest.py, nicht dieses Programm.
"""
import re, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from stocklib import *
from emu import Prog, EmuError
from split import analyse

class Bail(Exception): pass
VARARG = {0x51a0}

SFRN = {0x32:'TBLPAG',0x34:'PSVPAG',0x80:'INTCON1',0x82:'INTCON2',0x84:'IFS0',0x86:'IFS1',0x88:'IFS2',0x8a:'IFS3',0x94:'IEC0',0x96:'IEC1',0x98:'IEC2',0x9a:'IEC3',
 0x60:'CNEN1',0x62:'CNEN2',0x64:'CNEN3',0x66:'CNEN4',0x68:'CNEN5',0x6a:'CNEN6',0x6c:'CNPU1',0x6e:'CNPU2',0x70:'CNPU3',0x72:'CNPU4',0x74:'CNPU5',0x76:'CNPU6',
 0x100:'TMR1',0x102:'PR1',0x104:'T1CON',0x106:'TMR2',0x10a:'TMR3',0x10c:'PR2',0x10e:'PR3',0x110:'T2CON',0x112:'T3CON',0x114:'TMR4',0x118:'TMR5',0x11a:'PR4',0x11c:'PR5',0x11e:'T4CON',0x120:'T5CON',
 0x200:'I2C1RCV',0x202:'I2C1TRN',0x204:'I2C1BRG',0x206:'I2C1CON',0x208:'I2C1STAT',0x210:'I2C2RCV',0x212:'I2C2TRN',0x214:'I2C2BRG',0x216:'I2C2CON',0x218:'I2C2STAT',
 0x220:'U1MODE',0x222:'U1STA',0x224:'U1TXREG',0x226:'U1RXREG',0x228:'U1BRG',0x230:'U2MODE',0x232:'U2STA',0x234:'U2TXREG',0x236:'U2RXREG',0x238:'U2BRG',
 0x240:'SPI1STAT',0x242:'SPI1CON1',0x244:'SPI1CON2',0x248:'SPI1BUF',
 0x2c8:'TRISB',0x2ca:'PORTB',0x2cc:'LATB',0x2d0:'TRISC',0x2d2:'PORTC',0x2d4:'LATC',0x2d8:'TRISD',0x2da:'PORTD',0x2dc:'LATD',0x2e0:'TRISE',0x2e2:'PORTE',0x2e4:'LATE',
 0x2e8:'TRISF',0x2ea:'PORTF',0x2ec:'LATF',0x2f0:'TRISG',0x2f2:'PORTG',0x2f4:'LATG',0x32c:'AD1PCFGL',0x740:'RCON',0x742:'OSCCON',0x744:'CLKDIV',0x748:'OSCTUN',0x760:'NVMCON',0x766:'NVMKEY'}
ALU = ('add','addc','sub','subb','subr','subbr','and','ior','xor')
NEG = {'z':'nz','nz':'z','c':'nc','nc':'c','geu':'ltu','ltu':'geu','gtu':'leu','leu':'gtu','gt':'le','le':'gt','ge':'lt','lt':'ge','n':'nn','nn':'n'}

class X:
    """Ausdruck: t Text, p atomar?, v Konstante, k Menge aus mem/vol, r benutzte w-Variablen."""
    __slots__ = ('t','p','v','k','r')
    def __init__(s, t, p=False, v=None, k=frozenset(), r=frozenset()): s.t, s.p, s.v, s.k, s.r = t, p, v, frozenset(k), frozenset(r)
    def a(s): return s.t if s.p else f'({s.t})'
def con(v, b=False):
    v &= 0xff if b else 0xffff
    return X(str(v) + 'u' if v < 10 else f'0x{v:x}u', True, v)
def mix(t, *xs, p=False): return X(t, p, None, frozenset().union(*(x.k for x in xs)), frozenset().union(*(x.r for x in xs)))

class Env:
    """Gemeinsames Wissen ueber alle Funktionen (Signaturen)."""
    def __init__(self, image, dis, syms):
        self.W = load_words(image); D = load_dis(dis)
        for pa, w in self.W.items(): D.setdefault(pa, (w, 'nop' if w == 0 else None))
        self.D, self.S = D, syms; self.code, self.funcs = analyse(self.W, D, syms); self.P = Prog(D)
        self.F = sorted(f for f in self.funcs if f in self.code); self.sig = {}; self.fn = {}
        self.strings = {}
    def name(self, a): return self.S[a]['name'] if a in self.S else f'fn_{a:06x}'
    def cstr(self, ea):
        r = ''
        for i in range(60):
            w = self.W.get(ea + i & ~1, 0); c = w >> 8 * (ea + i & 1) & 0xff
            if c == 0: return r if i > 1 else None
            if not (32 <= c < 127 or c in (10, 13, 9)): return None
            r += chr(c)
        return r + '...'

class Fn:
    def __init__(self, env, a):
        self.e, self.a = env, a
        self.build()
    def ins(self, pa):
        try: return self.e.P.ins(pa)
        except EmuError as x: raise Bail(str(x))
    def build(self):
        """Instruktionen und Basisbloecke der Funktion (nur zusammenhaengender Rumpf)."""
        e = self.e; seen = {}; st = [self.a]; lead = {self.a}; self.sw = {}
        i = e.F.index(self.a); self.end = e.F[i + 1] if i + 1 < len(e.F) else CONFIG
        while st:
            pa = st.pop()
            while pa not in seen:
                if not self.a <= pa < self.end: raise Bail(f'verlaesst Funktion bei {pa:#x}')
                op, sf, o, n, t = self.ins(pa)
                if op == 'goto' and o[0][0] == 'f': op = 'bra' if self.a <= o[0][1] < self.end else 'jump'
                seen[pa] = (op, sf, o, n, t)
                if op == 'bra':
                    if o[0][0] == 'cc': st.append(o[1][1]); lead |= {o[1][1], pa + n}
                    elif o[0][0] == 'w':
                        q = pa + 2; tb = []
                        while (e.D[q][1] or '').startswith('bra') and target(e.D[q][1]): tb.append(target(e.D[q][1])); q += 2
                        self.sw[pa] = tb; lead |= set(tb); st += tb; break
                    else: lead.add(o[0][1]); st.append(o[0][1]); break
                elif op == 'jump': break
                elif op in ('return','retfie','retlw','reset'): break
                elif op in ('btss','btsc','cpseq','cpsne','cpsgt','cpslt'): raise Bail('Skip-Befehl')
                pa += n
        self.I = seen; pcs = sorted(seen); self.B = []; cur = None
        for pa in pcs:
            if pa in lead or cur is None or cur[-1] + seen[cur[-1]][3] != pa or (seen[cur[-1]][0] == 'bra'): cur = [pa]; self.B.append(cur)
            else: cur.append(pa)
        self.bi = {b[0]: i for i, b in enumerate(self.B)}; self.succ = []
        for i, b in enumerate(self.B):
            pa = b[-1]; op, sf, o, n, t = seen[pa]; s = []
            if op == 'bra':
                if o[0][0] == 'cc': s = [self.bi[pa + n], self.bi[o[1][1]]]
                elif o[0][0] == 'w': s = [self.bi[x] for x in self.sw[pa]]
                else: s = [self.bi[o[0][1]]]
            elif op in ('return','retfie','retlw','reset','jump'): s = []
            else:
                if pa + n not in self.bi: raise Bail('Fall-through fehlt')
                s = [self.bi[pa + n]]
            self.succ.append(s)
        prv = None                                   # [w14++] / [w14--]-Paare -> feste Offsets
        for pa in pcs:
            op, sf, o, n, t = seen[pa]; o2 = list(o); hit = None
            for k, x in enumerate(o):
                if x[0] == 'i' and x[1] == 14 and (x[2] or x[3]):
                    sz = 4 if sf == 'd' else 2
                    if prv is None and hit and x[3] == '--': o2[k] = ('o', 14, hit); hit = None; continue
                    if prv is None and x[3] == '++': o2[k] = ('i', 14, '', ''); hit = sz
                    elif prv is None and x[2] == '++': o2[k] = ('o', 14, sz); hit = sz
                    elif prv and x[3] == '--': o2[k] = ('o', 14, prv)
                    else: raise Bail('W14 autoinc ' + t)
            if prv and list(o2) == list(o): raise Bail('W14 autoinc offen ' + t)
            seen[pa] = (op, sf, o2, n, t); prv = hit
        self.isr = any(v[0] == 'retfie' for v in seen.values())
        self.frame = 0; self.saves = set()
        self.skip = set(); ent = self.a
        if self.isr:
            while seen[ent][0] == 'push' or seen[ent][0] == 'mov' and seen[ent][2][-1] == ('i', 15, '', '++'): self.skip.add(ent); ent += 2
            for pa, v in seen.items():
                if v[0] == 'pop' or v[0] == 'mov' and v[2][0] == ('i', 15, '--', ''): self.skip.add(pa)
        first = seen[ent]
        self.haslnk = first[0] == 'lnk'
        if not self.haslnk:
            if any(v[0] == 'lnk' for v in seen.values()): raise Bail('lnk nicht am Anfang')
        else: self.frame = first[2][0][1]
        # Prolog-Sicherungen w8..w13 (direkt nach lnk) und Epilog erkennen
        pa = ent + (2 if self.haslnk else 0)
        while pa in seen:
            op, sf, o, n, t = seen[pa]
            if op == 'mov' and len(o) == 2 and o[1] == ('i', 15, '', '++') and o[0][0] == 'w' and o[0][1] >= 8: self.skip.add(pa); self.saves |= {o[0][1]} | ({o[0][1] + 1} if sf == 'd' else set()); pa += n
            else: break
        if self.haslnk: self.skip.add(ent)
        for pa, (op, sf, o, n, t) in seen.items():
            if op == 'mov' and len(o) == 2 and o[0] == ('i', 15, '--', '') and o[1][0] == 'w' and o[1][1] >= 8: self.skip.add(pa)
            if op == 'ulnk': self.skip.add(pa)
        # Frame-Zugriffe klassifizieren
        self.acc = {}; taken = []; self.sp = 0
        for pa, (op, sf, o, n, t) in seen.items():
            if pa in self.skip: continue
            for x in o:
                off = x[2] if x[0] == 'o' and x[1] == 14 else 0 if x[0] == 'i' and x[1] == 14 else None
                if x[0] == 'i' and x[1] == 14 and (x[2] or x[3]): raise Bail('W14 autoinc')
                if x[0] == 'x' and 14 in x[1:]: raise Bail('W14 indiziert')
                if off is not None:
                    if off < 0:
                        if off > -8 or off & 1 or sf == 'd': raise Bail(f'Stack-Parameter {off} {t}')
                        self.sp = max(self.sp, (-8 - off) // 2 + 1); continue
                    if op in ('ze', 'se') and x is o[0]: self.acc.setdefault(off, set()).add('b')
                    elif sf == 'd': self.acc.setdefault(off, set()).add('w'); self.acc.setdefault(off + 2, set()).add('w')
                    else: self.acc.setdefault(off, set()).add('b' if sf == 'b' else 'w')
            for k, x in enumerate(o):
                if x == ('w', 14):
                    if op == 'add' and k == 0 and o[1][0] == '#': taken.append(o[1][1])
                    elif op == 'inc2' and k == 0: taken.append(2)
                    elif op == 'inc' and k == 0: taken.append(1)
                    elif op == 'mov' and k == 0: taken.append(0)
                    elif op == 'add' and k == 1:
                        q = seen.get(pa - 2)
                        taken.append(q[2][0][1] if q and q[0] == 'mov' and q[2][0][0] == '#' and q[2][1] == o[0] else 0)
                    else: raise Bail('W14 ' + t)
        self.lo = min(taken) if taken else 1 << 16
        self.scal = {}
        for off, s in self.acc.items():
            if off < self.lo and len(s) == 1:
                w = 'b' in s
                if (off & 1 == 0 and 'w' in s and self.acc.get(off + 1)) : continue
                if off & 1 and 'w' in self.acc.get(off - 1, ()): continue
                self.scal[off] = 'b' if w else 'w'
        if taken:
            par = []
            for pa in self.B[0]:
                op, sf, o, n, t = seen[pa]
                if pa in self.skip: continue
                if op == 'mov' and o[0][0] == 'w' and o[0][1] < 8 and len(o) == 2 and (o[1][0] == 'o' and o[1][1] == 14 or o[1] == ('i', 14, '', '')): par.append(o[1][2] if o[1][0] == 'o' else 0)
                else: break
            lim = min(par) if par else None
            for off, z in self.acc.items():
                if off in self.scal or len(z) != 1 or off < self.lo: continue
                if off & 1 == 0 and 'w' in z and self.acc.get(off + 1) or off & 1 and 'w' in self.acc.get(off - 1, ()): continue
                if lim is not None and off >= lim and lim > max(taken): self.scal[off] = 'b' if 'b' in z else 'w'
        self.frused = bool(taken) or any(off not in self.scal for off in self.acc)
    # -- Registerbenutzung --------------------------------------------------
    def usedef(self, pa):
        """(gelesene Haelften, geschriebene Haelften) als Mengen (reg,'L'/'H')."""
        op, sf, o, n, t = self.I[pa]; U, D = set(), set(); b = sf == 'b'
        if pa in self.skip: return U, D
        def rd(r, by):
            U.add((r, 'L'))
            if not by: U.add((r, 'H'))
        def wr(r, by):
            D.add((r, 'L'))
            if not by: D.add((r, 'H'))
        def addr(x):
            if x[0] in ('i', 'o'): rd(x[1], 0)
            if x[0] == 'x': rd(x[1], 0); rd(x[2], 0)
            if x[0] == 'i' and (x[2] or x[3]): wr(x[1], 0)
        if op in ('call', 'rcall'):
            if o[0][0] == 'w': rd(o[0][1], 0); s = 'w:w'
            else: s = self.e.sig.get(o[0][1], 'w:')
            for r, c in enumerate(s.split(':')[1]):
                if c not in '-VS': rd(r, c == 'b')
            for r in range(8): wr(r, 0)
            return U, D
        if op == 'return':
            s = self.e.sig.get(self.a, 'w:')[0]
            if s != 'v': rd(0, s == 'b')
            if s == 'l': rd(1, 0)
            return U, D
        if op == 'bra':
            if o[0][0] == 'w': rd(o[0][1], 0)
            return U, D
        if op == 'mul':
            if o[0][0] == 'f': rd(0, b); wr(2, 0); wr(3, 0)
            elif o[1] == ('#', 0): wr(o[2][1], 0); wr(o[2][1] + 1, 0)
            else:
                rd(o[0][1], 0); (rd(o[1][1], 0) if o[1][0] == 'w' else addr(o[1])); wr(o[2][1], 0); wr(o[2][1] + 1, 0)
            return U, D
        if op == 'div':
            rd(o[0][1], 0); rd(o[1][1], 0); wr(0, 0); wr(1, 0)
            if sf[1:] == 'd': rd(o[0][1] + 1, 0)
            return U, D
        if op == 'exch':
            for x in o: rd(x[1], 0); wr(x[1], 0)
            return U, D
        if op == 'swap': rd(o[0][1], b); wr(o[0][1], b); return U, D
        if op == 'mov':
            for k, x in enumerate(o):
                if x[0] in ('w', 'wreg'):
                    r = x[1] if x[0] == 'w' else 0
                    if k == 0: rd(r, b); (rd(r + 1, 0) if sf == 'd' else None)
                    else: wr(r, b); (wr(r + 1, 0) if sf == 'd' else None)
                else: addr(x)
            return U, D
        if op in ALU:
            if o[0][0] == 'f': rd(0, b); (wr(0, b) if len(o) > 1 else None); return U, D
            src = o[:2]; d = o[2] if len(o) == 3 else o[1]
            for x in src: (rd(x[1], b) if x[0] == 'w' else addr(x))
            if d[0] == 'w': wr(d[1], b)
            elif d != ('i', 15, '', ''): addr(d)
            return U, D
        if op == 'btst' and o[1][0] == '#' and o[0][0] == 'w':
            U.add((o[0][1], 'H' if o[1][1] > 7 and not b else 'L')); return U, D
        if op in ('cp', 'cpb', 'cp0', 'btst'):
            for x in o: (rd(x[1], b) if x[0] == 'w' else rd(0, b) if x[0] == 'wreg' else addr(x))
            return U, D
        if op in ('ze', 'se'):
            x = o[0]; (rd(x[1], 1) if x[0] == 'w' else addr(x)); wr(o[1][1], 0) if o[1][0] == 'w' else addr(o[1]); return U, D
        if op in ('bset', 'bclr', 'btg'):
            x = o[0]; (rd(x[1], b), wr(x[1], b)) if x[0] == 'w' else addr(x); return U, D
        if op in ('clr', 'setm'): x = o[0]; wr(x[1], b) if x[0] == 'w' else wr(0, b) if x[0] == 'wreg' else addr(x); return U, D
        if op in ('inc','inc2','dec','dec2','com','neg','sl','lsr','asr','rrc','rlc'):
            if len(o) == 1: 
                x = o[0]; (rd(x[1], b), wr(x[1], b)) if x[0] == 'w' else addr(x); return U, D
            for x in o[:-1]: (rd(x[1], b if len(o) == 2 else 0) if x[0] == 'w' else rd(0, b) if x[0] == 'wreg' else addr(x))
            x = o[-1]; wr(x[1], b) if x[0] == 'w' else wr(0, b) if x[0] == 'wreg' else addr(x) ; return U, D
        if op in ('push',): x = o[0]; rd(x[1], 0) if x[0] == 'w' else None; return U, D
        if op == 'pop': x = o[0]; wr(x[1], 0) if x[0] == 'w' else None; return U, D
        if op in ('jump','nop','nopr','repeat','disi','reset','lnk','ulnk','retfie','clrwdt'):
            if op == 'repeat' and o[0][0] == 'w': rd(o[0][1], 0)
            return U, D
        raise Bail('usedef ' + t)
    def liveness(self):
        n = len(self.B); ue, de = [], []
        for b in self.B:
            u, d = set(), set()
            for pa in b:
                U, D = self.usedef(pa); u |= U - d; d |= D
            ue.append(u); de.append(d)
        self.lin = [set() for _ in range(n)]; self.lout = [set() for _ in range(n)]; ch = True
        while ch:
            ch = False
            for i in range(n - 1, -1, -1):
                o = set().union(*(self.lin[s] for s in self.succ[i])) if self.succ[i] else set(); x = ue[i] | (o - de[i])
                if o != self.lout[i] or x != self.lin[i]: self.lout[i], self.lin[i] = o, x; ch = True
    def maybe_uninit(self):
        """Lokale, die auf einem Pfad vor der ersten Zuweisung gelesen werden (im Original Stackreste)."""
        n = len(self.B); IN = [None] * n; IN[0] = frozenset(); bad = set(); work = [0]
        while work:
            i = work.pop(); have = set(IN[i])
            for pa in self.B[i]:
                op, sf, o, _, t = self.I[pa]
                if pa in self.skip: continue
                wr = None if op in ('cp', 'cp0', 'cpb', 'btst', 'mul', 'div', 'call', 'rcall', 'push') else len(o) - 1
                for k, x in enumerate(o):
                    off = x[2] if x[0] == 'o' and x[1] == 14 else 0 if x[0] == 'i' and x[1] == 14 else None
                    if off is None: continue
                    rmw = len(o) == 1 and op not in ('clr', 'setm') or op in ('bset', 'bclr', 'btg')
                    offs = (off, off + 2) if sf == 'd' else (off,)
                    if k != wr or rmw: bad |= {q for q in offs if q not in have}
                for k, x in enumerate(o):
                    off = x[2] if x[0] == 'o' and x[1] == 14 else 0 if x[0] == 'i' and x[1] == 14 else None
                    if off is not None and (k == wr or op in ('bset', 'bclr', 'btg')): have |= {off, off + 2} if sf == 'd' else {off}
            for s in self.succ[i]:
                new = frozenset(have) if IN[s] is None else IN[s] & have
                if new != IN[s]: IN[s] = new; work.append(s)
        return bad & set(self.scal)
    def infer_args(self):
        self.liveness(); L = {x for x in self.lin[0] if x[0] < 14}; r = ''
        mx = max([x[0] for x in L if x[0] < 8 and x[1] == 'L'], default=-1)   # nur obere Haelfte lebendig = Registermuell
        bad = [x for x in L if x[0] >= 8 and x[0] not in self.saves]
        if bad and self.haslnk: raise Bail(f'liest W{bad[0][0]} uninitialisiert')
        if self.sp: mx = max(mx, 7)
        for k in range(mx + 1): r += '-' if (k, 'L') not in L else 'w' if (k, 'H') in L else 'b'
        return r + 'S' * self.sp
    def ret_kind(self):
        """Wurde W0 vor return zuletzt byteweise geschrieben?"""
        kinds = set()
        for i, b in enumerate(self.B):
            if self.I[b[-1]][0] != 'return': continue
            st = [(i, len(b) - 1)]; seen = set()
            while st:
                j, k = st.pop(); hit = False
                while k >= 0:
                    pa = self.B[j][k]; U, D = self.usedef(pa)
                    if (0, 'L') in D: kinds.add('w' if (0, 'H') in D else 'b'); hit = True; break
                    k -= 1
                if not hit:
                    if j == 0: kinds.add('w')
                    for q in range(len(self.B)):
                        if j in self.succ[q] and q not in seen: seen.add(q); st.append((q, len(self.B[q]) - 1))
        return 'b' if kinds == {'b'} else 'w'

class Gen:
    """C-Erzeugung fuer eine Funktion."""
    def __init__(self, f):
        self.f, self.e = f, f.e; self.nt = 0; self.temps = []; self.wv = set(); self.usesw = set()
    def tmp(self, ty):
        n = f't{self.nt}'; self.nt += 1; self.temps.append((n, ty)); return n
    def out(self, s): self.st.append(s)
    # Pending-Verwaltung: R[r] = [lo-Ausdruck(8/16), ist Byte?, alter Wert]
    def flush(self, kinds, keep=()):
        for r, c in list(self.R.items()):
            if r in keep: continue
            self.flushcell(c, kinds)
        for i, x in enumerate(self.stk):
            if x.k & kinds: self.stk[i] = self.mat(x)
        if self.fl and any(isinstance(q, X) and q.k & kinds for q in self.fl): self.fl = tuple(self.mat(q, self.fl[1] if q is not None else 0) if isinstance(q, X) and q.k & kinds else q for q in self.fl)
    def flushcell(self, c, kinds):
        while c is not None:
            if c[0] is not None and c[0].k & kinds:
                
                if c[3] > 0: c[0] = self.mat(c[0], c[1])
                elif 'vol' in c[0].k and not c[4]: c[0] = self.drop(c[0])
            c = c[2] if c[1] else None
    def drop(self, x):
        if 'vol' in x.k: self.out(f'(void){x.a()};')
        return X('0u', True, 0)
    def mat(self, x, b=False, ty=None):
        n = self.tmp(ty or ('uint8_t' if b else 'uint16_t')); self.out(f'{n} = {x.t};'); return X(n, True)
    def effect(self): self.flush({'mem', 'vol'})
    # -- Register -----------------------------------------------------------
    def uses(self, r, idx, b):
        """Anzahl Lesezugriffe auf r nach Instruktion idx bis zur Neudefinition."""
        n = 0; Lh = {(r, 'L')} | (set() if b else {(r, 'H')}); alive = set(Lh)
        blk = self.blk
        for pa in blk[idx + 1:]:
            U, D = self.f.usedef(pa); op, sf, o, nn, t = self.f.I[pa]
            if alive & U:
                k = sum(1 for x in o for q in x[1:] if x[0] in ('w', 'i', 'o', 'x') and q == r and not isinstance(q, str) and not (x[0] == 'o' and x[1] != r)) or 1
                n += max(1, k - (1 if (r, 'L') in D and o and o[-1] == ('w', r) and len(o) > 1 else 0))
            alive -= D
            if not alive: return n
        return n + (1 if alive & self.f.lout[self.bi] else 0)
    def setr(self, r, x, b=False):
        old = self.R.get(r); n = self.uses(r, self.idx, b)
        if old is not None and not b:
            c = old
            while c is not None:
                if c[0] is not None and 'vol' in c[0].k and not c[4]: self.pend.append(c[0])
                c = c[2] if c[1] else None
        elif old is not None and b and old[1] and old[0] is not None and 'vol' in old[0].k and not old[4]: self.pend.append(old[0])
        if b and old is not None and old[1]: old = old[2]
        if n == 0 and 'vol' in x.k: self.pend.append(x); x = X('0u', True, 0)
        elif n > 1 and x.v is None and not re.match(r'^[tw]\d+$', x.t): x = self.mat(x, b)
        elif 'vol' in x.k:
            pass
        self.R[r] = [x, b, old, n, False]
    def reg(self, r, b=False, peek=False):
        if r == 14: return X('FRP(0)', True)
        if r == 15: raise Bail('W15 als Wert ' + self.f.I[self.blk[self.idx]][4])
        c = self.R.get(r)
        if c is not None: c[3] -= 1
        if c is None: self.usesw.add(r); return mix(f'(uint8_t)w{r}', X('', r={r})) if b else X(f'w{r}', True, None, (), {r})
        if b:
            if c[1]: c[4] = True; return c[0]
            x = c[0]; c[4] = True
            return con(x.v, True) if x.v is not None else mix(f'(uint8_t){x.a()}', x)
        if not c[1]: c[4] = True; return c[0]
        c[4] = True
        if c[2] is None: self.usesw.add(r); hi = X(f'w{r}', True, None, (), {r})
        else:
            o = c[2]
            while o is not None and o[1]: o = o[2]
            hi = o[0] if o else X(f'w{r}', True, None, (), {r})
            if o is None: self.usesw.add(r)
        return mix(f'JOIN8({hi.t}, {c[0].t})', hi, c[0], p=True)
    # -- Speicher -----------------------------------------------------------
    def mem(self, a, b):
        """Lvalue-Text und Art fuer Adresse a (X)."""
        ty = 8 if b else 16
        m = re.match(r'^FRP\((\d+)\)(?: \+ (0x[0-9a-f]+|\d+)u)?$', a.t)
        if m: return X(f'LOC{ty}({int(m[1]) + int(m[2] or "0", 0)})', True, None, {'mem'})
        if a.v is not None:
            v = a.v
            if v < 0x20: raise Bail('W im Speicher')
            if v < 0x800:
                if not b and v in SFRN: return X(SFRN[v], True, None, {'vol'})
                if b and not v & 1 and v in SFRN: return X(f'(uint8_t){SFRN[v]}', False, None, {'vol'})
                if b and v & 1 and v - 1 in SFRN: return X(f'(uint8_t)({SFRN[v-1]} >> 8)', False, None, {'vol'})
                return X(f'SFR{ty}(0x{v:x})', True, None, {'vol'})
            if v < 0x8000: self.gl.add((v, ty)); return X(f'g{ty}_{v:04x}', True, None, {'mem'})
            return X(f'ROM{ty}(0x{v:04x})', True, None)
        return X(f'MEM{ty}({a.t})', True, None, a.k | {'mem'}, a.r)
    def local(self, off, b):
        if off < 0: return X(f's{(-8 - off) // 2}', True, None, {'mem'})
        s = self.f.scal.get(off)
        if s: 
            if (s == 'b') != b: raise Bail('Lokalgroesse')
            return X(f'v{off}', True, None, {'mem'})
        return X(f'LOC{8 if b else 16}({off})', True, None, {'mem'})
    def ea(self, x, b, sz=None):
        k = x[0]; s = sz or (1 if b else 2)
        if k == 'f': return con(x[1])
        if k == 'x': return self.plus(self.reg(x[1]), self.reg(x[2]))
        if k == 'o': return self.plus(self.reg(x[1]), con(x[2]))
        r, pre, post = x[1:]
        if r == 15: raise Bail('W15-Adressierung')
        a = self.reg(r)
        if pre or post:
            if a.v is None and not re.match(r'^[tw]\d+$', a.t): a = self.mat(a)
            nxt = self.plus(a, con(s if '+' in (pre or post) else -s))
            self.post.append((r, nxt)); a = nxt if pre else a
        return a
    def rd(self, x, b):
        k = x[0]
        if k == 'w': return self.reg(x[1], b)
        if k == 'wreg': return self.reg(0, b)
        if k == '#': return con(x[1], b)
        if k in ('o', 'i') and x[1] == 14: return self.local(x[2] if k == 'o' else 0, b)
        m = self.mem(self.ea(x, b), b)
        if 'vol' in m.k: self.flush({'vol'})
        return m
    def wr(self, x, v, b):
        k = x[0]
        if k == 'w': 
            if x[1] >= 14: raise Bail('schreibt W14/15')
            return self.setr(x[1], v, b)
        if k == 'wreg': return self.setr(0, v, b)
        if k in ('o', 'i') and x[1] == 14: lv = self.local(x[2] if k == 'o' else 0, b)
        else:
            a = self.ea(x, b)
            if b and a.v is not None and a.v < 0x800: lv = X(f'SFR8(0x{a.v:x})', True)
            else: lv = self.mem(a, b)
            if lv.t.startswith('ROM'): raise Bail('Schreiben ins ROM')
        self.stores.append((lv.t, v.t, v))
    def plus(self, a, b):
        if a.v is not None and b.v is not None: return con(a.v + b.v)
        if a.v is not None: a, b = b, a
        if b.v is not None:
            if b.v == 0: return a
            if b.v >= 0xff00 and True: return mix(f'{a.a()} - {con(-b.v).t}', a)
        return mix(f'{a.a()} + {b.a()}', a, b)
    def bin(self, op, x, y, b):
        if x.v is not None and y.v is not None: return con({'add': x.v + y.v, 'sub': x.v - y.v, 'and': x.v & y.v, 'ior': x.v | y.v, 'xor': x.v ^ y.v}[op], b)
        if op == 'and' and 0 in (x.v, y.v) and not (x.k | y.k): return con(0)
        s = {'add': '+', 'sub': '-', 'and': '&', 'ior': '|', 'xor': '^'}[op]
        r = mix(f'{x.a()} {s} {y.a()}', x, y)
        return mix(f'(uint8_t)({r.t})', r) if b else r
    def cond(self, cc):
        fl = self.fl
        if fl is None: raise Bail('Flags blockuebergreifend')
        k, b, x, y = fl
        if k == 'cmp':
            ty = '(int8_t)' if b == 1 else '(int32_t)' if b == 2 else '(int16_t)'
            sy = {'z': '==', 'nz': '!=', 'geu': '>=', 'c': '>=', 'ltu': '<', 'nc': '<', 'gtu': '>', 'leu': '<='}
            sg = {'gt': '>', 'ge': '>=', 'lt': '<', 'le': '<='}
            if cc in sy:
                if y.v == 0 and cc == 'geu': return X('1', True)
                if y.v == 0 and cc == 'c': return X('1', True)
                return mix(f'{x.a()} {sy[cc]} {y.a()}', x, y)
            if cc in sg:
                yy = '0' if y.v == 0 else f'{ty}{y.a()}'
                return mix(f'{ty}{x.a()} {sg[cc]} {yy}', x, y)
            if cc in ('n', 'nn') and y.v == 0: return mix(f'{ty}{x.a()} {"<" if cc == "n" else ">="} 0', x)
            raise Bail('Bedingung ' + cc)
        if k == 'val':
            ty = '(int8_t)' if b else '(int16_t)'
            if cc in ('z', 'nz'): return mix(f'{x.a()} {"==" if cc == "z" else "!="} 0', x)
            if cc in ('n', 'nn'): return mix(f'{ty}{x.a()} {"<" if cc == "n" else ">="} 0', x)
        raise Bail(f'Flags {k} {cc}')
    # -- Block --------------------------------------------------------------
    def block(self, i):
        f = self.f; self.bi = i; self.blk = blk = f.B[i]; self.R = {}; self.stk = []; self.fl = None; self.st = []; self.res = None
        k = 0
        while k < len(blk):
            pa = blk[k]; self.idx = k; self.post = []; self.stores = []; self.pend = []
            if pa in f.skip: k += 1; continue
            k += self.one(pa, k)
            self.commit()
        # Blockende: lebende Register sichern
        last = f.I[blk[-1]]; term = last[0]
        if self.stk and term not in ('return',): raise Bail('Stack am Blockende')
        self.flush({'vol'})
        lo = f.lout[i]; asg = []
        for r, c in sorted(self.R.items()):
            if (r, 'L') in lo or (r, 'H') in lo:
                x = self.reg(r) if (r, 'H') in lo else self.reg(r, True); 
                if x.t != f'w{r}': asg.append((r, x))
                self.wv.add(r)
        if self.res is not None and asg and isinstance(self.res[1], X) and (self.res[1].k or self.res[1].r):
            self.res = (self.res[0], self.mat(self.res[1], ty='uint16_t')) + self.res[2:]
        clash = {r for r, _ in asg}
        for j, (r, x) in enumerate(asg):
            if x.r & (clash - {r}) or (x.k and len(asg) > 1): asg[j] = (r, self.mat(x))
        for r, x in asg: self.out(f'w{r} = {x.t};')
        return self.st, self.res
    def commit(self):
        for r, x in self.post: self.setr(r, x)
        for x in self.pend: self.out(f'(void){x.a()};')
        if self.stores:
            keepk = {'mem', 'vol'}; vs = self.stores
            if len(vs) > 1: vs = [(l, (self.mat(v).t if v.k else t), v) for l, t, v in vs]
            self.stores = []; self.fluid(vs)
    def fluid(self, vs):
        self.effect()
        for l, t, v in vs: self.out(f'{l} = {t};')
    def pair(self, lo, hi):
        if lo.v is not None and hi.v is not None: return X(f'0x{hi.v << 16 | lo.v:x}ul', True)
        if hi.v == 0: return mix(f'(uint32_t){lo.a()}', lo)
        m = re.match(r'^\(uint16_t\)(t\d+)$', lo.t)
        if m and hi.t == f'(uint16_t)({m[1]} >> 16)': return X(m[1], True)
        return mix(f'U32({lo.t}, {hi.t})', lo, hi, p=True)
    def set32(self, r, x):
        n = self.mat(x, ty='uint32_t'); self.setr(r, mix(f'(uint16_t){n.t}', n)); self.setr(r + 1, mix(f'(uint16_t)({n.t} >> 16)', n))
    def one(self, pa, k):
        f = self.f; op, sf, o, n, t = f.I[pa]; b = sf == 'b'; blk = self.blk
        nxt = f.I[blk[k + 1]] if k + 1 < len(blk) else None
        if op in ('nop', 'clrwdt'):
            self.out('Nop();' if op == 'nop' else 'ClrWdt();'); return 1
        if op == 'mov':
            if o[-1] == ('i', 15, '', '++'):
                if sf == 'd': self.stk += [self.reg(o[0][1]), self.reg(o[0][1] + 1)]
                else: self.stk.append(self.rd(o[0], b))
                return 1
            if o[0] == ('i', 15, '--', ''): 
                if not self.stk or sf == 'd': raise Bail('pop')
                self.setr(o[1][1], self.stk.pop()); return 1
            if sf == 'd':
                def two(x, wr=None):
                    if x[0] == 'w': return ('w', x[1]), ('w', x[1] + 1)
                    if x[0] == 'i' and not x[2] and not x[3]: return x, ('o', x[1], 2)
                    if x[0] == 'o': return x, ('o', x[1], x[2] + 2)
                    raise Bail('mov.d ' + t)
                a, c = two(o[0]); d, e2 = two(o[1]); x, y = self.rd(a, 0), None
                if a[0] != 'w' and x.k: x = self.mat(x)
                y = self.rd(c, 0)
                if a[0] != 'w' and y.k: y = self.mat(y)
                if d[0] == 'w' and a[0] == 'w' and (x.k or y.k): x, y = self.mat(x), self.mat(y)
                self.wr(d, x, 0); self.wr(e2, y, 0); return 1
            v = self.rd(o[0], b)
            if len(o) == 1: self.fl = ('val', b, v, None); return 1
            if o[0][0] == 'f' and o[1][0] == 'wreg': self.fl = None
            self.wr(o[1], v, b); return 1
        if op in ('sub', 'dec2', 'dec') and o[-1] == ('w', 15) and o[0] == ('w', 15):
            c = 1 if op == 'dec2' else o[1][1] // 2
            if c > len(self.stk): raise Bail('Stackabbau')
            self.stk = self.stk[:len(self.stk) - c]; return 1
        if op in ALU:
            if o[0][0] == 'f': x, y = self.rd(o[0], b), self.reg(0, b); d = ('wreg',) if len(o) > 1 else o[0]
            elif o[0][0] == '#': x, y, d = self.rd(o[1], b), self.rd(o[0], b), o[1]
            elif len(o) == 2: x, y, d = self.rd(o[1], b), self.rd(o[0], b), o[1]
            else:
                d = o[2]
                if ('w', 14) not in o[:2]: x, y = self.rd(o[0], b), self.rd(o[1], b)
                else: x, y = None, self.rd(o[1], b) if o[1] != ('w', 14) else None
            if op == 'add' and len(o) == 3 and o[1] == ('w', 14):
                x0 = self.reg(o[0][1]); self.wr(d, mix(f'FRP({x0.v})', X(''), p=True) if x0.v is not None else mix(f'FRP(0) + {x0.a()}', x0), 0); self.fl = None; return 1
            if o[0] == ('w', 14) and op == 'add': 
                self.wr(d, mix(f'FRP({y.v})', X(''), p=True), 0); self.fl = None; return 1
            if op in ('subr', 'subbr'): x, y, op = y, x, op[:-1]
            null = d == ('i', 15, '', '')
            if op in ('add', 'sub') and not b and nxt and nxt[0] in ('addc', 'subb', 'subbr') and nxt[1] == 'w' and len(nxt[2]) == 3:
                p = nxt[2]; x2, y2 = self.rd(p[0], 0), self.rd(p[1], 0)
                if nxt[0] == 'subbr': x2, y2 = y2, x2
                if (nxt[0] == 'addc') != (op == 'add'): raise Bail('32-Bit-Mischung')
                if d[0] == 'w' and any(q == ('w', d[1]) for q in p[:2]) and d[1] in (p[0][1], p[1][1]): raise Bail('32-Bit-Ueberlappung')
                A, Bb = self.pair(x, x2), self.pair(y, y2)
                if null: self.fl = ('cmp', 2, A, Bb); self.idx += 1; return 2
                if d[0] != 'w' or p[2] != ('w', d[1] + 1):
                    if d[0] not in ('i', 'o') or p[2][0] not in ('i', 'o') or (d[0] == 'i' and (d[2] or d[3])) or (p[2][0] == 'i' and (p[2][2] or p[2][3])): raise Bail('32-Bit-Ziel')
                    z = self.mat(mix(f'{A.a()} {"+" if op == "add" else "-"} {Bb.a()}', A, Bb), ty='uint32_t'); self.idx += 1
                    self.wr(d, mix(f'(uint16_t){z.t}', z), 0); self.wr(p[2], mix(f'(uint16_t)({z.t} >> 16)', z), 0); self.fl = None; return 2
                self.idx += 1; self.set32(d[1], mix(f'{A.a()} {"+" if op == "add" else "-"} {Bb.a()}', A, Bb)); self.fl = None; return 2
            if op in ('addc', 'subb'): raise Bail('Uebertrag ' + t)
            if null:
                if op == 'sub': self.fl = ('cmp', 1 if b else 0, x, y)
                elif op == 'add' and y.v is not None: self.fl = ('cmpz', b, x, con(-y.v, b)); self.fl = ('cmp', 1 if b else 0, x, con(-y.v, b)) if self.zonly(k, True) else None
                elif op in ('and', 'ior', 'xor'): self.fl = ('val', b, self.bin(op, x, y, b), None)
                else: raise Bail('Flags ' + t)
                return 1
            r = self.bin(op, x, y, b); fl = self.needfl(k)
            if fl and r.v is None: r = self.mat(r, b)
            if fl: self.fl = ('val', b, r, None) if op in ('and','ior','xor') or self.zonly(k) else None
            self.wr(d, r, b); return 1
        if op == 'cp0': self.fl = ('cmp', 1 if b else 0, self.rd(o[0], b), con(0)); return 1
        if op == 'cp': self.fl = ('cmp', 1 if b else 0, self.rd(o[0], b), self.rd(o[1], b)); return 1
        if op in ('inc','inc2','dec','dec2','com','neg'):
            x = self.rd(o[0], b); d = o[1] if len(o) > 1 else o[0]
            if o[0] == ('w', 14): self.wr(d, X(f'FRP({2 if op == "inc2" else 1})', True), 0); return 1
            if op in ('com', 'neg'): r = mix(f'({"uint8_t" if b else "uint16_t"}){"~" if op == "com" else "-"}{x.a()}', x)
            elif b: r = mix(f'(uint8_t)({x.a()} {"+" if op[0] == "i" else "-"} {2 if op[-1] == "2" else 1})', x) if x.v is None else con(x.v + {'inc':1,'inc2':2,'dec':-1,'dec2':-2}[op], b)
            else: r = self.plus(x, con({'inc':1,'inc2':2,'dec':-1,'dec2':-2}[op]))
            if self.needfl(k): r = self.mat(r, b); self.fl = ('val', b, r, None) if self.zonly(k) else None
            self.wr(d, r, b); return 1
        if op == 'clr': self.wr(o[0], con(0, b), b); return 1
        if op == 'setm': self.wr(o[0], con(0xffff, b), b); return 1
        if op in ('ze', 'se'):
            x = self.rd(o[0], True)
            r = con(x.v) if x.v is not None and op == 'ze' else mix(f'(uint16_t){x.a()}', x) if op == 'ze' else mix(f'(uint16_t)(int16_t)(int8_t){x.a()}', x)
            if self.needfl(k): r = self.mat(r); self.fl = ('val', 0, r, None)
            self.wr(o[1], r, 0); return 1
        if op in ('sl', 'lsr', 'asr'):
            if len(o) == 3: x, y = self.rd(o[0], 0), self.rd(o[1], 0); bb = False
            else: x, y, bb = self.rd(o[0], b), con(1), b
            d = o[-1]
            if y.v is None: y = mix(f'({y.a()} & 31u)', y, p=True)
            if y.v == 0 : r = x
            elif x.v is not None and y.v is not None and op != 'asr': r = con(x.v << y.v if op == 'sl' else x.v >> y.v, bb)
            else:
                c = '(int16_t)' if op == 'asr' else ''
                if op == 'asr' and bb: c = '(int8_t)'
                T = 'uint8_t' if bb else 'uint16_t'
                if y.v is None: r = mix(f'(uint16_t){"SHL" if op == "sl" else "SHR" if op == "lsr" else "SAR"}({x.t}, {y.t})', x, y)
                elif op == 'lsr': r = mix(f'{x.a()} >> {y.a()}', x, y)
                else: r = mix(f'({T})({c}{x.a()} {"<<" if op == "sl" else ">>"} {y.a()})', x, y)
            if self.needfl(k): r = self.mat(r, bb); self.fl = ('val', bb, r, None)
            self.wr(d, r, bb); return 1
        if op == 'mul':
            if o[0][0] == 'f': raise Bail('mul f')
            if o[1] == ('#', 0): self.setr(o[2][1], con(0)); self.setr(o[2][1] + 1, con(0)); return 1
            x, y = self.rd(o[0], 0), self.rd(o[1], 0); sx, sy = sf[0] == 's', sf[1] == 's' and o[1][0] != '#'
            d = o[2][1]
            if y.v == 0 or x.v == 0: 
                for q in (x, y):
                    if 'vol' in q.k: self.pend.append(q)
                self.setr(d, con(0)); self.setr(d + 1, con(0)); return 1
            if y.v == 1 and not sx: self.setr(d + 1, con(0)); self.setr(d, x); return 1
            hi_used = self.uses(d + 1, self.idx, False)
            if not hi_used:
                self.setr(d + 1, con(0)); self.setr(d, mix(f'(uint16_t)({x.a()} * {y.a()})', x, y)); return 1
            tx = f'(uint32_t)(int32_t)(int16_t){x.a()}' if sx else f'(uint32_t){x.a()}'; ty = f'(uint32_t)(int32_t)(int16_t){y.a()}' if sy else f'(uint32_t){y.a()}'
            self.set32(d, mix(f'{tx} * {ty}', x, y)); return 1
        if op == 'repeat':
            if nxt[0] == 'div':
                q = nxt[2]; sg = nxt[1][0] == 's'; dbl = nxt[1][1:] == 'd'; y = self.rd(q[1], 0); x = self.reg(q[0][1])
                if dbl: x = self.pair(x, self.reg(q[0][1] + 1))
                if x.k: x = self.mat(x, ty='uint32_t' if dbl else None)
                if y.k: y = self.mat(y)
                self.idx += 1
                if y.v is None: raise_ = None
                T = ('int32_t' if dbl else 'int16_t') if sg else ('uint32_t' if dbl else 'uint16_t'); c2 = '(int16_t)' if sg else ''
                qx = mix(f'(uint16_t)(({T}){x.a()} / {c2}{y.a()})', x, y); rx = mix(f'(uint16_t)(({T}){x.a()} % {c2}{y.a()})', x, y)
                if self.uses(0, self.idx, 0) and self.uses(1, self.idx, 0): qx = self.mat(qx)
                self.setr(0, qx); self.setr(1, rx); return 2
            if nxt[0] == 'mov' and o[0][0] == '#':
                q = nxt[2]; w = {'b': 1, 'w': 2}.get(nxt[1]); cnt = (o[0][1] + 1) * w
                if q[0][0] == 'i' and q[0][3] == '++' and q[1][0] == 'i' and q[1][3] == '++' and 15 not in (q[0][1], q[1][1]):
                    a, d = self.reg(q[0][1]), self.reg(q[1][1]); a = a if a.v is not None or re.match(r'^FRP\(\d+\)$', a.t) else self.mat(a); d = d if d.v is not None or re.match(r'^FRP\(\d+\)$', d.t) else self.mat(d)
                    self.effect(); self.out(f'copy_bytes({d.t}, {a.t}, {cnt}u);'); self.idx += 1
                    self.setr(q[0][1], self.plus(a, con(cnt))); self.setr(q[1][1], self.plus(d, con(cnt))); return 2
            if nxt[0] in ('clr', 'setm') and o[0][0] == '#' and nxt[2][0][0] == 'i' and nxt[2][0][3] == '++' and nxt[2][0][1] != 15:
                r = nxt[2][0][1]; w = 1 if nxt[1] == 'b' else 2; cnt = (o[0][1] + 1) * w; d = self.reg(r); d = d if d.v is not None or re.match(r'^FRP\(\d+\)$', d.t) else self.mat(d)
                self.effect(); self.out(f'fill_bytes({d.t}, {"0u" if nxt[0] == "clr" else "0xffu"}, {cnt}u);'); self.idx += 1; self.setr(r, self.plus(d, con(cnt))); return 2
            raise Bail('repeat ' + nxt[4])
        if op in ('bset', 'bclr', 'btg'):
            x = o[0]; bit = o[1][1]
            if x[0] == 'f' and x[1] < 0x800:
                a = x[1]
                if b and a & 1: a -= 1; bit += 8
                self.effect(); nm = SFRN.get(a)
                if nm is None: raise Bail(f'SFR {a:#x}')
                self.out({'bset': f'BIT_SET({nm}, {bit});', 'bclr': f'BIT_CLR({nm}, {bit});', 'btg': f'BIT_TGL({nm}, {bit});'}[op]); return 1
            v = self.rd(x, b); m = 1 << bit
            r = self.bin('ior', v, con(m, b), b) if op == 'bset' else self.bin('and', v, con(~m, b), b) if op == 'bclr' else self.bin('xor', v, con(m, b), b)
            if x[0] == 'i' and (x[2] or x[3]): raise Bail('Bit autoinc')
            self.wr(x, r, b); return 1
        if op == 'btst':
            if o[1][0] != '#' or sf == 'c': raise Bail('btst')
            v = self.rd(o[0], b if o[0][0] == 'f' else o[1][1] < 8 if o[0][0] == 'w' else 0); self.fl = ('val', 0, self.bin('and', v, con(1 << o[1][1]), False), None); return 1
        if op == 'swap' and not b: x = self.reg(o[0][1]); self.setr(o[0][1], mix(f'SWAP16({x.t})', x, p=True)); return 1
        if op == 'exch':
            r, q = o[0][1], o[1][1]; x, y = self.reg(r), self.reg(q); x = self.mat(x) if x.k else x; y = self.mat(y) if y.k else y; self.setr(r, y); self.setr(q, x); return 1
        if op in ('call', 'rcall'): self.call(o); return 1
        if op == 'push': self.stk.append(self.rd(o[0], 0)); return 1
        if op == 'disi': self.out(f'__asm__ volatile ("disi #{o[0][1]}");'); return 1
        if op == 'reset': self.effect(); self.res = ('reset', None); return 1
        if op == 'jump': self.effect(); self.res = ('jump', None, o[0][1]); return 1
        if op in ('return', 'retfie'):
            s = self.e.sig.get(f.a, 'w:')[0]
            x = None if s == 'v' or op == 'retfie' else self.reg(0, s == 'b') if s != 'l' else self.pair(self.reg(0), self.reg(1))
            if x is not None and not x.k <= {'mem'}: self.effect(); x = self.reg(0, s == 'b') if s != 'l' else self.pair(self.reg(0), self.reg(1))
            self.res = ('ret', x); return 1
        if op == 'bra':
            if o[0][0] == 'cc': self.res = ('if', self.cond(o[0][1]), o[1][1]); self.fl = None; return 1
            if o[0][0] == 'w': self.res = ('switch', self.reg(o[0][1]), f.sw[pa]); return 1
            self.res = ('goto', None, o[0][1]); return 1
        raise Bail(t)
    def needfl(self, k):
        """Wertet ein spaeterer Befehl die Flags dieser Instruktion aus?"""
        for pa in self.blk[k + 1:]:
            q = self.f.I[pa]
            if q[0] == 'bra': return q[2][0][0] == 'cc'
            if q[0] in ('addc', 'subb', 'cpb', 'subbr', 'rrc', 'rlc'): return True
            if q[0] in ALU or q[0] in ('cp0','cp','inc','inc2','dec','dec2','com','neg','ze','se','sl','lsr','asr','btst','call','rcall','div') or q[0] == 'mov' and (len(q[2]) == 1 or q[2][1][0] == 'wreg' and q[2][0][0] == 'f'): return False
        return False
    def zonly(self, k, uns=False):
        for pa in self.blk[k + 1:]:
            q = self.f.I[pa]
            if q[0] == 'bra': return q[2][0][1] in (('z', 'nz', 'c', 'nc', 'geu', 'ltu', 'gtu', 'leu') if uns else ('z', 'nz'))
        return True
    def call(self, o):
        e = self.e
        if o[0][0] == 'w':
            fp = self.reg(o[0][1]); raise Bail('indirekter Aufruf')
        g = o[0][1]
        if g not in e.funcs: raise Bail(f'Ziel {g:#x}')
        s = e.sig.get(g)
        if s is None or (g in e.bail and not (g in e.S and e.S[g]['sig']) and g not in VARARG): raise Bail(f'Signatur von {g:#x} unbekannt')
        ret, args = s.split(':'); av = []
        for r, c in enumerate(args):
            if c in 'VS': continue
            if c == '-': av.append('0'); continue
            x = self.reg(r, c == 'b')
            if 'vol' in x.k and sum(self.R[q][0] is not None and 'vol' in self.R[q][0].k for q in range(min(8, len(args))) if q in self.R) > 1: x = self.mat(x, c == 'b')
            av.append(self.ptr(x, c) if e.name(g) not in ('delay', 'delay_poll') else x.t)
        if 'S' in args:
            c = args.count('S')
            if len(self.stk) < c: raise Bail('Stackargumente fehlen')
            av += [x.t for x in reversed(self.stk[len(self.stk) - c:])]
        if g in VARARG:
            if not self.stk: raise Bail('vararg ohne Stack')
            av += [self.ptr(x, 'w') if i == 0 else f'(uint16_t){x.a()}' for i, x in enumerate(reversed(self.stk))]
        # Argumentregister gelten als verbraucht, alles andere vor dem Aufruf sichern
        for r in range(8):
            c = self.R.get(r)
            if c is not None:
                if not c[4] and c[0] is not None and 'vol' in c[0].k: self.out(f'(void){c[0].a()};')
                del self.R[r]
        self.effect(); e.calls.add(g); txt = f'{e.name(g)}({", ".join(av)})'
        if ret == 'l' :
            if self.uses(1, self.idx, 0): self.set32(0, X(txt, True, None, {'vol'})); return
        if ret == 'v':                                 # Registerreste nach void-Aufruf sind Muell
            self.out(txt + ';'); self.fl = None
            for r in (0, 1):
                if self.uses(r, self.idx, False): self.setr(r, con(0))
            return
        if self.uses(0, self.idx, ret == 'b'): self.setr(0, X(txt, True, None, {'vol', 'mem'}), ret == 'b')
        else: self.out(txt + ';')
        self.fl = None
    def ptr(self, x, c):
        if c == 'w' and x.v is not None and x.v >= 0x8000:
            s = self.e.cstr(x.v)
            if s and len(s) > 1: self.e.strings[x.v] = s; return f'S_{x.v:04X}'
        return x.t
    # -- Strukturierung -----------------------------------------------------
    def generate(self):
        f = self.f; f.liveness(); self.gl = set(); n = len(f.B); self.blocks = [self.block(i) for i in range(n)]
        self.cascades(); self.need = set(); self.body = []; self.region(0, n, 1, [])
        return self.assemble()
    CMPX = re.compile(r'^(\(int16_t\))?\(?(v\d+|LOC16\(\d+\))\)? (==|!=|<|>|<=|>=) (?:\(int16_t\))?(0x[0-9a-f]+|\d+)u?$')
    def cascades(self):
        """Baeume aus Vergleichen einer lokalen Variablen mit Konstanten als Fallunterscheidung erkennen."""
        f = self.f; n = len(f.B); self.dead = set(); pred = {}
        for i in range(n):
            for q in f.succ[i]: pred.setdefault(q, set()).add(i)
        def cmpx(i):
            r = self.blocks[i][1]; m = self.CMPX.match(r[1].t) if r and r[0] == 'if' else None
            return (m[2], bool(m[1]), m[3], int(m[4], 0)) if m else None
        for i in range(n):
            c = cmpx(i)
            if not c or i in self.dead: continue
            var = c[0]; tree = {i}; ks = set(); st = [i]
            while st:
                j = st.pop(); c = cmpx(j)
                if c: ks.add(c[3])
                for q in f.succ[j]:
                    r = self.blocks[q][1]; cq = cmpx(q)
                    if q not in tree and not self.blocks[q][0] and pred[q] <= tree and (cq and cq[0] == var or r and r[0] == 'goto'): tree.add(q); st.append(q)
            if len(ks) < 2: continue
            def dest(v):
                j = i; w = 0
                while j in tree:
                    c = cmpx(j)
                    if c:
                        sg = lambda z: z - 0x10000 if c[1] and z & 0x8000 else z
                        a, b = sg(v), sg(c[3]); t = {'==': a == b, '!=': a != b, '<': a < b, '>': a > b, '<=': a <= b, '>=': a >= b}[c[2]]
                        j = f.succ[j][1] if t else f.succ[j][0]
                    else: j = f.succ[j][0]
                    w += 1
                    if w > 60: return None
                return j
            pts = {0, 1, 0x7fff, 0x8000, 0xffff} | {k + d & 0xffff for k in ks for d in (-1, 0, 1)}; mp = {v: dest(v) for v in pts}
            if None in mp.values(): continue
            srt = sorted(pts); dflt = mp[0x7fff]; cases = {}
            ok = True
            for a, b in zip(srt, srt[1:]):
                if b - a > 1 and not (mp[a] == mp[b] == dflt): ok = ok and mp[a] == mp[b] and b - a < 12
            if not ok or mp[0xffff] != dflt or mp[0x8000] != dflt: continue
            for a, b in zip(srt, srt[1:] + [0x10000]):
                for v in range(a, b if b - a < 12 else a + 1):
                    if mp[a] != dflt: cases.setdefault(mp[a], []).append(v)
            if sum(map(len, cases.values())) < 2: continue
            self.blocks[i] = (self.blocks[i][0], ('switchv', X(var, True), cases, dflt)); self.dead |= tree - {i}
            f.succ[i] = list(cases) + [dflt]
            for j in tree - {i}: f.succ[j] = []
    def emit(self, d, s): self.body.append('    ' * d + s)
    def jump(self, tgt, nxt, d, loops):
        """Sprung zu Block tgt; nxt = Block, der ohnehin folgt."""
        if tgt == nxt: return
        if loops and loops[-1][0] == tgt: self.emit(d, 'break;'); return
        if loops and loops[-1][1] == tgt: self.emit(d, 'continue;'); return
        r = self.blocks[tgt]
        if r[1] and r[1][0] == 'ret' and not r[0] : self.emit(d, 'return;' if r[1][1] is None else f'return {r[1][1].t};'); return
        self.need.add(tgt); self.emit(d, f'goto L_{f"{self.f.B[tgt][0]:06x}"};')
    def neg(self, i):
        """Bedingung des Blocks i negiert."""
        c = self.blocks[i][1][1].t; m = re.match(r'^(.*) (==|!=|<|>=|>|<=) ([^&|]*)$', c)
        if m and self.bal(m[1]) and self.bal(m[3]): return f'{m[1]} {({"==":"!=","!=":"==","<":">=",">=":"<",">":"<=","<=":">"}[m[2]])} {m[3]}'
        return f'!({c})'
    @staticmethod
    def bal(s):
        d = 0
        for ch in s:
            d += ch == '('; d -= ch == ')'
            if d < 0: return False
        return d == 0
    def segments(self, i, ts, j, d, loops, follow):
        """Fallbloecke hinter einem switch getrennt strukturieren, damit keine Verzweigung ueber Fallgrenzen reicht."""
        ts = [t for t in ts if i < t < j]
        a = i + 1
        for t in ts:
            if a < t: self.region(a, t, d, loops, t)
            a = t
        self.region(a, j, d, loops, follow); return j
    def after(self, i, j, follow, d, loops):
        """Schleifenende am Regionsrand, dahinter geht es aber woanders weiter."""
        if i == j and follow != j and j < len(self.f.B): self.jump(j, follow, d, loops)
    def region(self, i, j, d, loops, follow=None):
        """Bloecke i..j-1 ausgeben; danach laeuft es bei `follow` (Vorgabe j) weiter."""
        f = self.f; follow = j if follow is None else follow
        while i < j:
            # Schleife ab i?  letzter Rueckwaertssprung auf i innerhalb der Region
            back = [k for k in range(i, j) if i in f.succ[k] and (not loops or loops[-1][2] != i)]
            if back:
                b = max(back); r = self.blocks[b][1]
                inner = loops + [(b + 1, None, i)]
                self.body.append(('lab', i))
                if r and r[0] == 'if' and f.bi[r[2]] == i and b + 1 <= j:
                    self.emit(d, 'do {'); self.region(i, b, d + 1, [(b + 1, None, i)], b)
                    if b != i or True: self.body.append(('lab', b)) if b != i else None
                    for s in self.blocks[b][0]: self.emit(d + 1, s)
                    self.emit(d, f'}} while ({r[1].t});'); i = b + 1; self.after(i, j, follow, d, loops); continue
                if r and r[0] == 'goto' and f.bi[r[2]] == i:
                    self.emit(d, 'for (;;) {'); self.region(i, b + 1, d + 1, [(b + 1, i, i)], i); self.emit(d, '}'); i = b + 1; self.after(i, j, follow, d, loops); continue
            st, r = self.blocks[i]
            if i in self.dead: i += 1; continue
            self.body.append(('lab', i))
            if r and r[0] == 'switchv':
                for q in st: self.emit(d, q)
                self.emit(d, f'switch ({r[1].t}) {{')
                for tgt, vs in sorted(r[2].items(), key=lambda z: z[0]): self.need.add(tgt); self.emit(d, ' '.join(f'case {v}:' for v in vs) + f' goto L_{f.B[tgt][0]:06x};')
                self.need.add(r[3]); self.emit(d, f'default: goto L_{f.B[r[3]][0]:06x};'); self.emit(d, '}'); self.emit(d, 'unreachable();'); i = self.segments(i, sorted(list(r[2]) + [r[3]]), j, d, loops, follow); continue
            # while-Muster: goto Pruefblock; Rumpf; Pruefblock mit Ruecksprung auf Rumpf
            if r and r[0] == 'goto':
                c = f.bi[r[2]]
                if i + 1 < c < j:
                    bk = [k for k in range(c, j) if i + 1 in f.succ[k] and self.blocks[k][1] and self.blocks[k][1][0] == 'if']
                    ent = [k for k in range(len(f.B)) if i + 1 in f.succ[k]]
                    if bk and ent == bk and len(bk) == 1:
                        b = bk[0]
                        for s in st: self.emit(d, s)
                        ex = b + 1
                        self.body.append(('lab', c))
                        if b == c and not self.blocks[c][0]:
                            self.emit(d, f'while ({self.blocks[c][1][1].t}) {{'); self.region(i + 1, c, d + 1, [(ex, c, None)], c)
                            self.emit(d, '}')
                        else:
                            self.emit(d, 'for (;;) {'); self.region(c, b, d + 1, [(ex, None, -1 - c)], b); self.body.append(('lab', b)) if b != c else None
                            for s in self.blocks[b][0]: self.emit(d + 1, s)
                            self.emit(d + 1, f'if ({self.neg(b)}) break;'); self.region(i + 1, c, d + 1, [(ex, c, None)], c); self.emit(d, '}')
                        i = b + 1; self.after(i, j, follow, d, loops); continue
            for s in st: self.emit(d, s)
            nx = i + 1 if i + 1 < j else follow
            if r is None: self.jump(f.succ[i][0], nx, d, loops); i += 1; continue
            if r[0] == 'ret': self.emit(d, 'return;' if r[1] is None else f'return {r[1].t};'); i += 1; continue
            if r[0] == 'jump': self.emit(d, f'jump_to(0x{r[2]:x});'); i += 1; continue
            if r[0] == 'reset': self.emit(d, 'mcu_reset();'); i += 1; continue
            if r[0] == 'goto': self.jump(f.bi[r[2]], nx, d, loops); i += 1; continue
            if r[0] == 'switch':
                self.emit(d, f'switch ({r[1].t}) {{')
                by = {}
                for k, x in enumerate(r[2]): by.setdefault(x, []).append(k)
                top = max(by, key=lambda q: len(by[q]))
                if len(by[top]) > 3: by[top] = None
                for x, ks in by.items(): self.need.add(f.bi[x]); self.emit(d, ('default:' if ks is None else ' '.join(f'case {k}:' for k in ks)) + f' goto L_{x:06x};')
                self.emit(d, '}'); self.emit(d, 'unreachable();'); i = self.segments(i, sorted(f.bi[x] for x in by), j, d, loops, follow); continue
            # bedingter Sprung
            tg = f.bi[r[2]]
            if i + 1 < tg <= j and (tg < j or follow == j or True):
                e = tg; lastr = self.blocks[tg - 1][1]; els = None
                if tg == j and follow != j: pass
                if lastr and lastr[0] == 'goto':
                    x = f.bi[lastr[2]]
                    if tg < x <= j and tg - 1 > i and (x < j or follow == j): els = x
                    elif tg < j and x == follow and x != tg and tg - 1 > i: els = j
                mark = len(self.body); real = tg if tg < j else None
                if tg == j and follow != j:                 # Ziel ist hinter der Region, folgt aber woanders
                    self.emit(d, f'if ({r[1].t}) {{'); self.jump(tg, follow, d + 1, loops); self.emit(d, '}'); i += 1; continue
                self.emit(d, f'if ({self.neg(i)}) {{')
                if els is not None:
                    fo = f.bi[lastr[2]]
                    self.region(i + 1, tg, d + 1, loops, fo); self.emit(d, '} else {'); self.region(tg, els, d + 1, loops, els if els < j else follow); self.emit(d, '}'); i = els
                else: self.region(i + 1, tg, d + 1, loops, tg if tg < j else follow); self.emit(d, '}'); i = tg
                continue
            self.emit(d, f'if ({r[1].t}) {{'); L = len(self.body); self.jump(tg, None, d + 1, loops); self.emit(d, '}')
            self.jump(i + 1, nx, d, loops); i += 1
    def assemble(self):
        f, e = self.f, self.e; ret, args = e.sig[f.a].split(':'); L = []
        ty = {'v': 'void', 'b': 'uint8_t', 'w': 'uint16_t', 'l': 'uint32_t'}
        L.append(proto(e, f.a) if not f.isr else f'void ISR_ATTR {e.name(f.a)}(void)'); L.append('{')
        params = {r for r, c in enumerate(args) if c not in '-S'}
        cp = sorted(r for r in params & self.wv)
        ws = (self.wv | self.usesw | {r for s in f.lin for r, _ in s if r < 14}) - params
        ws = {r for r in ws if r < 14}
        txt = '\n'.join(x for x in self.body if isinstance(x, str))
        def used(n): return re.search(r'\b' + n + r'\b', txt)
        w = [f'w{r}' for r in sorted(ws) if used(f'w{r}')]
        if cp:
            for r in cp: L[0] = re.sub(rf'\bw{r}\b', f'p{r}', L[0]); L.append(f'    uint16_t w{r} = p{r};')
        self.bparam = {r for r in params - self.wv if args[r] == 'b'}
        if w: L.append(f'    uint16_t {", ".join(x + " = 0" for x in w)};')
        un = f.maybe_uninit()
        for T, k in (('uint8_t', 'b'), ('uint16_t', 'w')):
            q = [f'v{o}' + (' = 0' if o in un else '') for o, s in sorted(f.scal.items()) if s == k and used(f'v{o}')]
            if q: L.append(f'    {T} {", ".join(q)};')
        for T in ('uint8_t', 'uint16_t', 'uint32_t'):
            q = [n for n, t in self.temps if t == T and used(n)]
            for z in range(0, len(q), 14): L.append(f'    {T} {", ".join(q[z:z+14])};')
        if re.search(r'\b(LOC8|LOC16|FRP|fr)\b', txt): L.append(f'    uint8_t fr[{max(2, f.frame + 1 & ~1)}] __attribute__((aligned(2)));')
        L.append('')
        for x in self.body:
            if isinstance(x, tuple):
                if x[1] in self.need: self.need.discard(x[1]); L.append(f'L_{f.B[x[1]][0]:06x}: ;')
            else:
                for r in self.bparam: x = re.sub(rf'\(uint8_t\)w{r}\b', f'w{r}', x)
                L.append(x)
        L.append('}'); e.globals |= self.gl; return '\n'.join(L)

def proto(e, a):
    ret, args = e.sig[a].split(':'); ty = {'v': 'void', 'b': 'uint8_t', 'w': 'uint16_t', 'l': 'uint32_t', '-': 'uint16_t'}
    ps = [f'uint16_t s{r - args.index("S")}' if c == 'S' else f'{ty[c]} w{r}' if c != '-' else f'uint16_t unused{r}' for r, c in enumerate(args) if c != 'V']
    if a in VARARG: ps += ['uint16_t fmt', '...']
    return f'{ty[ret]} {e.name(a)}({", ".join(ps) or "void"})'

def solve(env):
    """Signaturen aller Funktionen per Fixpunkt."""
    env.calls = set(); env.globals = set(); env.bail = {}
    for a, s in env.S.items():
        if s['sig']:
            r, _, g = s['sig'].split('|')[0].partition(':'); env.sig[a] = r + ':' + re.sub('l', 'ww', re.sub(r'[io]\d+|p', 'w', g))
    fixed = set(env.sig); fixed |= set()
    for a in env.F:
        try: env.fn[a] = Fn(env, a)
        except Bail as x: env.bail[a] = str(x)
    for a in env.F: env.sig.setdefault(a, 'v:')
    for a in VARARG: env.sig[a] = 'w:wV'; fixed.add(a)
    for _ in range(12):
        ch = False
        for a, f in env.fn.items():
            if a in fixed: continue
            try: s = f.infer_args()
            except Bail as x: env.bail[a] = str(x); continue
            r = env.sig[a][0]
            if env.sig[a] != r + ':' + s: env.sig[a] = r + ':' + s; ch = True
        need = {}
        for a, f in env.fn.items():
            try: f.liveness()
            except Bail as x: env.bail[a] = str(x); continue
            for i, b in enumerate(f.B):
                live = set(f.lout[i])
                for pa in reversed(b):
                    U, D = f.usedef(pa); op, sf, o, n, t = f.I[pa]
                    if op in ('call', 'rcall') and o[0][0] == 'f':
                        g = o[0][1]
                        if (1, 'L') in live: need.setdefault(g, set()).add('l')
                        if (0, 'L') in live: need.setdefault(g, set()).add('w')
                    live = (live - D) | U
        for g, k in need.items():
            if g in fixed or g not in env.sig: continue
            r = 'l' if 'l' in k else (env.fn[g].ret_kind() if g in env.fn else 'w')
            if env.sig[g][0] != r: env.sig[g] = r + env.sig[g][1:]; ch = True
        if not ch: break
    for a in list(env.bail): env.fn.pop(a, None)

if __name__ == '__main__':
    import collections
    env = Env(sys.argv[1], sys.argv[2], load_symbols(sys.argv[3])); solve(env); C = collections.Counter(); ok = 0; w = 0
    want = [int(x, 16) for x in sys.argv[4:]]
    for a in env.F:
        if a < 0x5100: continue
        try:
            if a in env.bail: raise Bail(env.bail[a])
            src = Gen(env.fn[a]).generate(); ok += 1; w += sum(x[3] // 2 for x in env.fn[a].I.values())
            if a in want: print(src)
        except Bail as x: C[re.sub(r'0x[0-9a-f]+', 'X', str(x))] += 1; want and a in want and print('BAIL', x)
    if not want: print(ok, 'uebersetzbar,', w, 'Worte'); [print(n, k) for k, n in C.most_common(60)]
