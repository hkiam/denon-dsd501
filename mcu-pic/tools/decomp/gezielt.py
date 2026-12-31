#!/usr/bin/env python3
"""gezielt.py -- Auswerter und Empfaenger mit gezielt aufgebauten Eingaben: Original gegen Nachbau.

  gezielt.py <image.bin> <raw.dis> <neu.dis> <neu_conv.bin> <symbols.csv> [-n LAEUFE] [--probe] [funktion ...]

Beide Fassungen werden im Geraetesimulator aus demselben Speicherzustand (nach dem Einschalten) direkt aufgerufen, mitsamt allen
Unterfunktionen; Zufall steckt nur dort, wo die Funktion hinsieht.  Verglichen werden gesendete Bytes, Konsole, Ausgaenge und Speicher.
--probe misst die Pruefung selbst: jeder Vergleich, jede Konstante und jeder Schreibzugriff der neuen Funktion wird einmal verfaelscht."""

import argparse, multiprocessing as mp, os, random, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import doppellauf as D
from geraet import *
from stocklib import load_symbols, load_labels, target

T = lambda r, *x: r.choice(x)
PUF = 0x194E  # Empfangspuffer: ab hier steht der Blockinhalt


def text(d, t, bei=PUF):
    b = t.encode("latin1")[:290]
    for i in range(300):
        d.m[bei + i] = b[i] if i < len(b) else 0
    return len(b)


def wort(d, a, v):
    d.m[a] = v & 255
    d.m[a + 1] = v >> 8 & 255


# -- je Funktion: Zustand herstellen, liefert Liste der Aufrufe [(W0, W1, Text)], die nacheinander laufen
def wlan(r, d):
    d.m[0x3729] = T(r, 0, 0, 0, 1, 5, 9)
    d.m[G["g_menu_wps_item"]] = 3
    x = ""
    for a, v in (
        (0x18EC, (0, 0, 0, 1, 2, 3, 255)),
        (0x190B, (0, 0, 0, 1)),
        (0x193E, (0, 0, 0, 1, 2)),
        (0x36FA, (0, 1)),
        (0x210E, (0, 7)),
    ):
        d.m[a] = r.choice(v)
    for i in range(33):
        d.m[0x20DC + i] = r.randrange(256) if i < 32 else 0
    for _ in range(r.randrange(1, 5)):
        ssid = "".join(r.choice("abcXYZ019 _-.\x20\x1f!~\xe4") for _ in range(r.choice([0, 1, 2, 8, 20, 28])))
        x += (
            T(r, "<bss>", "<bss>", "<bss_list>", "", "\r\n")
            + f"<ssid>{ssid}</ssid>" * r.choice([1, 1, 1, 0])
            + f"<{T(r, 'quality', 'quality', 'qualitx', 'quality2', 'qual')}>{T(r, '', '0', '7', '42', '99', '100', '1234', ' 5 ', 'x', '#9')}</quality>"
            + f"<{T(r, 'supported', 'supported', 'supporte', 'suppo', 'supp', 'supq', 'security')}>{T(r, 'true', 'true', 'true', 'false', 'tru', 'truee', 'TRUE', ' true ', '')}</supported>"
            + T(r, "</bss>", "</bss>", "")
        )
    x += T(r, "</bss_list>", "</bss_list>", "</bss_", "</bss", "</bsx>", "</bss>", "")
    return stuecke(r, x)


def stuecke(r, x):
    n = r.choice([290, 290, 100, 40, 7])
    return [(PUF, None, x[i : i + n]) for i in range(0, len(x), n)] or [(PUF, None, "")]


