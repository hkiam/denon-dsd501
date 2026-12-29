#!/usr/bin/env python3
"""gen.py -- Bootstrap: erzeugt config/symbols.csv, src/fw.h und src/<modul>.c.
Ueberschreibt src/ -- nach dem ersten Lauf ist der C-Code die gepflegte Quelle;
Neuaufruf nur mit --force."""
import csv, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from decomp import *
import pretty, style, re
MODS = [(0x5e78,'periph','UART-, I2C-, Timer- und CN-Grundfunktionen'),(0x6180,'netupdate','Abfrage des Update-Servers'),(0x7cde,'board','Takt, Ports, Pin-Zuordnung'),
 (0xfdc4,'bootflag','Boot-Merker im Flash'),(0xfea2,'link_ctrl','Handshake und Zustaende des Modul-Links'),(0x105b4,'ui_update','Zyklische Anzeigeaktualisierung'),
 (0x1601a,'link','SPI-Protokoll zum CX870-Modul'),(0x17124,'nowplaying','Titel-, Status- und WLAN-Listen des Moduls'),(0x17cf2,'system','Boot, Standby, Hauptprogramm'),
 (0x1a90c,'menu','Menues'),(0x1c292,'menu_update','Menues Update, Info, Test'),(0x1e77e,'oled','SSD1305-Anzeige an I2C2'),(0x1f1f0,'ui_views','Bildschirmseiten'),
 (0x21b80,'buttons','Touchfeld und Tasten'),(0x23bee,'amp','AD83586-Verstaerker, Lautstaerke, I2C1, RTC'),(0x24b74,'console','Debug-Konsole UART1 und DSP-Update'),
 (0x25760,'dsp','UART2, ADSP-21489'),(0x26410,'ir','Fernbedienung'),(0x26d86,'source','Quellenwahl, Sleep, Standby'),(0x278ce,'rtc_menu','Uhr und RTC-Einstellung'),
 (0x28172,'extflash','Externes SPI-Flash, Einstellungen'),(0x28914,'timers','Timer, Verzoegerung, SPI1-Grundfunktionen'),(0x28f46,None,'')]
def module(a):
    m = None
    for s, n, d in MODS:
        if a >= s: m = n
    return m
H = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fw_head.h')).read()
def cesc(s): return s.replace('\\', '\\\\').replace('*/', '* /').replace('\r', '\\r').replace('\n', '\\n').replace('\t', '\\t')
def main():
    image, dis, root = sys.argv[1:4]
    if os.path.exists(f'{root}/src/fw.h') and '--force' not in sys.argv: raise SystemExit('src/fw.h existiert (--force)')
    N = {int(r['addr'], 16): r for r in csv.DictReader(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'names.csv')))}
    syms = {a: {'addr': a, 'name': r['name'], 'sig': r.get('sig') or '', 'module': '', 'kind': 'f', 'desc': r['desc']} for a, r in N.items()}
    exclude = {int(x, 16) for x in open(f'{root}/config/keep_asm.txt').read().split() if x[:2] == '0x'} if os.path.exists(f'{root}/config/keep_asm.txt') else set()
    env = Env(image, dis, syms); solve(env); src = {}; keep = []
    for a in N:
        if a not in env.funcs: raise SystemExit(f'names.csv: {a:#x} ist keine Funktion')
    rows = []; st = style.Style(env, f'{root}/config')
    for a in env.F:
        if a < 0x5100: continue
        m = module(a); r = N.get(a, {'name': f'fn_{a:06x}', 'desc': ''}); mod = ''
        size = sum(env.code[p] // 2 or 1 for p in range(a, CONFIG, 2) if p in env.code and p < next((x for x in env.F if x > a), CONFIG))
        if m and size >= 2:
            try:
                if a in exclude: raise Bail('keep_asm.txt')
                if a in env.bail: raise Bail(env.bail[a])
                t = pretty.Pretty(st).run(Gen(env.fn[a]).generate()); src.setdefault(m, []).append((a, r['desc'], t)); mod = m
            except Bail as x: keep.append((a, r['name'], str(x)))
        sg = env.sig[a]; ret, _, ar = (r.get('sig') or sg).partition(':')
        rows.append([f'{a:06x}', r['name'], ret + ':' + ar, mod, 'f', r['desc']])
    os.makedirs(f'{root}/src', exist_ok=True)
    with open(f'{root}/config/symbols.csv', 'w', newline='') as f:
        w = csv.writer(f, lineterminator='\n'); w.writerow('addr,name,sig,module,kind,desc'.split(',')); w.writerows(rows)
    D = {n: d for _, n, d in MODS}
    for m, fs in src.items():
        with open(f'{root}/src/{m}.c', 'w') as f:
            f.write(f'/*\n * {m}.c -- {D[m]}.\n *\n * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit\n * tools/decomp/difftest.py gegen das Original geprueft.\n */\n#include "fw.h"\n')
            for a, d, t in fs: f.write(f'\n/* {a:#08x}{" -- " + d if d else ""} */\n{t}\n')
    alltext = '\n'.join(t for fs in src.values() for _, _, t in fs)
    has = lambda n: re.search(rf'\b{n}\b', alltext)
    open(f'{root}/src/fw.h', 'w').write(H)
    with open(f'{root}/src/regs.h', 'w') as f:
        f.write('/* regs.h -- Register, Kommandos, Seiten und Anschluesse. Belege: re/70. */\n#ifndef DSD501_REGS_H\n#define DSD501_REGS_H\n')
        for ti, d in (('Register des CX870-Moduls (reg_write usw.)', style.REG), ('DRC-Kommandos (Register REG_DRC)', style.DRC), ('Seiten der Anzeige (g_ui_page)', style.PAGE), ('Quellen (g_source); 0..4 7 8 siehe source.c', style.SRC), ('Tastencodes der Fernbedienung', style.IR)):
            f.write(f'\n/* {ti} */\n'); [f.write(f'#define {n:28s} 0x{v:02x}\n') for v, n in sorted(d.items())]
        f.write('\n/* Verstaerker (8-Bit-I2C-Adressen) */\n#define AMP1 0x60\n#define AMP2 0x62\n\n/* Ausgaenge fuer PIN_HIGH/PIN_LOW */\n')
        for (r, b), n in sorted(style.PINS.items(), key=lambda z: z[1]): f.write(f'#define {n:28s} {r}, {b}\n')
        f.write('\n#endif\n')
    with open(f'{root}/src/globals.h', 'w') as f:
        f.write('/* globals.h -- Variablen an ihren Originaladressen.  gN_xxxx: Bedeutung noch nicht belegt.\n * Neue Namen in config/variables.csv nachtragen. */\n#ifndef DSD501_GLOBALS_H\n#define DSD501_GLOBALS_H\n#include <stdint.h>\n\n')
        inv = {n: k for k, n in st.v.items()}; T = {'s8': 'int8_t', 's16': 'int16_t', 's32': 'int32_t'}
        vs = sorted(st.used, key=lambda k: int(k[-4:], 16) if re.match(r'g\d+_', k) else next(a for a, n in st.arr.items() if n == k))
        for k in vs:
            if k in st.arr.values():
                a = next(a for a, n in st.arr.items() if n == k); f.write(f'#define {k:26s} 0x{a:04x}   /* Feld: {st.desc[k]} */\n'); continue
            m = re.match(r'g(\d+)_([0-9a-f]{4})$', k); n = st.v.get(k, k); t = T.get(st.sgn.get(k), f'uint{m[1]}_t')
            f.write(f'#define {n:26s} (*(volatile {t} *)0x{m[2]}u)' + (f'   /* {st.desc[n]} */' if n in st.desc else '') + '\n')
        f.write('\n#endif\n')
    with open(f'{root}/src/texts.h', 'w') as f:
        f.write('/* texts.h -- Texte im Programmspeicher (PSV-Adressen).  TXT_: ASCII, WTXT_: UTF-16 (erster Eintrag der Tabelle) */\n#ifndef DSD501_TEXTS_H\n#define DSD501_TEXTS_H\n\n')
        for a, n in sorted(st.txt.items()):
            if n and has(n): f.write(f'#define {n:40s} 0x{a:04x}u   /* "{cesc(env.cstr(a))}" */\n')
        for a, n in sorted(st.wide.items()):
            if n and has(n): f.write(f'#define {n:40s} 0x{a:04x}u\n')
        f.write('\n#endif\n')
    with open(f'{root}/src/functions.h', 'w') as f:
        f.write('/* functions.h -- Prototypen, nach Modul. */\n#ifndef DSD501_FUNCTIONS_H\n#define DSD501_FUNCTIONS_H\n#include <stdint.h>\n')
        heads = {a: t.split('\n')[0] for fs in src.values() for a, _, t in fs}; last = 0
        for a in env.F:
            if a < 0x5100 or not (a in env.calls or module(a)): continue
            m = module(a) if a in heads else 'C-Runtime bzw. Assembler'
            if m != last: f.write(f'\n/* {m} */\n'); last = m
            f.write((heads.get(a) or proto(env, a)) + ';\n')
        f.write('\n#endif\n')
    print(sum(map(len, src.values())), 'Funktionen in', len(src), 'Modulen;', len(keep), 'bleiben Assembler:'); [print(f'  {a:06x} {n}: {x}') for a, n, x in keep]
main()
