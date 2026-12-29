"""pretty.py -- Lesbarkeitsstufe: zerlegt den von decomp.py erzeugten C-Text in einen
Syntaxbaum, vereinfacht ihn verhaltensgleich und gibt ihn mit Namen aus.
Typregeln: int ist 16 Bit; uint8_t wird zu int, uint16_t bleibt vorzeichenlos."""
import re

TOK = re.compile(r'\s*(0x[0-9a-f]+u?l?|\d+u?l?|[A-Za-z_]\w*|->|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^~!()<>=,?:\[\]])')
TYPES = {'uint8_t': 'u8', 'uint16_t': 'u16', 'uint32_t': 'u32', 'int8_t': 's8', 'int16_t': 's16', 'int32_t': 's32', 'uintptr_t': 'u16'}
CNAME = {v: k for k, v in TYPES.items() if k != 'uintptr_t'}
PREC = {'*': 10, '/': 10, '%': 10, '+': 9, '-': 9, '<<': 8, '>>': 8, '<': 7, '>': 7, '<=': 7, '>=': 7, '==': 6, '!=': 6, '&': 5, '^': 4, '|': 3, '&&': 2, '||': 1}
CMP = ('<', '>', '<=', '>=', '==', '!='); INV = {'<': '>=', '>=': '<', '>': '<=', '<=': '>', '==': '!=', '!=': '=='}

class P:
    def __init__(s, t): s.t = TOK.findall(t); s.i = 0; assert ''.join(s.t) == re.sub(r'\s', '', t), t
    def pk(s): return s.t[s.i] if s.i < len(s.t) else None
    def nx(s): s.i += 1; return s.t[s.i - 1]
    def expr(s, p=0):
        a = s.un()
        while True:
            o = s.pk()
            if o in PREC and PREC[o] > p: s.nx(); a = ('bin', o, a, s.expr(PREC[o]))
            else: return a
    def un(s):
        t = s.nx()
        if t in ('-', '~', '!'): return ('un', t, s.un())
        if t == '(':
            if s.pk() in TYPES or s.pk() == 'void': ty = s.nx(); assert s.nx() == ')'; return ('cast', TYPES.get(ty, 'void'), s.un())
            e = s.expr(); assert s.nx() == ')'; return e
        if t == '0': return ('sn', 0, 16)
        if t[0].isdigit(): return ('n', int(t.rstrip('ul'), 0), 32 if t.endswith('l') else 16)
        if s.pk() == '(':
            s.nx(); a = []
            while s.pk() != ')':
                a.append(s.expr())
                if s.pk() == ',': s.nx()
            s.nx(); return ('call', t, tuple(a))
        return ('id', t)
def pe(t): p = P(t); e = p.expr(); assert p.pk() is None, t; return e

def parse(lines):
    """Funktionsrumpf -> Anweisungsliste.  Knoten: ('if',c,[..],[..]) ('while',c,b) ('loop',b) ('do',b,c)
    ('switch',e,[(werte|None,label)]) ('lab',n) ('goto',n) ('break',) ('continue',) ('ret',e|None) ('set',l,r) ('ex',e) ('raw',t)"""
    it = [l.strip() for l in lines if l.strip()]; pos = [0]
    def block():
        out = []
        while pos[0] < len(it):
            l = it[pos[0]]; pos[0] += 1
            if l == '}' or l.startswith('} '): pos[0] -= 1; return out
            m = re.match(r'if \((.*)\) \{$', l)
            if m:
                a = block(); b = []; e = it[pos[0]]; pos[0] += 1
                if e == '} else {': b = block(); pos[0] += 1
                out.append(('if', pe(m[1]), a, b)); continue
            m = re.match(r'if \((.*)\) break;$', l)
            if m: out.append(('if', pe(m[1]), [('break',)], [])); continue
            m = re.match(r'while \((.*)\) \{$', l)
            if m: b = block(); pos[0] += 1; out.append(('while', pe(m[1]), b)); continue
            if l == 'for (;;) {': b = block(); pos[0] += 1; out.append(('loop', b)); continue
            if l == 'do {': b = block(); m = re.match(r'\} while \((.*)\);$', it[pos[0]]); pos[0] += 1; out.append(('do', b, pe(m[1]))); continue
            m = re.match(r'switch \((.*)\) \{$', l)
            if m:
                cs = []
                while it[pos[0]] != '}':
                    q = it[pos[0]]; pos[0] += 1; vs = [int(x) for x in re.findall(r'case (\d+):', q)]; cs.append((vs or None, re.search(r'goto (\w+);', q)[1]))
                pos[0] += 1; out.append(('switch', pe(m[1]), cs)); continue
            m = re.match(r'(L_[0-9a-f]+): ;$', l)
            if m: out.append(('lab', m[1])); continue
            m = re.match(r'goto (\w+);$', l)
            if m: out.append(('goto', m[1])); continue
            if l in ('break;', 'continue;'): out.append((l[:-1],)); continue
            m = re.match(r'return(?: (.*))?;$', l)
            if m: out.append(('ret', pe(m[1]) if m[1] else None)); continue
            if l.startswith('__asm__'): out.append(('raw', l)); continue
            m = re.match(r'(\w+(?:\([^=]*\))?) = (.*);$', l)
            if m: out.append(('set', pe(m[1]), pe(m[2]))); continue
            out.append(('ex', pe(l.rstrip(';'))))
        return out
    return block()

def walk(e):
    yield e
    if e[0] == 'bin': yield from walk(e[2]); yield from walk(e[3])
    elif e[0] in ('un', 'cast'): yield from walk(e[2])
    elif e[0] == 'call':
        for a in e[2]: yield from walk(a)
def emap(f, e):
    if e[0] == 'bin': e = ('bin', e[1], emap(f, e[2]), emap(f, e[3]))
    elif e[0] in ('un', 'cast'): e = (e[0], e[1], emap(f, e[2]))
    elif e[0] == 'call': e = ('call', e[1], tuple(emap(f, a) for a in e[2]))
    return f(e)
def smap(fe, B):
    """Ausdruecke in einer Anweisungsliste abbilden."""
    out = []
    for s in B:
        k = s[0]
        if k == 'if': s = (k, fe(s[1]), smap(fe, s[2]), smap(fe, s[3]))
        elif k == 'while': s = (k, fe(s[1]), smap(fe, s[2]))
        elif k == 'loop': s = (k, smap(fe, s[1]))
        elif k == 'do': s = (k, smap(fe, s[1]), fe(s[2]))
        elif k == 'for': s = (k, smap(fe, [s[1]])[0], fe(s[2]), smap(fe, [s[3]])[0], smap(fe, s[4]))
        elif k == 'switch': s = (k, fe(s[1]), s[2])
        elif k == 'ret' and s[1]: s = (k, fe(s[1]))
        elif k == 'set': s = (k, fe(s[1]), fe(s[2]))
        elif k == 'ex': s = (k, fe(s[1]))
        elif k == 'cases': s = (k, fe(s[1]), [(v, smap(fe, b)) for v, b in s[2]])
        out.append(s)
    return out