def status(r, d):
    import suche

    zustand(
        r,
        d,
        (G["g_source"], range(10)),
        (G["g_ui_page"], (0, 0x11, 0x12)),
        (G["g_net_link_a"], (0, 1)),
        (G["g_net_link_b"], (0, 1)),
        (G["g_ipod_docked"], (0, 1, 2)),
        (G["g8_37e7"], (0, 1)),
        (G["g_play_state"], (0, 1, 2)),
        (G["g_stream_running"], (0, 1)),
        (G["g_buffering"], (0, 1)),
        (G["g8_0a75"], (0, 1)),
        (G["g16_1dd0"], (0, 65)),
        (G["g16_20d0"], (0, 65)),
        (G["g_scroll_pos"], (0, 9)),
        (0x3710, (0, 1)),
        (0x3711, (0, 1)),
        (G["g16_3ab6"], (0, 7)),
        (G["g_anim_frame"], (0, 3)),
        (G["g8_3812"], (0, 1)),
        (G["g_display_text_shown"], (0, 1)),
        (G["g_connection_lost"], (0, 1)),
        (G["g_update_error"], (0, 1)),
    )
    for i in range(24):
        d.m[0x1AC8 + i] = 66 if i < 20 else 0
    x = suche.xml_status(r)
    if r.random() < 0.5:  # Zeichen vertauschen, streichen, verdoppeln
        i = r.randrange(len(x))
        x = x[:i] + T(r, "", x[i] * 2, "<", "/", "0", "x") + x[i + 1 :]
    q = lambda m, n: any(
        len(t.split("</")[0]) > n for t in re.split(m, x)[1:]
    )  # laengere Texte sprengen im Original den Stack (V3)
    return status(r, d) if q(r'id="buf.{23}', 3) or q(r'n id="p.{5}', 17) else [(PUF - 4, None, x)]


def updxml(r, d):
    x = ""
    k = [
        "id",
        "name",
        "version",
        "firmware_url",
        "checksum",
        "head_addr",
        "start_addr",
        "end_addr",
        "check_addr",
        "error_code",
        "extra",
        "i",
        "ids",
    ]
    for n in r.sample(k, r.randrange(1, 7)):
        x += (
            T(r, f"<{n}>", f"<{n}>", f"<{n}/>", f"<?{n}?>", f"<{n}")
            + T(r, "abc", "1.23", "", "a/b", "a?b", "0", "http://a.b/c?d=e/f")
            + T(r, f"</{n}>", f"</{n}>", "</", "")
        )
    x = (
        T(r, '<?xml version="1.0"?>', "")
        + "<update_list>"
        + x
        + T(r, "</update_list>", "</update_list>", "</update_lis>", "")
    )
    for a in range(0x2FBC, 0x3129):
        d.m[a] = r.choice([0, 0x55])
    d.m[G["g_update_state"]] = T(r, 6, 6, 6, 3, 7)
    d.m[G["g8_3bcc"]] = T(r, 0, 60, 47, 63)
    zustand(r, d, (G["g_xml_state"], range(5)))
    wort(d, G["g16_3bce"], T(r, 0, 0, 3))
    wort(d, G["g_xml_field"], T(r, 0, 0x2FCB, 0x3229))
    wort(d, G["g_xml_field_len"], T(r, 0, 4))
    return stuecke(r, x)


def empfang(r, d):
    B = [0, 1, 2, 0x27, 0x27, 0xFF, 0xFF, 0xFE, 0x28, 0x26]
    w = lambda: bytes([r.choice(B) if r.random() < 0.5 else r.randrange(256)])
    t = r.random()
    vor = bytes([0xFF] * r.choice([0, 0, 1, 5, 200])) + (w() if r.random() < 0.2 else b"")
    if t < 0.45:
        f = b"\x01" + stuff(w() + w() + w())
    elif t < 0.9:
        n = r.choice([0, 1, 2, 3, 20, 39, 60, 254, 255, 256, 257, 280])
        hi = r.choice([0xFF, 0x27]) if r.random() < 0.06 else n >> 8
        f = b"\x03" + stuff(w() + bytes([n & 255, hi]) + b"".join(w() for _ in range(n)))
    elif t < 0.95:
        f = b""  # Zeitueberschreitung
    else:
        f = bytes(r.randrange(256) for _ in range(r.randrange(1, 12)))
    if r.random() < 0.15:
        f = f[: r.randrange(len(f) + 1)]
    if r.random() < 0.1:
        f = f.replace(b"\x27\x01", b"\x27\x02")
    d.queue(vor + f)
    wort(d, 0x3844, T(r, 0, 0, 1, 0xFFFF))
    d.m[G["g_module_ready"]] = T(r, 0, 1)
    d.m[G["g_link_flags"]] = r.randrange(256)
    return [(0, 0, None)]


