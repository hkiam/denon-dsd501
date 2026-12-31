#!/usr/bin/env python3
"""suche.py -- sucht Ablaeufe, die im Original Code erreichen, den der Doppellauf bisher nicht durchlaeuft.

  suche.py <image.bin> <raw.dis> [-m MINUTEN] [-o funde.json] [--neu] [--eingriff]

Das simulierte Geraet wird aus einem schon erreichten Zustand kopiert und mit zufaelligen Eingaben weitergefuehrt: Tasten, Fernbedienung,
Meldungen und Bloecke des Moduls, Konsole, Update-Server, gestoerte Bausteine.  Erreicht es dabei einen neuen Befehl oder Zweig, kommt
der neue Zustand in die Auswahl.  Am Ende bleiben die wenigsten Ablaeufe, die zusammen alles Gefundene abdecken; doppellauf.py fuehrt
sie als Szenarien fund_000 ... auf beiden Fassungen aus.  Ohne --neu bleiben vorhandene Funde erhalten.

--eingriff: Fuer Code, den echte Eingaben nicht erreichen, werden zusaetzlich Variablen gesetzt: vor jedem fehlenden Block steht ein
Vergleich, die Suche schreibt den passenden Wert in den Speicher.  Diese Ablaeufe kommen getrennt nach eingriffe.json."""

import argparse, ctypes, functools, json, multiprocessing as mp, os, random, re, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import doppellauf as D, szenarien as S
from geraet import *

T = lambda r, *x: r.choice(x)
WARTE = (30, 200, 400, 800, 800, 1500, 1500, 3000, 6000, 12000)
KURZ = {
    0x11: [(0x21, 0), (0x23, 0), (0x24, 0), (0x25, 0), (0x26, 0), (0x99, 0)],
    0x32: [(a, b) for a in (0x30, 0x31, 0x32, 0x33, 0x34) for b in (0x30, 0x31, 0x32)],
    0x51: [(x, 0) for x in (0x20, 0x21, 0x22, 0x27, 0x2A, 0x2F, 0)],
    0x6A: [
        (0, x)
        for x in (0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x30, 0x33, 0x34, 0x35, 0x40, 0x41, 0x42, 0x44, 0x81, 0x82, 0)
    ],
    0x29: [(0x20, 0)] + [(0x21, x) for x in range(0x20, 0x28)] + [(0x22, x) for x in (1, 50, 100)],
    0x37: [(0x30, 0), (0x31, 0), (0, 0)],
    0x52: [(0, 0)],
    0x7A: [(0, 0), (1, 0), (3, 0), (2, 0)],
    0x9B: [(x, 0) for x in range(6)],
    0x9E: [(x, 0) for x in range(6)],
    0xE2: [(1, 0), (0, 0)],
    0xE3: [(x, 0) for x in range(6)],
    0xF7: [(x, 0) for x in range(2, 7)],
}
KONSOLE = [
    "1",
    "2",
    "3",
    "31",
    "32",
    "33",
    "4",
    "5",
    "6",
    "7",
    "dbg_msg_on",
    "dbg_msg_off",
    "unmute",
    "mute",
    "mm",
    "play",
    "pause",
    "go_sleep",
    "reset",
    "checkfirmware",
    "sr",
    "",
    "xyz",
    "x" * 70,
    "ab\x08\x08\x08pause",
]
IRC = list(S.IR.values()) * 3 + list(range(0x400, 0x445))
ZAEHLER = [
    (0x3848, 4),
    (0x3814, 4),
    (0x3802, 4),
    (0x3808, 4),
    (0x3862, 2),
    (0x387C, 2),
    (0x37E8, 2),
    (0x3832, 2),
    (0x382A, 2),
]  # Update-Pruefung, Zeitabgleich, Sleep, Auto-Standby, Menue, Server, Anzeige, Ausschalten, Radiostart
TEXTE = [
    "Titel",
    "Ein sehr langer Text, der in keine Zeile passt und deshalb durchlaufen muss",
    "Künstler äöü ß",
    "Ñandú – “x”",
    "日本語",
    "Ελληνικά Привет",
    "",
    " ",
    "it's",
    "http://example.org/a.mp3",
    "mms://example.org/b",
    "192.000.002.050",
    "000300080000",
]


