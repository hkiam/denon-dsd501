"""presets.py -- strukturierte Testeingaben fuer Funktionen, die mit Zufallsdaten
kaum erreichbar sind.  Auswahl in symbols.csv ueber die Signaturoption `preset=`.
Jede Funktion bekommt (random, init, regs) und veraendert init/regs."""

VIEW = [
    't id="line0">Network problem</text>',
    't id="line0">Connection Down</text>',
    't id="line0">Server Disconnected</text>',
    't id="line0">Server Error</text>',
    't id="line0">No Device</text>',
    't id="line0">abc</text>',
    'id="artist"><',
    'id="artist">Miles Davis</',
    'id="album_"><',
    'id="album">Kind of Blue</',
    'id="title">So What</',
    'id="track">x</',
    'id="bufxxxxxxxxxxxxxxxxxxxxx">100</',
    'id="bufxxxxxxxxxxxxxxxxxxxxx">42</',
    'n id="play">play</',
    'n id="play">pause</',
    'n id="play">empty</',
    'n id="play">other</',
    "</",
    "<",
    'id="',
]


def view(r, init, regs):
    b = 0x3E00
    t = "\0\0\0\0" + (r.choice(['<view id="msg">', '<view id="msg">', '<view id="play">', ""]))
    for _ in range(r.randint(1, 5)):
        t += r.choice(VIEW)
    t = t[:0x180]
    for i in range(0x1B0):
        init[b + i] = 0
    for i, c in enumerate(t):
        init[b + i] = ord(c)
    regs[0] = b
    regs[1] = len(t)


def dsp_packet(r, init, regs):
    """UART2-Paket: 4 Byte Nummer, ?, Laenge bei +5/+6, Nutzdaten, 16-Bit-Summe, Ende."""
    b = 0x27BB
    t = r.choice([0, 0, 1, 2, 3, 4])
    n = r.choice([0xB, 0xC, 0x10, 0x20, 0x40, 0x410])
    for i in range(0x20):
        init[b + i] = r.choice([0, 0, 1, 2, 3, 5, r.randrange(256)])
    if n == 0x410:
        n = r.choice([0x410, 0x40F])
    q = r.choice([0, 1, 2, 0xA, 0xB, 0x13, 0x3E0, 0x25C, 0x3DF, r.randrange(0x400)])
    init[b], init[b + 1], init[b + 2], init[b + 3] = q & 255, q >> 8, 0, 0
    init[b + 4] = t
    init[0x3C82] = r.choice([1, 2, 5, 0, 3])
    init[b + 5], init[b + 6] = n & 255, n >> 8
    s = sum(init[b + i] for i in range(n - 3)) + (0 if r.random() < 0.85 else 1)
    init[b + n - 3], init[b + n - 2] = s & 255, s >> 8 & 255
