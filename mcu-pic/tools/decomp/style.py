"""style.py -- Namen und Kurzformen fuer die Ausgabe von pretty.py."""
import csv, os, re
import pretty
SFR = pretty.SFRS
REG = {0x11: 'REG_STATUS', 0x25: 'REG_VERSION', 0x32: 'REG_NET', 0x38: 'REG_IP', 0x39: 'REG_NETMASK', 0x3a: 'REG_GATEWAY', 0x40: 'REG_REMOTE_COMMAND', 0x45: 'REG_CNE', 0x46: 'REG_DRC_UPDATE',
       0x48: 'REG_DRC', 0x49: 'REG_DRC_LINES', 0x58: 'REG_DEVICE_NAME', 0x5e: 'REG_SSID', 0x66: 'REG_WPA_PASSPHRASE', 0x6b: 'REG_WIFI_ONOFF', 0x6c: 'REG_WPS', 0xce: 'REG_NTP', 0xe1: 'REG_POWER', 0xe2: 'REG_ENABLE', 0xe3: 'REG_ACK', 0xf0: 'REG_SYS_COMMAND', 0xf1: 'REG_CTL_REPLY', 0xf6: 'REG_JB_DSP_CONTROL'}
DRC = {0xb0: 'DRC_NEXT', 0xb1: 'DRC_PREV', 0xb2: 'DRC_STOP', 0xb3: 'DRC_PLAYPAUSE', 0xdf: 'DRC_PLAY', 0xde: 'DRC_PAUSE', 0xe1: 'DRC_RELEASE', 0xe2: 'DRC_ENABLE'}
PAGE = {0: 'PAGE_HOME', 1: 'PAGE_MENU', 2: 'PAGE_NETWORK', 3: 'PAGE_MAX_VOLUME', 4: 'PAGE_WPS', 5: 'PAGE_CLOCK', 6: 'PAGE_CLOCK_1', 7: 'PAGE_CLOCK_2', 8: 'PAGE_CLOCK_3', 9: 'PAGE_CLOCK_4', 0xa: 'PAGE_TIME', 0xb: 'PAGE_NETLINK', 0xc: 'PAGE_WPS_BUTTON',
        0xd: 'PAGE_FACTORY_RESET', 0xe: 'PAGE_LANGUAGE', 0xf: 'PAGE_FW_UPDATE', 0x10: 'PAGE_STANDBY', 0x11: 'PAGE_UPDATE_INFO', 0x12: 'PAGE_UPDATE_RUN', 0x13: 'PAGE_FACTORY_RESET_CONFIRM', 0x14: 'PAGE_VERSION', 0x16: 'PAGE_DPMS', 0x17: 'PAGE_DEVELOP',
        0x19: 'PAGE_PROTECTION', 0x24: 'PAGE_AUTO_STANDBY', 0x25: 'PAGE_NETWORK_CONTROL', 0x27: 'PAGE_WIFI_SHARING', 0x28: 'PAGE_MESSAGE', 0x50: 'PAGE_AUDYSSEY_TEST'}
SRC = {0: 'SRC_IPOD', 5: 'SRC_AUX', 6: 'SRC_AIRPLAY'}
IR = {0x403: 'IR_POWER', 0x404: 'IR_VOLUME_UP', 0x405: 'IR_VOLUME_DOWN', 0x406: 'IR_MUTE', 0x40a: 'IR_PLAYPAUSE', 0x40c: 'IR_NEXT', 0x40d: 'IR_PREV', 0x430: 'IR_SOURCE', 0x441: 'IR_LIGHT'}
PINS = {('LATD', 4): 'MODULE_CS', ('LATF', 3): 'DSP_CS', ('LATF', 2): 'EXTFLASH_CS', ('LATD', 9): 'DSP_RESET', ('LATB', 7): 'AMP_ENABLE', ('PORTC', 14): 'AMP_RESET', ('LATG', 8): 'OLED_RESET', ('LATG', 9): 'OLED_POWER',
        ('LATF', 0): 'MODULE_RESET', ('LATE', 0): 'RAIL_E0', ('LATE', 4): 'RAIL_E4', ('LATE', 2): 'RAIL_E2', ('LATF', 1): 'RAIL_F1', ('LATB', 13): 'RAIL_B13', ('LATE', 6): 'USB_TO_HOST', ('LATB', 11): 'RAIL_B11'}