def zustand(r, d, *fest):
    for a, v in fest:
        d.m[a] = r.choice(list(v))


def anzeige(r, d):
    z = lambda n, *v: d.m.__setitem__(G[n], r.choice(v) & 255)
    z("g_source", *range(9), *range(9), 9, 80, 81)
    z("g_volume", 0, 1, 30, 98, 99, 255)
    z("g_volume_max", 0, 1, 60, 99, 98)
    z("g_net_link_a", 0, 1)
    z("g_net_link_b", 0, 1)
    z("g8_093b", 0, 1, 2)
    z("g_contrast", 0, 32, 112, 255, 1, 33)
    z("g_language", *range(12))
    z("g_start_volume", 0, 25, 98, 99, 100, 255)
    z("g_model_flags", *range(8), 0xFF)
    z("g_play_state", 0, 1, 2, 3)
    z("g8_383e", 0, 0, 1)
    z("g8_383d", 0, 1)
    z("g_ui_page", 0, 1, 16)
    z("g8_0a69", 0, 1, 2)
    z("g8_0a6a", 0, 1)
    z("g_ipod_docked", 0, 1, 2, 3)
    z("g8_0a75", 0, 1, 2)
    z("g_amp_mute_flag", 0, 1)
    z("g_auto_adjust", 0, 1, 2)
    z("g_rtc_hour", *range(24))
    z("g_rtc_minute", *range(60))
    z("g_summer_time", 0, 1, 2)
    z("g_time_zone", *range(25))
    z("g8_384e", 0, 1)
    z("g_network_control", 0, 1, 2)
    z("g_auto_standby", 0, 1)
    z("g_clock_setup", 0, 1, 2)
    z("g_language_setup", 0, 1, 2)
    wort(d, 0x37FC, T(r, 0, 1, 15, 256))
    v = T(r, 0, 1, 11999, 12000, 12001, 180000, 65536, 1080000)
    wort(d, 0x3802, v)
    wort(d, 0x3804, v >> 16)
    for i in range(20):
        d.m[0x1AC8 + i] = r.randrange(32, 127) if i < r.choice([0, 3, 9, 15]) else 0
    for q in range(9):  # Namen der Quellen
        n = r.randrange(0, 16)
        for i in range(17):
            d.m[G["source_names"] + 17 * q + i] = 65 + r.randrange(26) if i < n else 0
    n = r.choice([0, 1, 12, 30])
    for i in range(n + 1):
        d.m[G["friendly_name"] + i] = 97 + i % 26 if i < n else 0
    d.pin("B", 8, r.randrange(2))
    w = r.random()
    if w < 0.5:
        return [
            (
                T(r, 4, 4, 0x44, 0x44, 0x4F, 0x4F, 0x0B, 0x49, 0x17, 0x11, 0x14, 0x23, 0x34, 1, 0x36, 0x1C, 0x0E),
                T(r, 0, 1),
                None,
            )
        ]
    return [(r.randrange(114) if w < 0.95 else r.randrange(256), T(r, 0, 1, 2, 255), None)]


FALL = dict(
    parse_wifi_list=wlan, parse_now_playing=status, update_xml_parse=updxml, link_receive=empfang, ui_refresh=anzeige
)


def spur(d):
    """was nach aussen ging, ohne Zeitpunkte; Bytes an das Modul zusammengefasst"""
    return [(k, a, v) for t, k, a, v in d.log() if k != 6]


def aufrufe(d, prog, adr, L):
    d.abbild(prog)
    d.L.dev_nolog(d.d)
    erg = []
    for w0, w1, t in L:
        n = text(d, t) if t is not None else w1
        e = d.ruf(adr, w0, n if w1 is None else w1)
        erg.append(e if e >= 0 else d.err().split(",")[0].split(" bei")[0])
        if e == 0:
            erg[-1] = "Zeit"
        if e != 2:
            break
    return erg, spur(d), bytes(d.m[0x800:0x3D32])