def xml_status(r):
    x = '<view id="msg">' if r.random() < 0.5 else '<view id="np">'
    for _ in range(r.randrange(1, 5)):
        x += T(
            r,
            f'<text id="line{r.randrange(2)}">'
            + T(r, "Connection Down", "Server Disconnected", "Server Error", "Network problem", "No Device", "Loading")
            + "</text>",
            '<text id="artist"></text>',
            '<text id="artist">Wer</text>',
            '<icon id="repeat">' + T(r, "repeat", "track", "empty", "x") + "</icon>",
            '<icon id="shuffle">' + T(r, "true", "empty", "x") + "</icon>",
            '<text id="bitrate">128 kbps</text>',
            '<value id="buflvl" min="0" max="100">' + T(r, "100", "50", "0") + "</value>",
            '<icon id="play">' + T(r, "play", "pause", "empty", "stop") + "</icon>",
            '<text id="page">x</text>',
        )
    return x + "</view>"


def xml_wlan(r):
    x = "<bss_list>"
    for i in range(r.randrange(1, 4)):
        x += f"<bss><ssid>{T(r, 'Netz', 'Mein WLAN', 'a', 'Ein-recht-langer-Name')}{i}</ssid><quality>{T(r, 5, 55, 100)}</quality><supported>{T(r, 'true', 'true', 'false')}</supported></bss>"
    x += T(r, "</bss_list>", "</bss_list>", "")
    return x


def f0(r):
    c = r.choice(
        list(range(0x74))
        + [0, 3, 3, 3, 6, 6, 6, 0x10, 0x13, 0x16, 0x1E, 0x1F, 0x46, 0x48, 0x48, 0x61, 0x61, 0x62, 0x71, 0x90]
    )
    b = {
        0: [r.randrange(101)],
        3: [r.randrange(12)],
        6: [r.randrange(0x22)],
        0x0A: [r.randrange(12), *b"Name"],
        0x0D: [r.randrange(4), r.randrange(100)],
        0x10: [r.randrange(5)],
        0x13: [r.randrange(11)],
        0x16: [T(r, 0, 1, 15, 90)],
        0x22: [r.randrange(3), r.randrange(100)],
        0x31: [r.randrange(3), r.randrange(24), r.randrange(60)],
        0x32: [r.randrange(25, 52)],
        0x43: [r.randrange(12)],
        0x48: [r.randrange(4), 0, r.randrange(6), 0, r.randrange(6)],
        0x61: [r.randrange(3)],
        0x62: [r.randrange(2)],
        0x71: [0, r.randrange(0x3B), 0, 0x41, 4, 0x16, 0x65, 0xE5],
    }.get(c)
    if c in (0x1B, 0x1E, 0x1F, 0x41, 0x42, 0x46, 0x2D):
        b = T(r, *TEXTE).encode()[:70]
    elif 0x26 <= c <= 0x2C and c != 0x2B:
        b = b"192.000.002.050"
    elif c == 0x2E:
        b = [0x1F, 0x90]
    return bytes([c, *(b if b is not None else [r.randrange(3)])]).hex()


EINGRIFF = []  # [[(Adresse, Bytes, Wert), ...] je fehlendem Block]