ENUM = {'g8_36e8': PAGE, 'g8_3a58': SRC, 'g8_36e9': SRC}

def sane(t, n=36):
    t = re.sub(r'cneDeron/', 'KEY_', t); t = re.sub(r'%[-0-9.]*[a-z]', '', t); t = re.sub(r'[^A-Za-z0-9]+', '_', t).strip('_').upper()
    return t[:n].rstrip('_')
class Style:
    def __init__(s, env, cfgdir):
        s.e = env; s.v = {}; s.arr = {}; s.sgn = {}; s.g32 = {}; s.txt = {}; s.wide = {}; s.used = set(); s.usedw = set(); s.desc = {}
        for r in csv.DictReader(open(os.path.join(cfgdir, 'variables.csv'))):
            a = int(r['addr'], 16); k = r['kind']
            if k == 'arr': s.arr[a] = r['name']; s.desc[r['name']] = r['desc']; continue
            w = k[1:]; key = f'g{w}_{a:04x}'; s.v[key] = r['name']; s.desc[r['name']] = r['desc']
            if k[0] == 's': s.sgn[key] = k
            if w == '32': s.g32[f'g16_{a:04x}'] = f'g16_{a + 2:04x}'
        s.ret = {}; s.par = {}
        for a in env.funcs:
            sg = env.sig.get(a)
            if sg:
                r, _, p = sg.partition(':'); n = env.name(a); s.ret[n] = {'b': 'u8', 'w': 'u16', 'l': 'u32'}.get(r, 'u16'); s.par[n] = p
    def text(s, a):
        """Name einer Textkonstante im PSV-Bereich oder None."""
        if a in s.txt: return s.txt[a]
        t = s.e.cstr(a); n = None
        if t == '\r\n': n = 'TXT_CRLF' if 'TXT_CRLF' not in s.txt.values() else f'TXT_CRLF_{a:04X}'
        elif t is not None and len(t) >= 1 and re.search(r'[A-Za-z0-9]', t):
            b = 'TXT_' + (sane(t) or f'{a:04X}'); n = b if b not in s.txt.values() else f'{b}_{a:04X}'
        if n: s.txt[a] = n
        return n
    def wtext(s, a):
        if a in s.wide: return s.wide[a]
        t = ''
        for i in range(24):
            w = s.e.W.get(a + 2 * i, 0) & 0xffff
            if w == 0: break
            if not 32 <= w < 0x250: return None
            t += chr(w)
        if len(t) < 2: return None
        b = 'WTXT_' + (sane(t) or f'{a:04X}'); n = b if b not in s.wide.values() else f'{b}_{a:04X}'; s.wide[a] = n; return n
    def name(s, i, ren):
        if i in ren: return ren[i]
        if re.match(r'g(8|16|32)_', i): s.used.add(i); return s.v.get(i, i)
        return i
    def hexvar(s, l):
        while l[0] == 'cast': l = l[2]
        if l[0] == 'bin' and l[1] == '&' or l[0] == 'call' and l[1] in ('MEM8', 'ROM8', 'LOC8'): return True
        return l[0] == 'id' and (SFR.match(l[1]) or s.v.get(l[1], '').startswith(('g_rx_reg', 'g_rx_v', 'g_rx_d', 'g_ir_', 'g_sys_cmd', 'g_ctl', 'g_buttons', 'g_touch_keys')))
    def casenote(s, e, v): return ''
    def addr(s, pr, e, text=True):
        """Ausdruck in Adressrolle: Feld- und Textnamen einsetzen."""
        if e[0] == 'n':
            a = e[1]
            if a != 0x22ae and 0 <= a - 0x22ae < 12 * 36 and (a - 0x22ae) % 36 == 0: s.used.add('source_names'); n = (a - 0x22ae) // 36; return f'SOURCE_NAME({SRC.get(n, n)})'
            if a == 0x965: s.used.add('sys_cmd'); return 'sys_cmd + 4'
            if a in s.arr: s.used.add(s.arr[a]); return s.arr[a]
            if a >= 0x8000 and text:
                n = s.text(a) or (s.wtext(a) if not a & 1 else None)
                if n: return n
            return None
        if e[0] == 'bin' and e[1] == '+' and e[3] == ('n', 0x22ae, 16) and e[2][0] == 'bin' and e[2][1] == '*' and e[2][3] == ('n', 36, 16): s.used.add('source_names'); return f'SOURCE_NAME({pr.pr(e[2][2])})'
        if e[0] == 'bin' and e[1] == '+':
            for x, y in ((e[2], e[3]), (e[3], e[2])):
                if x[0] == 'n':
                    a = x[1]; n = s.addr(pr, x)
                    if n: return f'{n} + {pr.pr(y, 9)}'
                    for b, nm in s.arr.items():
                        if 0 < a - b < 8 and nm in ('text_buf', 'rx_data', 'u2_packet'): return f'{nm} + {a - b} + {pr.pr(y, 9)}'
        return None
    PTR = {'strlen_': (0,), 'strcmp_': (0, 1), 'strncmp_': (0, 1), 'strcpy_': (0, 1), 'strcat_': (0, 1), 'strncpy_': (0, 1), 'strncat_': (0, 1), 'STR_EQ': (0, 1), 'STR_EQ_N': (0, 1), 'TEXT_AT': (0,), 'memset_': (0,), 'memcpy_': (0, 1),
           'copy_bytes': (0, 1), 'fill_bytes': (0,), 'sprintf_ram': (0, 1), 'uart1_puts': (0,), 'uart1_put_hex': (0,), 'oled_draw_text_ram': (1,), 'oled_draw_text': (1,), 'oled_text_width_ram': (0,), 'oled_text_width': (0,), 'wstrlen': (0,), 'cne_command': (0, 2),
           'reg_write_block': (2,), 'link_send_long': (2,), 'oled_draw_centered': (0,), 'MEM8': (0,), 'MEM16': (0,), 'ROM8': (0,), 'ROM16': (0,), 'oled_draw_ascii': (0, 1), 'touch_read': (), 'str_clear': (0,), 'set_device_name': (0,), 'draw_text_centered': (0,)}
    def call(s, pr, e):
        n, a = e[1], e[2]; o = []
        if n == 'FRP': f, k = pr.field(a[0][1]); return f'ADDR(loc.{f})' + (f' + {k}' if k else '')
        if n == 'LOC8': f, k = pr.field(a[0][1]); return f'loc.{f}[{k}]'
        if n == 'LOC16': f, k = pr.field(a[0][1]); return f'MEM16(ADDR(loc.{f}) + {k})' if k else f'MEM16(ADDR(loc.{f}))'
        if n == 'MEM8':                                        # MEM8(Puffer + i) -> loc.puffer[i]
            q = a[0]; f = None
            if q[0] == 'call' and q[1] == 'FRP': f, i = q, '0'
            elif q[0] == 'bin' and q[1] == '+':
                for x, y in ((q[2], q[3]), (q[3], q[2])):
                    if x[0] == 'call' and x[1] == 'FRP': f, i = x, pr.num(y[1], False, 'dec') if y[0] == 'n' else pr.pr(y)
                    if x[0] == 'bin' and x[1] == '+' and x[3][0] == 'call' and x[3][1] == 'FRP' and f is None: f, i = x[3], f'{pr.pr(x[2])} + {pr.pr(y)}'
            if f:
                w, k = pr.field(f[2][0][1]); return f'loc.{w}[{i}]' if not k else f'loc.{w}[{k} + {i}]'
        if n == 'copy_bytes' and a[1][0] == 'n' and a[1][1] >= 0x8000 and a[2][0] == 'n' and all((s.e.W.get(a[1][1] + k & ~1, 0) >> 8 * (a[1][1] + k & 1)) & 0xff == 0 for k in range(a[2][1])):
            return s.call(pr, ('call', 'fill_bytes', (a[0], ('n', 0, 16), a[2])))
        if n in ('BIT_SET', 'BIT_CLR', 'BIT_TGL') and (a[0][1], a[1][1]) in PINS: return f"{ {'BIT_SET': 'PIN_HIGH', 'BIT_CLR': 'PIN_LOW', 'BIT_TGL': 'PIN_TOGGLE'}[n]}({PINS[a[0][1], a[1][1]]})"
        if n in ('BIT_SET', 'BIT_CLR', 'BIT_TGL'): return f'{n}({a[0][1]}, {a[1][1]})'
        if n == 'SOURCE_IS_SERVER': return 'SOURCE_IS_NETWORK()'
        for i, x in enumerate(a):
            t = None
            if x[0] == 'str': t = pr.pr(x)
            elif i in s.PTR.get(n, ()): t = s.addr(pr, x)
            if x[0] == 'n' and 0x22ae < x[1] < 0x245e and t is None and i <= 2 and (x[1] - 0x22ae) % 36 == 0: t = s.addr(pr, x)
            if x[0] == 'n':
                v = x[1]
                if n in ('reg_write', 'reg_write_block', 'reg_read_req', 'reg_read16', 'cne_write') and i == 0: t = REG.get(v)
                if n == 'link_request_and_dispatch' and i == 1: t = REG.get(v)
                if n == 'reg_write' and i == 1 and a[0] == ('n', 0x48, 16): t = DRC.get(v)
                if n == 'ui_set_page' and i == 0: t = PAGE.get(v)
                if n in ('amp_write', 'amp_write_block', 'amp_write_ack') and i == 0: t = {0x60: 'AMP1', 0x62: 'AMP2'}.get(v)
            if t is None and x[0] == 'id' and re.match(r'S_[0-9A-F]{4}$', x[1]): t = s.addr(pr, ('n', int(x[1][2:], 16), 16)) or f'0x{x[1][2:].lower()}u'
            if t is None and x[0] == 'n' and x[1] < 10000 and (n in ('delay', 'delay_poll', 'volume_set') or i == 2 and n in ('copy_bytes', 'fill_bytes', 'memset_', 'memcpy_', 'strncpy_', 'strncat_', 'strncmp_', 'STR_EQ_N')): t = pr.num(x[1], False, 'dec')
            if t is None and x[0] == 'n' and n in ('delay', 'delay_poll'): t = str(x[1]) + 'u'
            if t is None and x[0] == 'n' and x[1] >= 0x8000 and n not in ('delay', 'delay_poll', 'dsp_command', 'reg_write', 'timer2_open', 'timer3_open', 'timer4_open', 'uart1_open', 'uart2_open', 'i2c1_open', 'i2c2_open', 'uart1_int_config', 'uart2_int_config', 'cn_int_config'): t = s.addr(pr, x)
            o.append(t or pr.pr(x))
        return f'{n}({", ".join(o)})'
    def const(s, l, v):
        """Aufzaehlungsname fuer Vergleich/Zuweisung mit Variable l."""
        if l[0] == 'id' and l[1] in ENUM: return ENUM[l[1]].get(v)
        return None
    def idioms(s, pr, B):
        """Haeufige Anweisungsfolgen zu benannten Makros zusammenfassen."""
        N = ('id', 'g16_3818'); tx = lambda e: e[0] == 'call' and e[1] == 'oled_text_width_ram'
        def strip(e):
            while e[0] == 'cast': e = e[2]
            return e
        def go(L):
            out = []; i = 0
            while i < len(L):
                x = L[i]
                # spi1_put(x); spi1_wait(); (void)SPI1BUF;  ->  link_tx(x);
                if x[0] == 'ex' and x[1][0] == 'call' and x[1][1] == 'spi1_put' and L[i + 1:i + 3] == [('ex', ('call', 'spi1_wait', ())), ('ex', ('cast', 'void', ('id', 'SPI1BUF')))]:
                    out.append(('ex', ('call', 'spi1_send', x[1][2]))); i += 3; continue
                # g_text_x = breite; g_text_x = (128 - g_text_x) / 2; zeichnen
                if x[0] == 'set' and x[1] == N and tx(x[2]) and i + 2 < len(L) and L[i + 1][0] == 'set' and L[i + 1][1] == N and L[i + 2][0] == 'ex':
                    c = x[2][2][0]; h = strip(L[i + 1][2]); d = L[i + 2][1]
                    if h[0] == 'bin' and h[1] == '/' and d[0] == 'call' and d[1] == 'oled_draw_text_ram' and d[2][1] == c and d[2][0] == ('call', 'strlen_', (c,)) and strip(d[2][2]) == N:
                        q = strip(h[2])
                        if q[0] == 'bin' and q[1] == '-' and q[2] == ('n', 0x80, 16) and q[3] == N and h[3][0] in ('n', 'sn', 'cast'):
                            out.append(('ex', ('call', 'draw_text_centered', (c,) + d[2][3:]))); i += 3; continue
                x = pretty.kids(x, go)
                out.append(x); i += 1
            return out
        return go(B)
