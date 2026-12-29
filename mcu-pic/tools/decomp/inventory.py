#!/usr/bin/env python3
"""inventory.py -- Funktionsliste des Originals: Groesse, Aufrufer, SFRs, Strings.
  inventory.py <image.bin> <raw.dis> <symbols.csv>"""
import re, sys
sys.path.insert(0, __file__.rsplit('/', 1)[0])
from stocklib import *
from split import analyse
SFR = {0x200:'I2C1',0x202:'I2C1',0x204:'I2C1',0x206:'I2C1',0x208:'I2C1',0x210:'I2C2',0x212:'I2C2',0x214:'I2C2',0x216:'I2C2',0x218:'I2C2',
 0x220:'U1',0x222:'U1',0x224:'U1',0x226:'U1',0x228:'U1',0x230:'U2',0x232:'U2',0x234:'U2',0x236:'U2',0x238:'U2',0x240:'SPI1',0x242:'SPI1',0x244:'SPI1',0x248:'SPI1',
 0x2c8:'TB',0x2ca:'PB',0x2cc:'LB',0x2d0:'TC',0x2d2:'PC',0x2d4:'LC',0x2d8:'TD',0x2da:'PD',0x2dc:'LD',0x2e0:'TE',0x2e2:'PE',0x2e4:'LE',0x2e8:'TF',0x2ea:'PF',0x2ec:'LF',0x2f0:'TG',0x2f2:'PG',0x2f4:'LG',
 0x742:'OSC',0x744:'OSC',0x748:'OSC',0x760:'NVM',0x100:'T1',0x102:'T1',0x104:'T1',0x106:'T2',0x10c:'T2',0x110:'T2',0x112:'T3',0x114:'T4',0x11e:'T4',0x118:'T5',0x120:'T5',0x34:'PSVPAG',0x32:'TBLPAG'}
def main():
    W, D, S = load_words(sys.argv[1]), load_dis(sys.argv[2]), load_symbols(sys.argv[3])
    for pa, w in W.items(): D.setdefault(pa, (w, 'nop' if w == 0 else None))
    code, funcs = analyse(W, D, S)
    F = sorted(f for f in funcs if f in code)
    import bisect
    own = lambda pa: F[bisect.bisect_right(F, pa) - 1]
    size, callers, sf, st, callee = {f: 0 for f in F}, {}, {}, {}, {}
    def cstr(ea):
        r = ''
        while len(r) < 28:
            pa = 0x8000 + (ea & 0x7fff); c = W.get(pa & ~1, 0) >> (8 * (pa & 1)) & 0xff
            if not 32 <= c < 127 and c not in (10, 13): return r if c == 0 else ''
            r += chr(c); ea += 1
        return r
    for pa, n in code.items():
        f = own(pa); size[f] += n // 2; t = D[pa][1] or ''
        g = target(t)
        if g in funcs and own(g) != f: callers.setdefault(g, []).append(f); callee.setdefault(f, set()).add(g)
        for h in re.findall(r'(?<!#)0x([0-9a-f]+)', t):
            v = int(h, 16) & ~1
            if v in SFR and not t.startswith(('call','bra','goto','rcall')): sf.setdefault(f, set()).add(SFR[v])
        m = re.match(r'mov\.w\s+#0x([0-9a-f]{4}),', t)
        if m and int(m[1], 16) >= 0x8000:
            s = cstr(int(m[1], 16)).strip()
            if len(s) >= 3: st.setdefault(f, []).append(s)
    for f in F:
        print(f"{f:06x} {size[f]:5d} c{len(callers.get(f, [])):<3d} {S[f]['name'] if f in S else '-':20s} {','.join(sorted(sf.get(f, ()))):24s} {' | '.join(st.get(f, [])[:4])!r}")
if __name__ == '__main__': main()