def init(pf, sym):
    global P, ADR, G
    img, sd, nd, nb = pf
    P = [Prog(sd, load_words(img)), Prog(nd, load_words(nb))]
    D._P = P
    D._V = 0
    S = load_symbols(sym)
    lab = load_labels(nd)
    ADR = {s["name"]: (a, lab[s["name"]]) for a, s in S.items() if s["name"] in FALL}
    G = {
        n: int(x, 16)
        for n, x in re.findall(
            r"(\w+)\s+(?:RAM_AT\(|\(\*\(volatile \w+ \*\))(0x[0-9a-f]+)", open(f"{HERE}/../../src/globals.h").read()
        )
    }
    G.update(
        {
            n: int(x, 16)
            for n, x in re.findall(
                r"#define\s+(\w+)\s+(0x[0-9a-f]+)u?\s",
                open(f"{HERE}/../../src/globals.h").read() + open(f"{HERE}/../../src/fw.h").read(),
            )
        }
    )


def grund():
    global S0
    if "S0" not in globals():
        L = D.Lauf(P[0], 0, {})
        L.still = True
        D.SZ["start"][0].__globals__["an"](L)
        L.run(3000)
        S0 = L.d
    return S0


def einer(name, saat, neu=None):
    """None = gleich, sonst Beschreibung"""
    r = random.Random(saat * 7 + len(name))
    A = grund().kopie()
    L = FALL[name](r, A)
    A.L.dev_run(A.d, A.t + 1)
    B = A.kopie()
    a = aufrufe(A, P[0], ADR[name][0], L)
    b = aufrufe(B, neu or P[1], ADR[name][1], L)
    if a[0] and isinstance(a[0][-1], str):
        why = (
            None if neu is None else (None if a[0] == b[0] else "Fehler")
        )  # Original stuerzt selbst ab: nicht vergleichbar
    elif a[0] != b[0]:
        why = f"Ende {a[0]} / {b[0]}"
    elif a[1] != b[1]:
        i = next((i for i, (x, y) in enumerate(zip(a[1], b[1])) if x != y), min(len(a[1]), len(b[1])))
        why = f"Ausgabe {i}: {a[1][i : i + 3]} / {b[1][i : i + 3]}"
    else:
        q = [i for i in range(len(a[2])) if a[2][i] != b[2][i]]
        why = "Speicher " + ", ".join(f"{0x800 + i:#x}:{a[2][i]:02x}/{b[2][i]:02x}" for i in q[:6]) if q else None
    G8 = (C.c_uint8 * WORDS)()
    A.L.dev_neu(A.d, C.addressof(G8), 1)
    A.close()
    B.close()
    return why, bytes(G8), isinstance(a[0][-1], str), L


def job(x):
    name, s = x
    w, g, z, L = einer(name, s)
    return name, s, w, g, z, L if w else None


UMK = {
    "z": "nz",
    "nz": "z",
    "c": "nc",
    "nc": "c",
    "gt": "le",
    "le": "gt",
    "ge": "lt",
    "lt": "ge",
    "gtu": "leu",
    "leu": "gtu",
    "n": "nn",
    "nn": "n",
    "geu": "ltu",
    "ltu": "geu",
}


def fehler(dis, a, e):
    """[(Adresse, Art, neuer Text)] fuer die Funktion a..e"""
    o = []
    for p in sorted(q for q in dis if a <= q < e and dis[q][1]):
        t = re.sub(r"\s+", " ", dis[p][1].strip().lower())
        m = re.match(r"bra (\w+), ", t)
        if m and m[1] in UMK:
            o.append((p, "Zweig", t.replace(f"bra {m[1]},", f"bra {UMK[m[1]]},", 1)))
        m = re.search(r"#0x([0-9a-f]+)", t)
        if (
            m
            and "w15" not in t
            and not t.startswith(("lnk", "repeat", "bset", "bclr", "btst", "btss", "btsc"))
            and not re.match(r"(sl|lsr|asr)", t)
        ):
            o.append((p, "Konstante", t[: m.start()] + f"#{int(m[1], 16) ^ 1:#x}" + t[m.end() :]))
        if re.match(
            r"(mov|clr|setm|inc|dec|bset|bclr)(\.b|\.w)? .*(0x[0-9a-f]{3,4}|\[w\d+(\+\+)?\])$", t
        ) and not re.match(r"\w+(\.\w)? \[?w?14", t):
            o.append((p, "Schreiben fehlt", "nop"))
        if t.startswith(("call 0x", "rcall 0x")):
            o.append((p, "Aufruf fehlt", "nop"))
    return o