def eingriffe(dis, g):
    """Vergleiche, von denen fehlender Code abhaengt: [(Adresse, Bytes, Wert)] je Sprung"""
    d = load_dis(dis)
    er = erreichbar(dis)
    o = []
    L = [p for p in sorted(er) if 0x778C <= p < 0x28F9E]
    pos = {p: i for i, p in enumerate(L)}
    for p in L:
        t = d[p][1]
        z = target(t)
        if not re.match(r"bra\s+(?!0x|w)", t) or z is None:
            continue
        nx = L[pos[p] + 1] if pos[p] + 1 < len(L) else None
        if all(g[x >> 1] & 1 for x in (z, nx) if x):
            continue
        V = []
        K = {0, 1}
        for q in reversed(L[max(0, pos[p] - 7) : pos[p]]):
            y = d[q][1]
            if re.match(r"(bra|call|rcall|return)", y):
                break
            for h in re.findall(r"(#?)0x([0-9a-f]+)", y):
                v = int(h[1], 16)
                if 0x800 <= v < 0x3D32 and not (h[0] and ".b" in y):
                    V.append((v, 1 if any(".b" in d[u][1] for u in L[pos[q] : pos[q] + 2]) else 2))
                elif h[0]:
                    K |= {v, v + 1 & 0xFFFF, v - 1 & 0xFFFF}
        if V:
            o.append([(a, n, k & (255 if n == 1 else 65535)) for a, n in dict(V).items() for k in K])
    return o


def eingabe(r):
    if EINGRIFF and r.random() < 0.4:
        b = r.choice(EINGRIFF)
        a, n, k = r.choice(b)
        return ["ram", a, n, k, T(r, 1, 5, 30, 30, 200, 800, 3000)]
    w = T(r, *WARTE)
    x = r.random()
    if x < 0.02:
        return ["ram", 0x3CD6, 2, 59990, w]  # Betriebszaehler (5 min) kurz vor den Umlauf
    if x < 0.27:
        m = T(r, 1, 2, 2, 2, 4, 8, 8, 16, 32, 64, 0x60, 3, 12, 0x31, 0x22, 0x32)
        return ["t", m, T(r, 150, 150, 150, 150, 1200, 2800, 4200, 7000), w]
    if x < 0.29:
        return ["p", T(r, 150, 150, 3000), w]
    if x < 0.36:
        return ["i", T(r, *IRC), T(r, 1, 1, 1, 6, 12, 24), w]
    if x < 0.50:
        k = T(r, *KURZ)
        return ["m", k, *T(r, *KURZ[k]), w]
    if x < 0.64:
        return ["f0", f0(r), w]
    if x < 0.69:
        return [
            "f1",
            bytes(
                [
                    T(r, 2, 3, 4, 5, 7, 8, 9, 0xA, 0xA, 0xB, 0xB, 0xC, 0xC, 0xE, 0xF, 0x10, 0x11, 0x12, 0x16),
                    T(r, 0, 1, 1, 2, 3, 4),
                    T(r, 0, 20, 99),
                ]
            ).hex(),
            w,
        ]
    if x < 0.75:
        return [
            "b",
            0x40,
            bytes([T(r, 1, 3, 4, 2), T(r, 1, 1, 1, 3, 5), T(r, 1, 1, 0), T(r, 0, 1, 3, 3, 6, 40, 100, 240)]).decode(
                "latin1"
            ),
            w,
        ]
    if x < 0.81:
        return ["b", 0x47, xml_status(r), w]
    if x < 0.83:
        return ["b", 0x69, xml_wlan(r), w]
    if x < 0.85:
        k = T(r, 0x25, 0x26, 0x33, 0x38, 0x3E, 0x3F, 0x5E, 0x6C, 0xCF, 0x45)
        return [
            "b",
            k,
            "0123456789" if k == 0xCF else T(r, *TEXTE[:4], "1.503", "12345670").encode().decode("latin1")[:40],
            w,
        ]
    if x < 0.90:
        return ["k", T(r, *KONSOLE), w]
    if x < 0.93:
        return ["pin", *T(r, ("B", 8), ("B", 8), ("B", 12), ("E", 3), ("D", 11), ("B", 6), ("E", 7)), r.randrange(2), w]
    if x < 0.96:
        return ["srv", r.randrange(8), T(r, 0, 0, 0, r.randrange(20)), T(r, 1, 3, 5), w]
    if x < 0.97:
        return T(
            r,
            ["nak", r.randrange(16), w],
            ["dsp", r.randrange(2), w],
            [
                "roh",
                T(
                    r,
                    "05010203",
                    "01270127012701",
                    "012727272727",
                    "0327012702ff",
                    "03470300272727012701",
                    "ffffff0132323200",
                ),
                w,
            ],
        )
    if x < 0.99:
        a, n = T(r, *ZAEHLER)
        return ["ram", a, n, T(r, 1, 100, 400), w]
    return ["w", T(r, 20000, 45000)]