def subs(B):
    """Alle Anweisungslisten (rekursiv)."""
    yield B
    for s in B:
        for x in s[1:]:
            if isinstance(x, list) and s[0] not in ('switch', 'cases'): yield from subs(x)
        if s[0] == 'cases':
            for _, b in s[2]: yield from subs(b)
def kids(x, f):
    """f auf alle Unterlisten einer Anweisung anwenden."""
    if x[0] == 'switch': return x
    if x[0] == 'cases': return (x[0], x[1], [(v, f(b)) for v, b in x[2]])
    return tuple(f(q) if isinstance(q, list) else q for q in x)
def exprs(B):
    r = []
    smap(lambda e: r.append(e) or e, B); return r
PURE = {'MEM8', 'MEM16', 'ROM8', 'ROM16', 'LOC8', 'LOC16', 'FRP', 'U32', 'JOIN8', 'SWAP16', 'SHL', 'SHR', 'SAR', 'strlen_', 'strcmp_', 'strncmp_', 'wstrlen', 'STR_EQ', 'STR_EQ_N', 'TEXT_AT'}
MEMF = {'MEM8', 'MEM16', 'LOC8', 'LOC16', 'strlen_', 'strcmp_', 'strncmp_', 'wstrlen', 'STR_EQ', 'STR_EQ_N', 'TEXT_AT'}
SFRS = re.compile(r'^(TBLPAG|PSVPAG|INTCON\d|IFS\d|IEC\d|CN\w+|TMR\d|PR\d|T\dCON|I2C\w+|U\d\w+|SPI1\w+|(TRIS|PORT|LAT)[B-G]|AD1PCFGL|RCON|OSC\w+|CLKDIV|NVM\w+)$')
def effect(e): return any(x[0] == 'call' and x[1] not in PURE or x[0] == 'id' and SFRS.match(x[1]) for x in walk(e))
def reads(e): return any(x[0] == 'call' and x[1] in MEMF or x[0] == 'id' and re.match(r'g(8|16|32)_', x[1]) for x in walk(e))
def neg(e):
    if e[0] == 'un' and e[1] == '!': return e[2]
    if e[0] == 'bin' and e[1] in INV: return ('bin', INV[e[1]], e[2], e[3])
    if e[0] == 'bin' and e[1] in ('&&', '||'): return ('bin', '||' if e[1] == '&&' else '&&', neg(e[2]), neg(e[3]))
    return ('un', '!', e)