def probe(x):
    name, p, art, t, n, dis = x
    d = dict(load_dis_(dis))
    w = d[p]
    d[p] = (w[0], t)
    if art == "Aufruf fehlt" and p + 2 in d and not d[p + 2][1]:
        d[p + 2] = (d[p + 2][0], "nop")
    q = Prog(d, NB)
    for s in range(n):
        if einer(name, s, q)[0]:
            return name, p, art, w[1], t, s
    return name, p, art, w[1], t, None


_D = {}


def load_dis_(f):
    if f not in _D:
        _D[f] = load_dis(f)
    return _D[f]


def initp(pf, sym):
    global NB
    init(pf, sym)
    NB = load_words(pf[3])


def main():
    ap = argparse.ArgumentParser()
    for x in ("image", "sdis", "ndis", "nbin", "symbols"):
        ap.add_argument(x)
    ap.add_argument("namen", nargs="*")
    ap.add_argument("-n", type=int, default=3000)
    ap.add_argument("--probe", action="store_true")
    ap.add_argument("-v", action="store_true")
    a = ap.parse_intermixed_args()
    pf = (a.image, a.sdis, a.ndis, a.nbin)
    N = a.namen or list(FALL)
    lib()
    S = load_symbols(a.symbols)
    dis = load_dis(a.sdis)
    bad = 0
    with mp.Pool(None, initp, (pf, a.symbols)) as Q:
        R = Q.map(job, [(n, s) for n in N for s in range(a.n)], 25)
        for n in N:
            X = [x for x in R if x[0] == n]
            f = [x for x in X if x[2]]
            bad += bool(f)
            adr = next(k for k, s in S.items() if s["name"] == n)
            e = min(k for k in S if k > adr)
            g = [0] * WORDS
            code = [
                p for p in range(adr, e, 2) if p in dis and dis[p][1] and dis[p][1].split()[0] not in ("nop", "nopr")
            ]
            G8 = bytearray(WORDS)
            for x in X:
                for p in code:
                    G8[p >> 1] |= x[3][p >> 1]
            print(
                f"{'FEHLER' if f else 'ok    '} {n:20s} {len(X) - len(f)}/{len(X)} gleich, {sum(x[4] for x in X)} nicht vergleichbar, {sum(bool(G8[p >> 1]) for p in code)}/{len(code)} Befehle erreicht"
            )
            if a.v:
                print("   nicht erreicht:", " ".join(f"{p:x}" for p in code if not G8[p >> 1])[:600])
            for x in f[:3]:
                print("  ", x[1], x[2], x[5])
        if a.probe:
            nd = load_dis(a.ndis)
            lab = load_labels(a.ndis)
            J = [(n, p, art, t, a.n, a.ndis) for n in N for p, art, t in fehler(nd, lab[n], ende_von(nd, lab[n]))]
            Z = {}
            for n, p, art, alt, neu, s in Q.imap(probe, J, 1):
                z = Z.setdefault(n, [0, 0])
                z[0] += 1
                z[1] += s is not None
                if s is None:
                    print(f"   uebersehen {n} {p:x} {art}: {alt} -> {neu}")
            for n, (g, h) in Z.items():
                print(f"Probe {n:20s} {h}/{g} eingebaute Fehler gefunden")
    return bad > 0


def ende_von(d, a):
    """Adresse hinter dem letzten return, ueber das kein Sprung mehr hinausfuehrt"""
    p = a
    while True:
        w = d.get(p)
        if w is None:
            return p
        if (
            w[1]
            and w[1].strip().startswith(("return", "retlw", "retfie"))
            and not any(
                target(d[q][1] or "") and target(d[q][1]) > p
                for q in range(a, p, 2)
                if q in d and (d[q][1] or "").startswith("bra")
            )
        ):
            return p + 2
        p += 2


if __name__ == "__main__":
    sys.exit(main())