def menueweg(r):
    """Menue oeffnen und mehrere Ebenen hineingehen"""
    o = [["t", 1, 2800, 2600]]
    for _ in range(r.randrange(1, 5)):
        o += [["t", T(r, 8, 8, 8, 4), 150, 250]] * r.randrange(0, 8) + [["t", 2, 150, T(r, 400, 1200, 3000)]]
        if r.random() < 0.3:
            o.append(eingabe(r))
        if r.random() < 0.15:
            o.append(["t", 1, 150, 800])
    return o


def anfang(r, *_):
    """Zustand beim Einschalten"""
    k = {}
    c = {}
    if r.random() < 0.6:
        for n, v in (
            ("Language", range(10)),
            ("Source", range(10)),
            ("Contrast", (0, 32, 112, 255)),
            ("StarVolume", (0, 25, 100)),
            ("AutoAdjust", (0, 1)),
            ("TimeZone", range(25)),
            ("SummerTime", (0, 1)),
            ("LanguageSetup", (0, 1, 2)),
            ("ClockSetup", (0, 1, 2)),
            ("NetworkSetup", (0, 1, 2)),
            ("AutoStandby", (0, 1, 2)),
            ("HostVersion", (508, 510)),
            ("Shell", ("TELNET", "")),
            ("Country", "0123456777"),
            ("MaxVol", (0, 60, 99, 120)),
            ("CurrentVolume", (0, 30, 99)),
            ("DeviceName", ("x", "Denon Cocoon")),
        ):
            if r.random() < 0.35:
                c[n] = str(r.choice(list(v)))
    if c:
        k["cne"] = c
    if r.random() < 0.5:
        k["pins"] = [
            [p, b, r.randrange(2)] for p, b in (("B", 3), ("B", 4), ("B", 5), ("B", 8), ("B", 12)) if r.random() < 0.5
        ]
    if r.random() < 0.25:
        k["tasten"] = T(r, 1, 2, 4, 6, 8, 12, 16, 32, 64, 0x60, 3)
    if r.random() < 0.06:
        k["nak"] = r.randrange(16)
    if r.random() < 0.05:
        k["dsp_tot"] = 1
    if r.random() < 0.1:
        k["flash"] = [[0, 0]]
    if r.random() < 0.05:
        k["stumm"] = 1
    if r.random() < 0.3:
        k["server"] = [r.randrange(8), T(r, 0, 0, r.randrange(20)), T(r, 1, 3)]
    return k


class Ohne(random.Random):
    def random(s):
        return 0.0  # Eingaben nicht verschieben: Ablauf muss sich wiederholen lassen


def neuer(start):
    L = D.Lauf(D._P[0], 0, S._start(start))
    L.r = Ohne(0)
    L.still = True
    return L


def kopie(L):
    n = L.kopie()
    n.r = Ohne(0)
    return n