class Pretty:
    def __init__(s, cfg): s.c = cfg        # cfg: gtype, ret, names, ...
    # -- Typen --------------------------------------------------------------
    def ty(s, e):
        k = e[0]
        if k == 'n': return 'u32' if e[2] == 32 else 'u16'
        if k == 'sn': return 's16'
        if k == 'id':
            m = re.match(r'g(8|16|32)_', e[1])
            if m: return s.c.sgn.get(e[1]) or 'u' + m[1]
            return s.vt.get(e[1], 'u16')
        if k == 'cast': return e[1]
        if k == 'call':
            n = e[1]
            if n in ('MEM8', 'ROM8', 'LOC8', 'SFR8'): return 'u8'
            if n == 'U32': return 'u32'
            return s.c.ret.get(n, 'u16')
        if k == 'un': return 's16' if e[1] == '!' else s.prom(s.ty(e[2]))
        if e[1] in CMP or e[1] in ('&&', '||'): return 's16'
        a, b = s.prom(s.ty(e[2])), s.prom(s.ty(e[3]))
        if e[1] in ('<<', '>>'): return a
        for t in ('u32', 's32', 'u16'):
            if t in (a, b): return t
        return 's16'
    @staticmethod
    def prom(t): return 's16' if t in ('u8', 's8') else t
    def nonneg(s, e):
        """Wert sicher in 0..0x7fff (als int unveraendert)?"""
        if e[0] in ('n', 'sn'): return e[1] < 0x8000
        t = s.ty(e)
        if t == 'u8': return True
        if e[0] == 'bin' and e[1] == '&': return s.nonneg(e[2]) or s.nonneg(e[3])
        if e[0] == 'bin' and e[1] in ('>>', '/', '%') : return s.nonneg(e[2])
        if e[0] == 'bin' and e[1] == '+' and all(x[0] == 'n' and x[1] < 0x4000 or s.ty(x) == 'u8' for x in e[2:4]): return True
        return False
    # -- Ausdruecke vereinfachen --------------------------------------------
    def simp(s, e, ctx=None):
        """ctx: Breite, auf die das Ergebnis ohnehin gekuerzt wird (8/16) oder None."""
        k = e[0]
        if k == 'cast':
            t = e[1]
            if t == 'void': return ('cast', t, s.simp(e[2]))
            x = e[2]
            while x[0] == 'cast' and x[1] in CNAME and int(x[1][1:]) >= int(t[1:]): x = x[2]     # innere, weitere Casts wirkungslos
            x = s.simp(x, int(t[1:]) if int(t[1:]) <= 16 else None); tx = s.ty(x)
            if tx == t: return x
            if ctx and int(t[1:]) >= ctx and tx[1:] != '32': return x
            if t == 's16' and tx in ('s8', 'u8'): return x
            if t in ('u16', 's16') and x[0] == 'bin' and x[1] not in CMP and tx == t: return x
            if t == 'u8' and x[0] == 'n' and x[1] < 256: return x
            if t == 'u8' and x[0] == 'bin' and x[1] == '&' and any(q[0] == 'n' and q[1] < 256 for q in x[2:4]) and tx == 'u16': return x
            return ('cast', t, x)
        if k == 'un':
            if e[1] == '!': return neg(s.cnd(e[2]))
            return ('un', e[1], s.simp(e[2], ctx))
        if k == 'call':
            n, a = e[1], list(e[2])
            if n in ('MEM8', 'MEM16', 'ROM8', 'ROM16', 'FRP', 'LOC8', 'LOC16'): return ('call', n, tuple(s.simp(x, 16) for x in a))
            if n in ('SHL', 'SHR', 'SAR', 'U32', 'JOIN8', 'SWAP16', 'BIT_SET', 'BIT_CLR', 'BIT_TGL'): return ('call', n, tuple(s.simp(x) for x in a))
            pt = s.c.par.get(n)
            out = []
            for i, x in enumerate(a):
                w = {'b': 8, 'w': 16}.get(pt[i], 16) if pt and i < len(pt) else 16
                x = s.simp(x, w)
                if n == 'sprintf_ram' and i >= 2:
                    while x[0] == 'cast' and x[1] in ('u16', 's16') and s.ty(x[2]) in ('u8', 's8', 'u16'): x = x[2]
                out.append(x)
            return ('call', n, tuple(out))
        if k != 'bin': return e
        o = e[1]
        if o in ('&&', '||'): return ('bin', o, s.cnd(e[2]), s.cnd(e[3]))
        if o in CMP: return s.cmp(e)
        low = o in ('+', '-', '*', '&', '|', '^')          # untere Bits haengen nur von unteren Bits ab
        a = s.simp(e[2], ctx if low else None); b = s.simp(e[3], ctx if low else None)
        if o == '<<': a = s.simp(e[2], ctx)
        if low and not ctx:
            # Cast auf einer Seite entbehrlich, wenn das Ergebnis vorzeichenlos 16 Bit bleibt
            def drop(x, y): return x[2] if x[0] == 'cast' and x[1] == 'u16' and s.ty(x[2]) == 'u8' and s.prom(s.ty(y)) == 'u16' else x
            a = drop(a, b); b = drop(b, a)
        if o in ('+', '-') and b[0] == 'n' and b[1] == 0: return a
        if o == '|' and a[0] == 'n' and a[1] == 0: return b
        if o in ('&',) and b[0] == 'n' and b[1] == 0xffff and s.ty(a) in ('u8', 'u16'): return a
        if o == '+' and b[0] == 'n' and b[2] == 16 and 0xff00 <= b[1] and s.ty(a) == 'u16': return ('bin', '-', a, ('n', 0x10000 - b[1], 16))
        if o == '*' and b[0] == 'n' and b[1] == 1: return a if s.ty(a)[1:] == s.ty(e)[1:] else ('bin', o, a, b)
        return ('bin', o, a, b)
    def cmp(s, e):
        o, a, b = e[1], s.simp(e[2]), s.simp(e[3])
        def strip(x):                                       # (uint16_t)u8 -> u8
            while x[0] == 'cast' and x[1] == 'u16' and s.ty(x[2]) == 'u8': x = x[2]
            return x
        a1, b1 = strip(a), strip(b)
        if s.ty(a) == 'u8' and s.ty(b) == 's8': b = b1 = ('cast', 'u8', b)       # Bytevergleich: beide Seiten vorzeichenlos
        if s.ty(b) == 'u8' and s.ty(a) == 's8': a = a1 = ('cast', 'u8', a)
        if s.nonneg(a1) and s.nonneg(b1): a, b = a1, b1
        elif s.prom(s.ty(b)) == 'u16': a = a1
        elif s.prom(s.ty(a)) == 'u16': b = b1
        # (uint16_t)s8 == Konstante/u8: Vorzeichenwerte koennen nur bei Konstanten < 0x80 weggelassen werden
        if o in ('==', '!='):
            if a[0] == 'cast' and a[1] == 'u16' and s.ty(a[2]) == 's8' and (b[0] == 'n' and b[1] < 0x80): a = a[2]
            if a[0] == 'cast' and a[1] == 'u8' and s.ty(a[2]) == 's8' and (b[0] == 'n' and b[1] < 0x80): a = a[2]
        # signed-Vergleich mit kleiner Konstante
        if b[0] == 'cast' and b[1] in ('s8', 's16', 's32') and b[2][0] == 'n' and b[2][1] < (0x80 if b[1] == 's8' else 0x8000): b = ('sn', b[2][1], 16)
        if s.ty(a) in ('s8', 's16', 's32') and b[0] == 'n' and b[1] < 0x80 and o in ('==', '!='): b = ('sn', b[1], 16)
        # Bittest auf SFR/Bytes: Cast um & entbehrlich
        def bits(x):
            x0 = x
            while x[0] == 'cast' and x[1] in ('u8', 'u16'): x = x[2]
            if x[0] == 'bin' and x[1] == '&' and x[3][0] == 'n' and x[3][1] < 0x100: return ('bin', '&', bits1(x[2]), x[3])
            return x0
        def bits1(x):
            while x[0] == 'cast' and x[1] in ('u8', 'u16') and s.ty(x[2]) in ('u8', 'u16'): x = x[2]
            return x
        if o in ('==', '!='): a = bits(a)
        return ('bin', o, a, b)
    def cnd(s, e): return s.simp(e)
    # -- Anweisungen --------------------------------------------------------
    def labels(s, B):
        r = {}
        for L in subs(B):
            for x in L:
                if x[0] == 'goto': r[x[1]] = r.get(x[1], 0) + 1
                if x[0] == 'switch':
                    for _, l in x[2]: r[l] = r.get(l, 0) + 1
        return r
    def ends(s, L): return bool(L) and L[-1][0] in ('goto', 'ret', 'break', 'continue')
    def struct(s, B):
        for _ in range(60):
            s.ref = s.labels(B); s.chg = False; B = s.pass1(B, None)
            if not s.chg: return B
        return B
    def pass1(s, L, follow):
        """Eine Liste umbauen; follow = Label, das unmittelbar hinter der Liste liegt."""
        L = [x for x in L if not (x[0] == 'lab' and x[1] not in s.ref)]
        out = []; i = 0
        while i < len(L):
            x = L[i]; nl = L[i + 1][1] if i + 1 < len(L) and L[i + 1][0] == 'lab' else follow if i + 1 == len(L) else None
            if x[0] == 'goto' and x[1] == nl: s.chg = True; i += 1; continue
            if out and out[-1][0] in ('goto', 'ret', 'break', 'continue') and x[0] != 'lab':   # unerreichbar, sofern keine Marke darin
                if not any(y[0] == 'lab' for Q in subs([x]) for y in Q): s.chg = True; i += 1; continue
            if x[0] == 'if':
                c, a, b = x[1], s.pass1(x[2], nl), s.pass1(x[3], nl)
                if not a and b: c, a, b = neg(c), b, []; s.chg = True
                if not a and not b:
                    if effect(c): out.append(('ex', ('cast', 'void', c)))
                    s.chg = True; i += 1; continue
                # if (A) { if (B) { X } }  ->  if (A && B) { X }
                if not b and len(a) == 1 and a[0][0] == 'if' and not a[0][3]: c, a = ('bin', '&&', c, a[0][1]), a[0][2]; s.chg = True
                # if (A) { if (B) goto L; Y } else { L: Z }  ->  if (A && !B) { Y } else { Z }
                if b and a and a[0][0] == 'if' and not a[0][3] and len(a[0][2]) == 1 and a[0][2][0][0] == 'goto' and b[0] == ('lab', a[0][2][0][1]):
                    c, a = ('bin', '&&', c, neg(a[0][1])), a[1:]; s.chg = True
                    if not a: c, a, b = neg(c), b, []
                # if (A) { ..; if (B) goto L; } else { L: Z } bleibt; if (A) { X; goto L } Y; L:  ->  if/else
                if not b and a and a[-1][0] == 'goto':
                    t = a[-1][1]; j = next((q for q in range(i + 1, len(L)) if L[q] == ('lab', t)), None)
                    if j is None and t == follow and i + 1 < len(L): j = len(L)
                    if j is not None and j > i + 1 and not any(y[0] == 'lab' for y in L[i + 1:j]):
                        rest = L[i + 1:j]
                        if len(a) == 1: x = ('if', neg(c), rest, [])
                        else: x = ('if', c, a[:-1], rest)
                        s.chg = True; L = L[:i] + [x] + L[j:]; continue
                # if (A) goto L; if (B) { L: X }  ->  if (A || B) { X }
                if not b and len(a) == 1 and a[0][0] == 'goto' and i + 1 < len(L) and L[i + 1][0] == 'if' and L[i + 1][2] and L[i + 1][2][0] == ('lab', a[0][1]) and s.ref.get(a[0][1]) == 1 and not L[i + 1][3]:
                    y = L[i + 1]; s.chg = True; L = L[:i] + [('if', ('bin', '||', c, y[1]), y[2][1:], [])] + L[i + 2:]; continue
                # if (A) { ... return } else { Y }  ->  if (A) { ... return } Y
                if b and s.ends(a) and a[-1][0] in ('ret', 'goto', 'break', 'continue'):
                    s.chg = True; L = L[:i] + [('if', c, a, [])] + b + L[i + 1:]; continue
                if b and s.ends(b) and not s.ends(a):
                    s.chg = True; L = L[:i] + [('if', neg(c), b, [])] + a + L[i + 1:]; continue
                # aufeinanderfolgende if (A) goto L; if (B) goto L;
                if not b and len(a) == 1 and a[0][0] in ('goto', 'ret') and out and out[-1][0] == 'if' and out[-1][2] == a and not out[-1][3] and not (a[0][0] == 'ret' and a[0][1] and a[0][1][0] not in ('n',)):
                    out[-1] = ('if', ('bin', '||', out[-1][1], c), a, []); s.chg = True; i += 1; continue
                out.append(('if', c, a, b)); i += 1; continue
            if x[0] == 'cases': out.append((x[0], x[1], [(v, s.pass1(b, nl)) for v, b in x[2]])); i += 1; continue
            if x[0] == 'while': out.append(('while', x[1], s.pass1(x[2], None))); i += 1; continue
            if x[0] == 'loop':
                b = s.pass1(x[1], None)
                if b and b[0][0] == 'if' and b[0][2] == [('break',)] and not b[0][3]: out.append(('while', neg(b[0][1]), b[1:])); s.chg = True
                else: out.append(('loop', b))
                i += 1; continue
            if x[0] == 'do':
                b = s.pass1(x[1], None)
                if not b: out.append(('while', x[2], [])); s.chg = True
                else: out.append(('do', b, x[2]))
                i += 1; continue
            out.append(x); i += 1
        return out
    # -- Temporaere ---------------------------------------------------------
    def count(s, B):
        r = {}
        for e in exprs(B):
            for x in walk(e):
                if x[0] == 'id': r[x[1]] = r.get(x[1], 0) + 1
        return r
    def sub1(s, st, n, e):
        f = lambda q: emap(lambda z: e if z == ('id', n) else z, q); k = st[0]
        if k == 'if': return (k, f(st[1]), st[2], st[3])
        if k == 'set': return (k, st[1] if st[1][0] == 'id' else f(st[1]), f(st[2]))
        if k in ('ex', 'ret', 'switch'): return (k, f(st[1])) + st[2:]
        return st
    def head(s, st):
        """Ausdruecke, die eine Anweisung vor ihren Unterbloecken auswertet."""
        k = st[0]
        if k in ('if', 'ex', 'switch'): return [st[1]]
        if k == 'ret': return [st[1]] if st[1] else []
        if k == 'set': return [st[2]] + ([] if st[1][0] == 'id' else [st[1]])
        return []
    def temps(s, B):
        for _ in range(40):
            cnt = s.count(B); chg = [False]
            def go(L):
                out = []; i = 0
                while i < len(L):
                    x = L[i]
                    x = kids(x, go)
                    if x[0] == 'do':
                        b, q = list(x[1]), x[2]
                        while b and b[-1][0] == 'set' and b[-1][1][0] == 'id' and b[-1][1][1][0] == 't' and cnt.get(b[-1][1][1]) == 2 and not effect(b[-1][2]) and any(z == b[-1][1] for z in walk(q)):
                            n = b[-1][1][1]; q = s.sub1(('ex', q), n, s.keep(n, b[-1][2]))[1]; b.pop(); chg[0] = True
                        x = ('do', b, q)
                    if x[0] == 'set' and x[1][0] == 'id' and re.match(r'[tv]\d+l?$', x[1][1]):
                        n = x[1][1]; e = x[2]
                        if cnt.get(n, 0) == 1:              # nie gelesen
                            chg[0] = True; i += 1
                            if effect(e): out.append(('ex', ('cast', 'void', e) if e[0] != 'call' or e[1] in PURE else e))
                            continue
                        if cnt.get(n, 0) == 2 and i + 1 < len(L):
                            y = L[i + 1]; hs = s.head(y); use = sum(1 for h in hs for z in walk(h) if z == ('id', n))
                            others = [z for h in hs for z in walk(h) if z[0] == 'call' and z[1] not in PURE and ('id', n) not in list(walk(z))]
                            effs = sum(1 for h in hs for z in walk(h) if z[0] == 'id' and SFRS.match(z[1]))
                            if use == 1 and not others and not (effect(e) and (effs or sum(1 for h in hs for z in walk(h) if z[0] == 'call' and z[1] not in PURE) > 1 or effect(e) and any(reads(h) for h in hs))):
                                L = L[:i] + [s.sub1(y, n, s.keep(n, e))] + L[i + 2:]; chg[0] = True; continue
                    out.append(x); i += 1
                return out
            B = go(B)
            if not chg[0]: return B
        return B
    def keep(s, n, e):
        """Beim Einsetzen die Breite des Temporaeren erhalten."""
        t = s.vt.get(n, 'u16'); return e if s.ty(e) == t else ('cast', t, e)
    # -- 32-Bit-Paare -------------------------------------------------------
    def pairs(s, B):
        """U32(x, y)-Paare, die durchgehend gemeinsam benutzt werden, zu einer 32-Bit-Variablen machen."""
        P32 = {}; use = {}
        for e in exprs(B):
            for x in walk(e):
                if x[0] == 'call' and x[1] == 'U32' and x[2][0][0] == x[2][1][0] == 'id': P32[x[2][0][1]] = x[2][1][1]
        loc = {}
        for lo, hi in list(P32.items()):
            if re.match(r'g16_', lo):
                if int(hi[4:], 16) != int(lo[4:], 16) + 2: P32.pop(lo)
            elif not (re.match(r'v\d+$', lo) and re.match(r'v\d+$', hi) and int(hi[1:]) == int(lo[1:]) + 2): P32.pop(lo)
        P32.update({l: h for l, h in s.c.g32.items() if l not in P32})
        def full(v):
            """rechte Seiten eines Low/High-Zuweisungspaars -> 32-Bit-Ausdruck"""
            a, b = v
            if a[0] == b[0] == 'n': return ('n', b[1] << 16 | a[1], 32)
            if a[0] == 'cast' and a[1] == 'u16' and b == ('cast', 'u16', ('bin', '>>', a[2], ('n', 16, 16))): return a[2]
            if b[0] == 'n' and b[1] == 0: return ('cast', 'u32', a)
            return ('call', 'U32', (a, b))
        def go(L):
            out = []; i = 0
            while i < len(L):
                x = L[i]; x = kids(x, go)
                y = L[i + 1] if i + 1 < len(L) else None
                if x[0] == 'set' and x[1][0] == 'id' and x[1][1] in P32 and y and y[0] == 'set' and y[1] == ('id', P32[x[1][1]]) and not any(z == x[1] for z in walk(y[2])):
                    out.append(('set', ('id', s.n32(x[1][1])), full((x[2], y[2])))); i += 2; continue
                out.append(x); i += 1
            return out
        N = go(B)
        def rep(e): return ('id', s.n32(e[2][0][1])) if e[0] == 'call' and e[1] == 'U32' and e[2][0][0] == 'id' and P32.get(e[2][0][1]) == e[2][1][1] and e[2][1][0] == 'id' else e
        N = smap(lambda e: emap(rep, e), N)
        # lokale Paare nur, wenn die Einzelteile nicht mehr vorkommen
        c = s.count(N); bad = [lo for lo, hi in P32.items() if lo[0] == 'v' and (lo in c or hi in c)]
        if bad:
            for lo in bad: s.no32.add(lo)
            if s.retry32 < 8: s.retry32 += 1; return s.pairs2(B, bad)
        for lo in P32:
            if lo[0] == 'v': s.vt[s.n32(lo)] = 'u32'
            else: s.used32.add(lo)
        return N
    def pairs2(s, B, bad):
        def hide(e): return ('call', 'U32', (('bin', '+', e[2][0], ('n', 0, 16)), e[2][1])) if e[0] == 'call' and e[1] == 'U32' and e[2][0][0] == 'id' and e[2][0][1] in bad else e
        return s.pairs(smap(lambda e: emap(hide, e), B))
    @staticmethod
    def n32(lo): return 'g32_' + lo[4:] if lo[0] == 'g' else lo + 'l'
    # -- Schleifen, Zuweisungsformen ----------------------------------------
    def loops(s, B):
        def has_cont(L): return any(x[0] == 'continue' for x in L) or any(has_cont(q) for x in L if x[0] in ('if',) for q in x[2:4])
        def go(L):
            out = []
            for x in L:
                x = kids(x, go)
                if x[0] == 'while' and x[2] and out and out[-1][0] == 'set' and out[-1][1][0] == 'id' and re.match(r'v\d+$', out[-1][1][1]):
                    v = out[-1][1]; inc = x[2][-1]
                    if inc[0] == 'set' and inc[1] == v and inc[2][0] == 'bin' and inc[2][1] in '+-' and inc[2][2] == v and v in list(walk(x[1])) and not has_cont(x[2]):
                        out[-1] = ('for', out[-1], x[1], inc, x[2][:-1]); continue
                out.append(x)
            return out
        return go(B)
    # -- Muster -------------------------------------------------------------
    def base(s, e):
        """Adresse -> (Basis, Offset)"""
        if e[0] == 'bin' and e[1] == '+' and e[3][0] == 'n': b, o = s.base(e[2]); return b, o + e[3][1]
        if e[0] == 'n': return None, e[1]
        return e, 0
    def flat(s, e, op):
        return s.flat(e[2], op) + s.flat(e[3], op) if e[0] == 'bin' and e[1] == op else [e]
    def join(s, xs, op):
        r = xs[0]
        for x in xs[1:]: r = ('bin', op, r, x)
        return r
    def pat(s, e):
        """Ketten von Einzelvergleichen zusammenfassen."""
        if e[0] == 'bin' and e[1] in ('&&', '||'):
            op = e[1]; want = '==' if op == '&&' else '!='; xs = s.flat(e, op); out = []; i = 0
            xs = [s.pat(x) if x[0] == 'bin' and x[1] in ('&&', '||') else x for x in xs]
            def ch(x):
                if x[0] == 'bin' and x[1] == want and x[2][0] == 'call' and x[2][1] == 'MEM8' and x[3][0] in ('n', 'sn') and 32 <= x[3][1] < 127: return s.base(x[2][2][0]) + (chr(x[3][1]),)
            while i < len(xs):
                c = ch(xs[i])
                if c:
                    j = i + 1; t = c[2]
                    while j < len(xs) and ch(xs[j]) and ch(xs[j])[0] == c[0] and ch(xs[j])[1] == c[1] + len(t) and len(t) < 16: t += ch(xs[j])[2]; j += 1
                    if len(t) >= 2:
                        ad = c[0] if c[0] else ('n', c[1], 16)
                        if c[0] and c[1]: ad = ('bin', '+', c[0], ('n', c[1], 16))
                        q = ('call', 'TEXT_AT', (ad, ('str', t))); out.append(q if op == '&&' else ('un', '!', q)); i = j; continue
                out.append(xs[i]); i += 1
            # x == a || x == b ...  auf der Quelle
            src = ('id', 'g8_3a58'); eq = '==' if op == '||' else '!='
            idx = [k for k, x in enumerate(out) if x[0] == 'bin' and x[1] == eq and x[2] == src and x[3][0] in ('n', 'sn')]
            vals = [out[k][3][1] for k in idx]
            if set(vals) == {1, 2, 3, 8} and len(vals) == 4:
                q = ('call', 'SOURCE_IS_SERVER', ()); q = q if op == '||' else ('un', '!', q); out = [q if k == idx[0] else x for k, x in enumerate(out) if k == idx[0] or k not in idx]
            return s.join(out, op)
        if e[0] == 'bin' and e[1] in ('==', '!=') and e[2][0] == 'call' and e[2][1] in ('strcmp_', 'strncmp_') and e[3][0] in ('n', 'sn') and e[3][1] == 0:
            q = ('call', 'STR_EQ' if e[2][1] == 'strcmp_' else 'STR_EQ_N', e[2][2]); return q if e[1] == '==' else ('un', '!', q)
        if e[0] == 'call' and e[1] == 'SOURCE_IS_SERVER': return e
        return e
    # -- Ausgabe ------------------------------------------------------------
    def num(s, v, uns=False, ctx=None):
        t = str(v) if v < 10 or ctx == 'dec' and v < 10000 else f'0x{v:02x}'
        if v > 0xffff: return t + 'ul'
        return t + ('u' if uns or v >= 0x8000 else '')
    def pr(s, e, p=0, uns=False):
        k = e[0]
        if k == 'n': return s.num(e[1], uns or e[2] == 32) + ('l' if e[2] == 32 and e[1] <= 0xffff else '')
        if k == 'sn': return s.num(e[1])
        if k == 'str': return '"' + e[1].replace('\\', '\\\\').replace('"', '\\"') + '"'
        if k == 'id': return s.c.name(e[1], s.ren)
        if k == 'cast': r = f'({CNAME.get(e[1], "void")}){s.pr(e[2], 11, True)}'; return r if p <= 11 else f'({r})'
        if k == 'un': return f'{e[1]}{s.pr(e[2], 11, True)}'
        if k == 'call': return s.c.call(s, e)
        o, a, b = e[1:]
        # Konstante braucht u, wenn sonst vorzeichenbehaftet gerechnet wuerde
        ua = ub = False
        if o not in ('&&', '||', '<<', '>>'):
            ta, tb = s.prom(s.ty(a)) if a[0] not in ('sn', 'str') else 's16', s.prom(s.ty(b)) if b[0] not in ('sn', 'str') else 's16'
            if b[0] == 'n' and ta not in ('u16', 'u32'): ub = not (o in CMP and s.nonneg(a) and b[1] < 0x8000)
            if a[0] == 'n' and tb not in ('u16', 'u32'): ua = not (o in CMP and s.nonneg(b) and a[1] < 0x8000)
        q = PREC[o]; ch = s.chr(a, b) if o in CMP else None
        dec = o in ('+', '-', '*', '/', '%', '<<', '>>') or o in CMP and not s.c.hexvar(a)
        if dec and b[0] in ('n', 'sn') and not (b[0] == 'n' and b[2] == 32): ch = ch or s.num(b[1], ub, 'dec')
        l = s.num(a[1], ua, 'dec') if dec and a[0] == 'n' and a[2] == 16 else s.pr(a, q, ua); r = ch or s.pr(b, q + 1, ub)
        if o == '&' or o == '|' or o == '^':
            if a[0] == 'bin' and a[1] != o: l = f'({s.pr(a)})'
            if b[0] == 'bin': r = f'({s.pr(b)})'
        t = f'{l} {o} {r}'
        if o == '&&' : t = ' && '.join(f'({s.pr(x)})' if x[0] == 'bin' and x[1] == '||' else s.pr(x, 2) for x in s.flat(e, '&&'))
        if o == '||' : t = ' || '.join(f'({s.pr(x)})' if x[0] == 'bin' and x[1] == '&&' else s.pr(x, 1) for x in s.flat(e, '||'))
        return f'({t})' if q < p or (p and q in (3, 4, 5) and p > 2) else t
    def chr(s, a, b):
        if b[0] in ('n', 'sn'):
            q = s.c.const(a, b[1])
            if q: return q
        if b[0] in ('n', 'sn') and a[0] == 'call' and a[1] in ('MEM8', 'LOC8') and 33 <= b[1] < 127 and b[1] not in (0x27, 0x22): return "'" + chr(b[1]).replace('\\', '\\\\').replace("'", "\\'") + "'"
    def asg(s, l, r):
        L = s.pr(l)
        if r[0] == 'n' and s.c.const(l, r[1]): return f'{L} = {s.c.const(l, r[1])}'
        if r[0] == 'cast' and r[1] in ('u8', 'u16') and s.ty(l)[1:] == r[1][1:]: r = r[2]
        if r[0] == 'bin' and r[2] == l:
            o, c = r[1], r[3]
            if o in '+-' and c[0] in ('n', 'sn') and c[1] == 1: return f'{L}{o}{o}'
            if o == '&' and c[0] == 'n' and s.ty(l) in ('u8', 'u16', 's8'):
                m = 0xff if s.ty(l)[1:] == '8' else 0xffff; inv = ~c[1] & m
                if inv and inv & inv - 1 == 0 or inv < 0x10: return f'{L} &= ~{s.num(inv)}u' if s.num(inv)[-1] != 'u' else f'{L} &= ~{s.num(inv)}'
            if o in ('+', '-', '*', '&', '|', '^', '<<') or o == '>>' and s.ty(l)[0] == 'u': return f'{L} {o}= {s.num(c[1], False, "dec") if c[0] == "n" and o in "+-*<<>>" else s.pr(c)}'
        if r[0] in ('n', 'sn') and not s.c.hexvar(l) and r[2] == 16: return f'{L} = {s.num(r[1], False, "dec")}'
        return f'{L} = {s.pr(r)}'
    def wrap(s, d, t):
        """Lange Bedingungen an && / || umbrechen."""
        ind = '    ' * d
        if len(ind + t) <= 116: return [ind + t]
        out = []; cur = ind; dep = 0; col = t.find('(') + 1; parts = re.split(r'(?<= (?:&&|\|\|) )', t) if ' && ' in t or ' || ' in t else re.split(r'(?<=, )', t)
        for q in parts:
            if len(cur) + len(q) > 116 and cur.strip(): out.append(cur.rstrip()); cur = ind + ' ' * col
            cur += q
        return out + [cur.rstrip()]
    def show(s, L, d):
        o = []; I = '    ' * d
        for x in L:
            k = x[0]
            if k == 'if':
                o += s.wrap(d, f'if ({s.pr(x[1])}) {{'); o += s.show(x[2], d + 1); b = x[3]
                while len(b) == 1 and b[0][0] == 'if':
                    y = b[0]; w = s.wrap(d, f'}} else if ({s.pr(y[1])}) {{'); o += w; o += s.show(y[2], d + 1); b = y[3]
                if b: o.append(I + '} else {'); o += s.show(b, d + 1)
                o.append(I + '}')
            elif k == 'while':
                if x[2]: o += s.wrap(d, f'while ({s.pr(x[1])}) {{'); o += s.show(x[2], d + 1); o.append(I + '}')
                else: o += s.wrap(d, f'while ({s.pr(x[1])}) {{'); o.append(I + '}')
            elif k == 'for':
                o += s.wrap(d, f'for ({s.asg(x[1][1], x[1][2])}; {s.pr(x[2])}; {s.asg(x[3][1], x[3][2])}) {{'); o += s.show(x[4], d + 1); o.append(I + '}')
            elif k == 'loop': o.append(I + 'for (;;) {'); o += s.show(x[1], d + 1); o.append(I + '}')
            elif k == 'do': o.append(I + 'do {'); o += s.show(x[1], d + 1); o += s.wrap(d, f'}} while ({s.pr(x[2])});')
            elif k == 'switch':
                o.append(I + f'switch ({s.pr(x[1])}) {{')
                for v, l in x[2]: o += s.wrap(d, 'default: goto ' + l + ';' if v is None else ' '.join(f'case {q}:' for q in v) + f' goto {l};')
                o.append(I + '}')
            elif k == 'cases':
                o.append(I + f'switch ({s.pr(x[1])}) {{')
                for v, b in x[2]:
                    if v is None: o.append(I + 'default:')
                    else: o += [I + f'case {s.num(q)}:' + s.c.casenote(x[1], q) for q in v]
                    o += [('    ' + z if z.endswith(': ;') and False else z) for z in s.show(b, d + 1)]
                    if not s.ends(b) and b[-1:] != [('raw', '/* fallthrough */')]: o.append(I + '    break;')
                o.append(I + '}')
            elif k == 'lab': o.append(f'{x[1]}: ;')
            elif k == 'goto': o.append(I + f'goto {x[1]};')
            elif k in ('break', 'continue'): o.append(I + k + ';')
            elif k == 'ret': o.append(I + ('return;' if x[1] is None else f'return {s.pr(x[1])};'))
            elif k == 'set': o += s.wrap(d, s.asg(x[1], x[2]) + ';')
            elif k == 'raw': o.append(I + x[1])
            elif k == 'ex': o += s.wrap(d, s.pr(x[1]) + ';')
        return o
    # -- Hauptablauf --------------------------------------------------------
    def run(s, text, isr=False):
        ls = text.split('\n'); sig = ls[0]; s.vt = {}; s.ren = {}; s.no32 = set(); s.retry32 = 0; s.used32 = set(); init0 = set(); arr = None
        for t, n in re.findall(r'(uint\d+_t) (\w+)[,)]', sig): s.vt[n] = TYPES[t]
        i = 2; decl = []
        while ls[i].strip():
            l = ls[i].strip(); m = re.match(r'(uint\d+_t) (.*);$', l); i += 1
            if 'fr[' in l: arr = int(re.search(r'fr\[(\d+)\]', l)[1]); s.fsize = arr; continue
            for q in m[2].split(', '):
                n, _, v = q.partition(' = '); s.vt[n] = TYPES[m[1]]
                if v == '0': init0.add(n)
                elif v: decl.append((n, v))              # uint16_t w0 = p0
        B = parse(ls[i:-1]); B = [('set', ('id', n), ('id', v)) for n, v in decl] + B
        if B and B[-1] == ('ret', None): B = B[:-1]
        B = s.jumpidx(B); B = s.unread(B); B = s.temps(B); B = s.pairs(B); B = smap(s.top, B); B = s.setctx(B); B = s.temps(B); B = s.setctx(smap(s.top, B)); B = s.struct(B); B = s.sw(B); B = s.struct(B)
        B = smap(s.top, B); B = smap(lambda e: emap(s.pat, e) if e[0] != 'bin' or e[1] not in ('&&', '||') else s.pat(emap2(s.pat, e)), B)
        B = s.loops(B); B = s.unread(B); B = s.c.idioms(s, B); B = s.params(B, sig)
        s.locals(B); s.names(B); body = s.show(B, 1); c = s.count(B); used = '\n'.join(body); D = []
        for t in ('u8', 'u16', 'u32'):
            vs = [n for n in s.vt if s.vt[n] == t and n in c and not re.match(rf'.*\b{n}\b', s.sig)]
            q = [s.ren.get(n, n) + (' = 0' if n in init0 else '') for n in vs]
            for z in range(0, len(q), 10): D.append(f'    {CNAME[t]} {", ".join(q[z:z + 10])};')
        if s.fld: D.append('    volatile struct { uint8_t ' + ', '.join(f'{n}[{z}]' for _, n, z in s.fld) + '; } loc __attribute__((aligned(2)));')
        hd = s.sig
        for n, m in s.ren.items(): hd = re.sub(rf'\b{n}\b', m, hd)
        return '\n'.join([hd, '{'] + D + ([''] if D else []) + body + ['}'])
    def locals(s, B):
        """Felder des lokalen Puffers bestimmen: eins je Offset, dessen Adresse gebildet wird."""
        s.fld = []; off = set(); lo = set()
        for e in exprs(B):
            for x in walk(e):
                if x[0] == 'call' and x[1] == 'FRP': off.add(x[2][0][1])
                if x[0] == 'call' and x[1] in ('LOC8', 'LOC16'): lo.add(x[2][0][1])
                if x == ('id', 'fr'): off.add(0)
        if not off and not lo: return
        if lo and (not off or min(lo) < min(off)): off.add(min(lo) & ~1)
        o = sorted(off)
        if o[0] & 1: o = [o[0] - 1] + o
        for a, b in zip(o, o[1:] + [max(s.fsize, o[-1] + 2)]): s.fld.append((a, f'buf{a}' if len(o) > 1 else 'buf', b - a))
    def field(s, k):
        for a, n, z in reversed(s.fld):
            if k >= a: return n, k - a
    def top(s, e): return s.simp(e)
    def setctx(s, B):
        """Zuweisungen: rechte Seite in der Breite des Ziels vereinfachen."""
        out = []
        for x in B:
            if x[0] == 'set':
                w = int(s.ty(x[1])[1:]); r = s.simp(x[2], w if w < 32 else None)
                out.append(('set', x[1], r))
            else: out.append(kids(x, s.setctx))
        return out
    def unread(s, B):
        """Zuweisungen an nie gelesene Lokale auf ihre Wirkung reduzieren."""
        rd = set()
        def scan(L):
            for x in L:
                es = [x[2]] + ([] if x[1][0] == 'id' else [x[1]]) if x[0] == 'set' else [q for q in x[1:] if isinstance(q, tuple)]
                for e in es: rd.update(z[1] for z in walk(e) if z[0] == 'id')
                for q in x[1:]:
                    if isinstance(q, list) and x[0] != 'switch': scan(q)
        scan(B)
        def go(L):
            out = []
            for x in L:
                x = kids(x, go)
                if x[0] == 'set' and x[1][0] == 'id' and re.match(r'v\d+$', x[1][1]) and x[1][1] not in rd:
                    e = x[2]
                    while e[0] == 'cast': e = e[2]
                    if effect(e): out.append(('ex', e if e[0] == 'call' and e[1] not in PURE else ('cast', 'void', e)))
                    continue
                out.append(x)
            return out
        return go(B)
    def jumpidx(s, B):
        """t = (uint32_t)x; v = t; if (U32(v, t >> 16) <= N) { switch (v) ..  ->  if ((uint16_t)x <= N) { switch (x) .."""
        def go(L):
            out = []; i = 0
            while i < len(L):
                x = L[i]
                for k in (3, 4, 5):
                    if i + k > len(L) or L[i + k - 1][0] != 'if': continue
                    w = L[i:i + k - 1]; y = L[i + k - 1]
                    if not all(z[0] == 'set' and z[1][0] == 'id' for z in w) or y[3] or not y[2] or y[2][0][0] != 'switch' or y[1][0] != 'bin' or y[1][1] != '<=': continue
                    env = {}
                    f = lambda e: emap(lambda z: env.get(z[1], z) if z[0] == 'id' else z, e)
                    for z in w: env[z[1][1]] = f(z[2])
                    a = f(y[1][2]); sel = y[2][0][1]
                    if a[0] != 'call' or a[1] != 'U32' or sel[0] != 'id' or sel[1] not in env: continue
                    def core(e):
                        while e[0] == 'cast' or e[0] == 'bin' and e[1] == '*' and e[3][0] == 'n' and e[3][1] == 1: e = e[2]
                        return e
                    c = core(a[2][0]); off = 0
                    if c[0] == 'bin' and c[1] == '+' and c[2][0] == 'n' and c[2][1] >> 16 == 0xffff: off = 0x100000000 - c[2][1]; c = core(c[3])
                    if effect(c) or c[0] == 'n': continue
                    names = set(env); used = s.count(B)
                    q = ('cast', 's16', c) if s.ty(c) == 's8' else c
                    n = ('n', y[1][3][1], 16); rng = ('bin', '-', ('cast', 'u16', q), ('n', off, 16)) if off else ('cast', 'u16', q)
                    loc = s.count(list(w) + [('ex', y[1]), ('ex', sel)])         # anderweitig benutzte Zuweisungen behalten
                    for z in w:
                        if used.get(z[1][1], 0) > loc.get(z[1][1], 0): out.append(z)
                    out.append(('if', ('bin', '<=', rng, n), [('switch', ('cast', 'u16', q), [([k + off for k in v] if v else v, l) for v, l in y[2][0][2]])] + y[2][1:], [])); i += k; break
                else:
                    out.append(kids(x, go)); i += 1
            return out
        return go(B)
    def params(s, B, sig):
        """void f(w0) { vN = w0; ... }  ->  Parameter direkt vN nennen."""
        s.sig = sig; c = s.count(B); k = 0
        while k < len(B) and B[k][0] == 'set' and B[k][2][0] == 'id' and re.match(r'[wps]\d$', B[k][2][1]) and B[k][1][0] == 'id':
            v, w = B[k][1][1], B[k][2][1]
            if c.get(w) == 1 and s.vt.get(v) == s.vt.get(w) and re.search(rf'\b{w}\b', s.sig): s.sig = re.sub(rf'\b{w}\b', v, s.sig); B = B[:k] + B[k + 1:]; s.par.append(v) if hasattr(s, 'par') else None
            else: k += 1
        return B
    def names(s, B):
        ps = re.findall(r'uint\d+_t (\w+)', s.sig); i = 0
        for n in ps[(1 if s.sig.startswith('uint') else 0):] if False else re.findall(r'\(.*\)', s.sig)[0].count('_t ') and re.findall(r'uint\d+_t (\w+)', s.sig[s.sig.index('('):]) or []:
            if re.match(r'[vwps]\d', n): s.ren[n] = f'arg{i}'
            i += 1
        lv = []
        def go(L, d):
            for x in L:
                if x[0] == 'for':
                    n = x[1][1][1]
                    if n not in s.ren: lv.append((n, d))
                    go(x[4], d + 1)
                else:
                    for q in x[1:]:
                        if isinstance(q, list) and x[0] not in ('switch', 'cases'): go(q, d)
                    if x[0] == 'cases':
                        for _, b in x[2]: go(b, d)
        go(B, 0)
        for n, d in lv:
            if n not in s.ren:
                for m in 'ijkmn':
                    if m not in s.ren.values(): s.ren[n] = m; break
    def sw(s, B):
        """switch mit Sprungtabelle: exklusive, zusammenhaengende Zielbloecke in die Faelle ziehen."""
        def go(L):
            out = []; i = 0
            while i < len(L):
                x = L[i]
                if x[0] != 'switch': out.append(kids(x, go)); i += 1; continue
                rest = L[i + 1:]
                if rest and rest[0] == ('ex', ('call', 'unreachable', ())): rest = rest[1:]
                lab = {l for _, l in x[2]}; ref = s.labels(B)
                pos = [k for k, y in enumerate(rest) if y[0] == 'lab' and y[1] in lab]
                if not pos or pos[0] != 0: out.append(x); out += [kids(y, go) for y in rest]; return out
                # Letztes Ziel ist gemeinsamer Ausgang, wenn auch andere Stellen dorthin springen
                if len(pos) > 1 and ref.get(rest[pos[-1]][1], 0) > sum(1 for _, q in x[2] if q == rest[pos[-1]][1]): endpos = pos.pop()
                else: endpos = None
                # Abschnitte
                seg = {}; ok = True; endl = None; order = []
                for a, k in enumerate(pos):
                    j = k + 1
                    e = pos[a + 1] if a + 1 < len(pos) else len(rest) if endpos is None else endpos
                    b = rest[k + 1:e]
                    if a + 1 == len(pos):                # letzter Abschnitt endet am gemeinsamen Ausgang
                        q = next((z for z, y in enumerate(b) if y[0] == 'lab'), len(b)); tail = b[q:] if endpos is None else rest[endpos:]; b = b[:q] if endpos is None else b
                    seg[rest[k][1]] = b; order.append(rest[k][1])
                exitl = tail[0][1] if tail and tail[0][0] == 'lab' else None
                def fix(b):
                    b = [y for y in b]
                    if b and b[-1][0] == 'goto' and b[-1][1] == exitl and exitl: return b[:-1], True
                    return b, s.ends(b)
                cases = []
                for a, l in enumerate(order):
                    n = sum(1 for _, q in x[2] if q == l)
                    if any(y[0] in ('break',) for Q in noloop(seg[l]) for y in Q): ok = False   # break gehoert zur aeusseren Schleife
                    b, done = fix(seg[l])
                    if not done and any(seg[z] for z in order[a + 1:]): b = b + [('raw', '/* fallthrough */')]
                    elif not done and a + 1 < len(order) and any(ref.get(z, 0) > sum(1 for _, q in x[2] if q == z) for z in order[a + 1:]): ok = False
                    if ref.get(l, 0) != n: b = [('lab', l)] + b
                    vs = [v for v, q in x[2] if q == l]; dflt = any(v is None for v in vs); vv = [w for v in vs if v for w in v]
                    cases.append((None if dflt else vv, b))
                missing = [q for _, q in x[2] if q not in seg]
                for v, q in x[2]:
                    if q in missing: cases.append((v, [] if q == exitl else [('goto', q)]))
                if not ok: out.append(x); out += [kids(y, go) for y in rest]; return out
                s.chg = True; cases = [(v, go(b)) for v, b in cases]
                has_brk = False
                out.append(('cases', x[1], cases)); return out + go(tail)
            return out
        return go(B)

def noloop(B):
    """Anweisungslisten ohne die Ruempfe innerer Schleifen."""
    yield B
    for s in B:
        if s[0] == 'if':
            for q in s[2:4]: yield from noloop(q)

def emap2(f, e):
    """wie emap, aber &&/||-Ketten nur an der Wurzel behandeln (Aufrufer)."""
    if e[0] == 'bin' and e[1] in ('&&', '||'): return ('bin', e[1], emap2(f, e[2]), emap2(f, e[3]))
    return emap(f, e)