def arbeiter(nr, saat, ende, G, Q, alt):
    r = random.Random(saat * 1000 + nr)
    g = ctypes.addressof(G)
    pool = []
    n = 0

    def anlegen():
        if alt and r.random() < 0.7:  # bei einem vorhandenen Fund weitermachen
            k, o = r.choice(alt)
            L = neuer(k)
            o = o[: r.randrange(1, len(o) + 1)]
            for x in o:
                if not L.fail and not L.boot:
                    S.schritt(L, x)
            if L.fail or L.boot:
                L.d.close()
            else:
                pool.append([L, k, o, 0])
            return
        k = {} if not pool and nr % 3 == 0 else anfang(r)
        o = [["an", 1500]] if r.random() < 0.9 else [["w", 400], ["p", 150, 1000]]
        L = neuer(k)
        for x in o:
            S.schritt(L, x)
        if L.d.L.dev_neu(L.d.d, g, 1):
            Q.put((k, o))
        pool.append([L, k, o, 0])

    while not pool:
        anlegen()
    while time.time() < ende:
        if len(pool) < 6 or r.random() < 0.01:
            anlegen()
            continue
        e = r.choice(pool[-6:]) if r.random() < 0.5 else min(r.sample(pool, min(4, len(pool))), key=lambda e: e[3])
        e[3] += 1
        L = kopie(e[0])
        o = list(e[2])
        n += 1
        for x in menueweg(r) if r.random() < 0.25 else [eingabe(r) for _ in range(T(r, 1, 1, 2, 3, 5))]:
            S.schritt(L, x)
            o.append(x)
            L.d.L.dev_nolog(L.d.d)
            if L.fail or L.boot:
                break
        tot = L.fail or L.boot
        if L.d.L.dev_neu(L.d.d, g, 1):
            Q.put((e[1], o))
            behalten = not tot
        else:
            behalten = not tot and r.random() < 0.03 and len(o) < 60
        if behalten:
            pool.append([L, e[1], o, 0])
        else:
            L.d.close()
        if len(pool) > 70:
            i = max(range(len(pool) - 10), key=lambda i: pool[i][3])
            pool.pop(i)[0].d.close()
    Q.put(n)


def nachlauf(e):
    """Fund ab Reset wiederholen; liefert die erreichten Befehle und Zweige"""
    L = neuer(e[0])
    for x in e[1]:
        if L.fail or L.boot:
            break
        S.schritt(L, x)
    G = (ctypes.c_uint8 * WORDS)()
    L.d.L.dev_neu(L.d.d, ctypes.addressof(G), 1)
    f = L.fail
    L.d.close()
    return bytes(G), f


def szenario(n):
    L = D.lauf(D._P[0], n, 0)
    G = (ctypes.c_uint8 * WORDS)()
    L.d.L.dev_neu(L.d.d, ctypes.addressof(G), 1)
    L.d.close()
    return bytes(G)


bits = lambda b: int.from_bytes(b, "little")


def kuerzen(a):
    """Schritte weglassen, die fuer das Neue nicht noetig sind"""
    e, ziel = a
    k, o = e
    ziel = bits(ziel)
    gr = max(1, len(o) // 4)
    while gr:
        i = 1
        while i < len(o):
            p = o[:i] + o[i + gr :]
            if ziel & ~bits(nachlauf((k, p))[0]):
                i += gr
            else:
                o = p
        gr //= 2
    return (k, o), nachlauf((k, o))[0]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("sdis")
    ap.add_argument("-m", type=float, default=10)
    ap.add_argument("-o", default=S.FUNDE)
    ap.add_argument("-s", type=int, default=1)
    ap.add_argument("--neu", action="store_true")
    ap.add_argument("--eingriff", action="store_true")
    a = ap.parse_args()
    if a.eingriff and a.o == S.FUNDE:
        a.o = S.EINGRIFFE
    D._P = [Prog(a.sdis, load_words(a.image))]
    D._V = 0
    lib()
    N = os.cpu_count()
    alt = [] if a.neu or not os.path.exists(a.o) else [json.loads(l) for l in open(a.o) if l.strip()]
    fest = [
        n for n in S.SZ if not n.startswith(("zufall", "eingriff_") if a.eingriff else ("fund_", "zufall", "eingriff_"))
    ]
    ctx = mp.get_context("fork")
    with ctx.Pool(N) as P:
        basis = 0
        basis = functools.reduce(lambda x, y: x | bits(y), P.map(szenario, fest, 1), 0)
    F = [(e["start"], e["schritte"]) for e in alt]
    if F:
        with ctx.Pool(N) as P:
            basis2 = functools.reduce(lambda x, y: x | bits(y[0]), P.imap(nachlauf, F, 1), basis)
    else:
        basis2 = basis
    G = ctx.RawArray(ctypes.c_uint8, WORDS)
    ctypes.memmove(G, basis2.to_bytes(WORDS, "little"), WORDS)
    z = lambda b: basis_text(b, a.sdis)
    EINGRIFF.extend(eingriffe(a.sdis, basis2.to_bytes(WORDS, "little")) if a.eingriff else [])
    print(
        "Ohne Eingriff:" if a.eingriff else "Szenarien von Hand:",
        z(basis),
        "- mit vorhandenen Funden:",
        z(basis2),
        flush=True,
    )
    Q = ctx.Queue()
    alt_ = list(F)
    t0 = time.time()
    W = [ctx.Process(target=arbeiter, args=(i, a.s, t0 + 60 * a.m, G, Q, alt_)) for i in range(N)]
    [w.start() for w in W]
    fertig = 0
    n = 0
    letzte = t0
    while fertig < N:
        try:
            x = Q.get(timeout=5)
        except Exception:
            if not any(w.is_alive() for w in W) and Q.empty():
                break
            continue
        if isinstance(x, int):
            fertig += 1
            n += x
            continue
        F.append(x)
        if time.time() - letzte > 60:
            letzte = time.time()
            print(f"{(letzte - t0) / 60:5.1f} min  {len(F)} Funde  {z(bits(bytes(G)))}", flush=True)
    print(f"{n} Versuche, {len(F)} Funde, {z(bits(bytes(G)))}", flush=True)
    with ctx.Pool(N) as P:
        B = [bits(b) & ~basis for b, _ in P.imap(nachlauf, F, 1)]
        rest = functools.reduce(lambda x, y: x | y, B, 0)
        wahl = []
        menge = lambda b: {i for i, c in enumerate(reversed(bin(b)[2:])) if c == "1"}
        M = [menge(b) for b in B]
        offen = menge(rest)
        zahl = [len(m) for m in M]
        while offen:  # jeweils der Ablauf, der je Schritt am meisten Neues bringt
            i = max(range(len(M)), key=lambda i: zahl[i] / (3 + len(F[i][1])))
            g = M[i] & offen
            wahl.append((F[i], sum(1 << x for x in g).to_bytes(WORDS, "little")))
            offen -= g
            zahl = [len(m & offen) for m in M]
        E = P.map(kuerzen, wahl, 1)
        alle = basis
        with open(a.o + ".neu", "w") as f:
            for (k, o), b in E:
                alle |= bits(b)
                f.write(json.dumps(dict(start=k, schritte=o), ensure_ascii=False, separators=(",", ":")) + "\n")
        os.replace(a.o + ".neu", a.o)
    print(
        f"{len(E)} Ablaeufe mit {sum(len(o) for (k, o), _ in E)} Schritten gespeichert, zusammen mit den Szenarien {z(alle)}"
    )


def erreichbar(dis):
    """Befehle, zu denen vom Reset, von den Interrupts oder ueber eine irgendwo gebildete Adresse ein Weg fuehrt"""
    d = load_dis(dis)
    st = [0x5000, *range(0x5010, 0x50F8, 4)]
    da = set()
    while st:
        p = st.pop()
        while p in d and p not in da and d[p][1]:
            da.add(p)
            t = d[p][1].strip()
            x = target(t)
            st += [x] if x else []
            if re.match(r"(bts|cps)", t):
                st.append(p + 2 + (4 if re.match(r"(call|goto)\s+0x", (d.get(p + 2, (0, ""))[1] or "")) else 2))
            if re.match(r"bra\s+w", t):
                q = p + 2
                while re.match(r"(bra|goto)\s+0x", d.get(q, (0, ""))[1] or ""):
                    st.append(q)
                    q += 2
            if is_end(t):
                break
            p += 4 if re.match(r"(call|goto)\s+0x", t) else 2
    return da


_code = None


def basis_text(b, dis):
    global _code
    if not _code:
        e = erreichbar(dis)
        _code = [
            p
            for p, (w, t) in load_dis(dis).items()
            if p in e and t and 0x778C <= p < 0x28F9E and t.split()[0] not in ("nop", "nopr")
        ]
    b = b.to_bytes(WORDS, "little")
    return f"{sum(b[p >> 1] & 1 for p in _code) / len(_code):.1%} der erreichbaren Befehle, {sum((b[p >> 1] >> 1 & 1) + (b[p >> 1] >> 2 & 1) for p in _code)} Zweige"


if __name__ == "__main__":
    main()
