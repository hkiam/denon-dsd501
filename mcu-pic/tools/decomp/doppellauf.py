#!/usr/bin/env python3
"""doppellauf.py -- Original und Nachbau laufen ab Reset im simulierten Geraet durch dieselben Szenarien.

  doppellauf.py <image.bin> <raw.dis> <neu.dis> <neu_conv.bin> [-s SAATEN] [-v] [szenario ...]

Anders als Einzel- und Integrationstest laeuft hier alles zusammen: Hauptschleife, Interrupts, Peripherie in Echtzeit.
Verglichen wird nach jedem Schritt: Frames an das Modul, Verstaerker- und Uhrzugriffe, DSP- und Flash-Befehle, Ausgaenge,
Konsole, Anzeige.  Jede Saat verschiebt die Ereignisse um Bruchteile, Interrupts treffen also andere Stellen."""

import argparse, collections, difflib, os, random, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from geraet import *
from szenarien import SZ

CNE = {
    "Contrast": "112",
    "MaxVol": "99",
    "StarVolume": "100",
    "CurrentVolume": "30",
    "Source": "0",
    "AutoAdjust": "0",
    "TimeZone": "14",
    "SummerTime": "0",
    "Friendyname": "Denon Cocoon",
    "Language": "0",
    "SleepTime": "0",
    "HostVersion": "510",
    "Country": "",
    "AutoStandby": "0",
    "NetworkSetup": "1",
    "LanguageSetup": "1",
    "ClockSetup": "1",
    "DeviceName": "Denon Cocoon",
    "SourceName1": "iPod",
    "SourceName2": "AUX",
    "SourceName3": "Radio",
    "SourceName4": "Internet Radio",
    "SourceName5": "Server",
    "SourceName6": "Favorites",
    "SourceName7": "",
    "SourceName8": "",
    "SourceName9": "",
    "SourceName10": "DLNA",
    "SourceName11": "USB",
}
SCHRIFT = random.Random(501).randbytes(0x200000)  # Ersatz fuer den Zeichensatz im externen Flash: Zeichen c ab c * 32
RAM0, RAM1 = 0x800, EXT_RAM  # Variablen des Originals


class Modul:
    """CX870-Modul: beantwortet Frames, meldet Ereignisse ueber die Request-Leitung RD5."""

    def __init__(s, dev, cne=None, boot_ms=900):
        s.d = dev
        s.q = collections.deque()
        s.cne = dict(CNE, **(cne or {}))
        s.frames = []
        s.req = 0
        s.up = False
        s.boot = boot_ms
        s.t_up = None
        s.regs = {}
        s.seen = 0
        s.rst = 0
        s.net = True
        s.auto = True

    def line(s, v):
        if v != s.req:
            s.req = v
            s.d.pin("D", 5, v)

    def upd(s):
        s.line(int(bool(s.q)) if s.up else 0)

    def send(s, *b):
        s.q.append(bytes([b[0]]) + stuff(bytes(b[1:])))
        s.upd()

    def block(s, reg, data):
        s.q.append(bytes([3]) + stuff(bytes([reg, len(data) & 255, len(data) >> 8]) + bytes(data)))
        s.upd()

    def f0(s, *data):
        s.block(0xF0, bytes([len(data) & 255, len(data) >> 8]) + bytes(data))

    def reboot(s):
        s.up = False
        s.q.clear()
        s.line(0)
        s.t_up = s.d.t + s.boot * 4000

    def poll(s):
        """Reset-Leitung RF0 beobachten, Hochlauf"""
        r = s.d.u16(0x2EC) & 1
        if r and not s.rst:
            s.reboot()
        if not r:
            s.up = False
            s.t_up = None
            s.line(0)
        s.rst = r
        if s.t_up and s.d.t >= s.t_up:
            s.t_up = None
            s.up = True
            s.send(1, 0x11, 0x21, 0) if s.auto else None
            s.upd()

    def frame(s, f):
        t = f[1]
        b = unstuff(f[2:])
        s.frames.append((s.d.t, f))
        if not b:
            return
        reg = b[0]
        if t == 1:
            if reg == 0:
                if s.q:
                    s.d.queue(s.q.popleft())
                s.upd()
            elif reg == 0x32:
                s.d.queue(b"\x01\x32\x32\x32")
            elif reg == 0x37:
                s.d.queue(b"\x01\x37\x31\x30")
            else:
                s.d.queue(bytes([1, reg, 0, 0]))
        elif t == 3:
            v = {
                0x25: b"1.503",
                0x26: b"1.02",
                0x33: b"001122334455",
                0x38: b"192.000.002.050",
                0x39: b"255.255.255.000",
                0x3A: b"192.000.002.001",
                0x3E: b"192.000.002.001",
                0x3F: b"000.000.000.000",
            }.get(reg, b"0")
            s.d.queue(bytes([3]) + stuff(bytes([reg, len(v), 0]) + v))
        elif t == 0:
            if reg == 0x28 and b[1:3] == b"\x24\x20":
                s.reboot()
            elif reg == 0xE2:
                s.send(1, 0xE2, 1, 0)
            elif reg == 0xCE and b[1] == 0x22:
                s.block(0xCF, b"2026-12-30 12:34:56")
        elif t == 2:
            if reg == 0x45 and len(b) > 5:
                key = b[5 : 5 + b[4]].decode("latin1")
                n = key.split("/")[-1]
                val = b[5 + b[4] :]
                if b[3] == 0x52:
                    s.block(0x45, s.cne.get(n, "").encode())
                else:
                    s.cne[n] = val.decode("latin1")
            elif reg == 0xF1 and b[3:4] == b"\x11":
                s.block(0xF1, bytes([0x11, 80]))


class Lauf:
    """Eine Firmware samt Umgebung; zeichnet je Schritt auf, was nach aussen ging."""

    def __init__(s, prog, saat, kw):
        s.r = random.Random(saat)
        s.d = Dev(prog, 1)
        s.rec = []
        s.mark = 0
        s.nf = 0
        s.p = prog
        d = s.d
        for i, v in enumerate((0xFFFF, 0xEFFF, 0xFFFF, 0xFFDE, 0xFFFF, 0xFFFF, 0xFFFF)):
            d.pins[i] = v  # RB12 (Loudness) low, RD5 Request low, RD0 Touch low
        d.pins[1] &= ~0x100  # RB8: AUX nicht gesteckt
        d.touch[0:4] = [0, 0, 0x12, 0x34]
        d.rtc[2:5] = [0x10, 0x30, 0x08]
        d.dsp[0x36] = d.dsp[0x37] = 0x0105
        C.memmove(d.flash, SCHRIFT, len(SCHRIFT))
        d.flash[0] = 1
        s.m = Modul(d, **kw.pop("modul", {}))
        s.fail = None
        s.lose = s.ohne = ()
        s.einmal = False
        s.bild = {}
        s.t_bild = 0
        s.gezeigt = set()
        s.sp = {2: [], 3: []}
        for k, v in kw.items():
            getattr(s, "opt_" + k)(v)

    def opt_pins(s, v):
        for p, b, x in v:
            i = "ABCDEFG".index(p)
            s.d.pins[i] = s.d.pins[i] & ~(1 << b) | x << b

    def opt_dsp_tot(s, v):
        s.d.set(2, 1)

    def opt_nak(s, v):
        s.d.set(1, v)

    def opt_flash(s, v):
        for a, b in v:
            s.d.flash[a] = b

    def run(s, ms, bis=None):
        """ms Millisekunden laufen, hoechstens bis Bedingung bis() erfuellt ist"""
        end = s.d.t + int(ms * 4000)
        while s.d.t < end and not s.fail:
            r = s.d.run(min(end, s.d.t + 4000))
            if r < 0:
                s.fail = s.d.err()
                return False
            if r == 1:
                s.m.frame(s.d.frame())
            s.m.poll()
            if s.d.t >= s.t_bild:
                s.t_bild = s.d.t + 40000
                s.gezeigt.add(s.bild_jetzt())
            if bis and bis():
                return True
        return not bis

    def jitter(s):
        s.run(s.r.random() * 7)

    # -- Bedienung
    def taste(s, maske, ms=150):
        s.jitter()
        d = s.d
        d.touch[1] = maske
        d.pin("D", 0, 1)
        s.run(3)
        d.pin("D", 0, 0)
        s.run(ms)
        d.touch[1] = 0
        d.pin("D", 0, 1)
        s.run(3)
        d.pin("D", 0, 0)
        s.run(200)

    def power(s, ms=150):
        s.jitter()
        s.d.pin("E", 5, 0)
        s.run(ms)
        s.d.pin("E", 5, 1)
        s.run(200)

    def ir(s, code, repeat=1):
        s.jitter()
        s.d.ir(ircode(code), repeat=repeat)
        s.run(130 * repeat + 250)

    def konsole(s, t):
        s.jitter()
        s.d.uart(1, t.encode(), gap=20000)
        s.run(len(t) * 5 + 50)

    def einschalten(s):
        s.run(400)
        s.power()
        s.warte(lambda: s.d.m[0x960] > 29 and s.d.m[0x960] < 128, 60000, "Start")
        s.run(1500)
        if s.m.net:
            s.m.send(1, 0x32, 0x32, 0x32)
            s.run(1500)

    def warte(s, bis, ms, was):
        if not s.run(ms, bis) and not s.fail:
            s.fail = f"Zeitueberschreitung: {was} (PC {s.d.L.dev_pc(s.d.d):#x})"

    def bild_jetzt(s):
        s.d.L.dev_gram(s.d.d)
        g = bytes(s.d.gram)
        return g[132:396] if s.d.stat(132) else b""

    def bilder(s, name, ms=30000):
        """Laufschrift: statt eines Zeitpunkts die Menge der gezeigten Bilder festhalten"""
        m = set()
        for _ in range(int(ms / 20)):
            s.run(20)
            m.add("\n".join(s.d.screen()[8:]))
        s.bild[name] = m

    def punkt(s, name):
        """Schritt abschliessen"""
        L = s.d.log(s.mark)
        s.mark += len(L)
        E = collections.OrderedDict(
            (k, []) for k in ("Frames", "I2C1", "DSP", "Flash", "Ausgaenge", "Konsole", "Neustart", "Warnung")
        )
        cur = None
        sp = s.sp
        txt = ""
        for t, k, a, v in L:
            if k == 1:
                m = v >> 16
                if a == 5 and m & 0x0C or a == 3 and m & 0x10:
                    for q, bit, n in ((3, 4, "Flash"), (2, 8, "DSP")):
                        if a == 5 and m & bit and v & bit and sp[q]:
                            E[n].append(" ".join(f"{x:02x}" for x in sp[q]))
                            sp[q] = []
                    m &= ~(0x0C if a == 5 else 0x10)
                for b in range(16):
                    if m >> b & 1:
                        E["Ausgaenge"].append(f"{'ABCDEFG'[a]}{b}={v >> b & 1}")
            elif k == 2:
                if a == 0x100:
                    cur = []
                elif a == 0x200:
                    E["I2C1"].append(" ".join(cur or []))
                    cur = None
                elif cur is not None:
                    cur.append(("r" if a & 0x700 == 0x400 else "") + f"{v:02x}" + ("!" if a & 0x800 else ""))
            elif k == 4 and a in sp:
                sp[a].append(v)
            elif k == 5:
                txt += chr(v)
            elif k == 7:
                E["Neustart"].append("reset")
            elif k == 8:
                E["Neustart"].append(f"Flash {a:#x}={v:06x}")
            elif k == 9:
                E["Warnung"].append(f"{a:#x}/{v}")
        E["Konsole"] = [x.strip() for x in txt.replace("\r", "\n").split("\n") if x.strip()]
        E["Frames"] = [f.hex(" ") for _, f in s.m.frames[s.nf :]]
        s.nf = len(s.m.frames)
        E["Anzeige"] = s.d.screen() if s.d.stat(132) else ["aus"]
        E["Gezeigt"] = (s.bild_jetzt(), s.gezeigt)
        s.gezeigt = {s.bild_jetzt()}
        E["RAM"] = bytes(s.d.m[RAM0:RAM1])
        s.rec.append((name, s.d.ms, E, s.d.t))


def filt(k, L):
    """Zeilen, deren Anzahl nur vom Takt der Hauptschleife abhaengt"""
    if k == "Frames":
        return [x for x in L if x != "ff 01 00 00 00" and not x.startswith(UHR)]
    if k == "Konsole":
        return [x for x in L if not re.match(r"(BCO ready at|Wait for receiving CNE values)", x)]
    if k == "I2C1":
        return [x for x in L if not re.match(r"(a2 0[234]$|a3 r|57 r)", x)]
    if k == "Flash":
        return [x for x in L if not re.match(r"0b [01]|05 ff$", x)]  # Schriftabrufe: zaehlen zum Tempo
    return L


def laufschrift(x, y):
    """Gleicher Text, nur waagerecht verschoben?"""
    if len(x) != len(y) or len(x) < 24 or x[:8] != y[:8]:
        return False
    for s in range(-112, 113):
        a, b = max(0, s), max(0, -s)
        n = 128 - abs(s)
        if (
            all(p[a : a + n] == q[b : b + n] for p, q in zip(x[8:], y[8:]))
            and sum(p[a : a + n].count("#") for p in x[8:]) > 25
        ):
            return True
    return False


def punkte_weg(x):
    return (
        [z[:44] + "." * 40 + z[84:] if i < 8 else z for i, z in enumerate(x)] if len(x) == 24 else x
    )  # laufende Fortschrittspunkte in der Symbolzeile


UHR = "ff 02 f0 07 00 06 00 35"  # minuetliche Uhrzeitmeldung, laeuft unabhaengig von allem anderen


def vergleiche(A, B, verbose):
    """[(Schritt, Kanal, Unterschied)]: Folgen ueber den ganzen Lauf (Schrittgrenzen sind Zeitpunkte, keine Ereignisse), Anzeige je Schritt"""
    out = []
    n = 60 if verbose else 14
    if A.fail or B.fail:
        out.append(("Ende", "Fehler", f"alt: {A.fail}\n      neu: {B.fail}"))
    uhr = [sum(z.startswith(UHR) for r in L.rec for z in r[2]["Frames"]) for L in (A, B)]
    if abs(uhr[0] - uhr[1]) > 1:
        out.append(("Ende", "Uhrzeitmeldungen", f"{uhr}"))
    for k in ("Frames", "I2C1", "DSP", "Flash", "Ausgaenge", "Konsole", "Neustart", "Warnung"):
        if k == "Konsole" and A.lose or k in A.ohne:
            continue
        X, Y = ([(z, r[0]) for r in L.rec for z in filt(k, r[2][k])] for L in (A, B))
        x, y = [z for z, _ in X], [z for z, _ in Y]
        if k == "Konsole":
            x, y = (" ".join(z).replace("vol=", " vol=").split() for z in (x, y))
            X = [(z, "?") for z in x]
        if A.einmal:
            x, y = sorted(set(x)), sorted(set(y))
            X = [(z, "?") for z in x]
        if k in A.lose:
            x, y = sorted(x), sorted(y)
            X = [(z, "?") for z in x]
        if x != y:
            i = next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y)))
            df = [q for q in difflib.unified_diff(x, y, lineterm="", n=0) if not q.startswith(("---", "+++", "@@"))]
            out.append((X[i][1] if i < len(X) else "Ende", k, "\n      ".join(df[:n])))
    for n_, a in A.bild.items():
        b = B.bild.get(n_, set())
        if len(a & b) < min(len(a), len(b)) / 5:
            out.append((n_, "Laufschrift", f"nur {len(a & b)} gemeinsame Bilder von {len(a)}/{len(b)}"))
    if A.bild:
        return out
    for (st, _, Ea, _), (_, _, Eb, _) in zip(A.rec, B.rec):
        x, y = punkte_weg(Ea["Anzeige"]), punkte_weg(Eb["Anzeige"])
        (ga, ma), (gb, mb) = Ea["Gezeigt"], Eb["Gezeigt"]
        if x[:8] == y[:8] and (ga in mb or gb in ma or len(ma & mb) > 5):
            continue  # Laufschrift: anderer Zeitpunkt desselben Ablaufs
        if x != y and not laufschrift(x, y):
            df = [q for q in difflib.unified_diff(x, y, lineterm="", n=0) if not q.startswith(("---", "+++", "@@"))]
            out.append((st, "Anzeige", "\n      ".join(df[:n])))
    return out


TEMPO = (
    0.1,
    -0.1,
    0.2,
    -0.2,
    0.35,
    -0.35,
    0.5,
    -0.5,
    0.75,
    -0.75,
    1.0,
    -1.0,
)  # Takte je Interrupt; 0,1 sind rund 2 % Tempo des Hauptprogramms


def lauf(P, name, saat, lat=4.0):
    import copy

    g, kw = SZ[name]
    L = Lauf(P, saat, copy.deepcopy(kw))
    L.d.set(3, int(lat * 256))
    g(L)
    L.run(2500)
    L.punkt("Nachlauf")
    return L


def ramdiff(A, B):
    """{Adresse: erster Schritt, nach dem sie verschieden ist}"""
    o = {}
    for (n, _, Ea, _), (_, _, Eb, _) in zip(A.rec, B.rec):
        x, y = Ea["RAM"], Eb["RAM"]
        if x != y:
            for i in range(0, len(x), 64):
                if x[i : i + 64] != y[i : i + 64]:
                    for k in range(i, min(i + 64, len(x))):
                        if x[k] != y[k]:
                            o.setdefault(RAM0 + k, n)
    return o


def job(a):
    """Weicht der Nachbau ab, laeuft das Original mit leicht veraendertem Tempo noch einmal: Was es dann selbst zeigt, ist eine Frage des Takts.
    Variablen: verglichen werden alle, die beim Original nicht selbst vom Tempo abhaengen."""
    name, saat = a
    A, B = R = [lauf(P, name, saat) for P in _P]
    diff = vergleiche(A, B, _V)
    offen = diff
    ram = ramdiff(A, B)
    m = len(ram)  # m: vor Abzug der taktabhaengigen
    for t in TEMPO:
        if not offen and not ram:
            break
        V = lauf(_P[0], name, saat, 4 + t)
        if offen:
            rest = {(n, k) if k == "Anzeige" else k for n, k, _ in vergleiche(V, B, 0)}
            offen = [x for x in offen if ((x[0], x[1]) if x[1] == "Anzeige" else x[1]) in rest]
        if ram:
            un = ramdiff(A, V)
            ram = {k: v for k, v in ram.items() if k not in un}
        V.d.close()
    takt = len(diff) - len(offen)
    if ram:
        offen = offen + [
            (min(ram.values()), "Variablen", ", ".join(f"{k:#x} {_N(k)} [{v}]" for k, v in sorted(ram.items())[:40]))
        ]
    inf = dict(
        t=[(x[0], x[1], y[1]) for x, y in zip(A.rec, B.rec)],
        main=[L.d.stat(128) / max(1, L.d.t) for L in R],
        sp=[L.d.stat(129) for L in R],
        frames=[len(L.m.frames) for L in R],
        sek=A.d.ms / 1000,
        takt=takt,
        ram=m,
        bild=[
            sum(len([x for x in E["Flash"] if re.match(r"0b [01]", x)]) for n, _, E, _ in L.rec if n != "Start")
            for L in R
        ],
    )
    cov = [{2 * i for i, v in enumerate(L.d.L.dev_prof(L.d.d)[0:WORDS]) if v} for L in R]
    for L in R:
        L.d.close()
    return name, saat, offen, inf, cov


def _N(a):
    global _NAMEN
    if "_NAMEN" not in globals():
        h = open(f"{HERE}/../../src/globals.h").read()
        _NAMEN = {int(x, 16): n for n, x in re.findall(r"(\w+)\s+(?:RAM_AT\(|\(\*\(volatile \w+ \*\))(0x[0-9a-f]+)", h)}
    return _NAMEN.get(a) or _NAMEN.get(a - 1, "")


def init(paths, v):
    global _P, _V
    img, sd, nd, nb = paths
    _P = [Prog(sd, load_words(img)), Prog(nd, load_words(nb))]
    _V = v


def main():
    import multiprocessing as mp

    ap = argparse.ArgumentParser()
    for x in ("image", "sdis", "ndis", "nbin"):
        ap.add_argument(x)
    ap.add_argument("namen", nargs="*")
    ap.add_argument("-s", type=int, default=3)
    ap.add_argument("-v", action="store_true")
    a = ap.parse_intermixed_args()
    init((a.image, a.sdis, a.ndis, a.nbin), 0)  # Fehler in den Dateien hier melden, nicht in den Teilprozessen
    lib()
    names = a.namen or list(SZ)
    fehlt = [n for n in names if n not in SZ]
    if fehlt:
        raise SystemExit(f"FEHLER: unbekanntes Szenario {fehlt}; vorhanden: {', '.join(SZ)}")
    bad = 0
    zeit = 0
    C = [set(), set()]
    t0 = time.time()
    B = [0, 0]
    TK = 0
    with mp.Pool(None, init, ((a.image, a.sdis, a.ndis, a.nbin), a.v)) as P:
        for name, saat, diff, inf, cov in P.imap(job, [(n, s) for n in names for s in range(a.s)]):
            bad += bool(diff)
            B[0] += inf["bild"][0]
            B[1] += inf["bild"][1]
            zeit += inf["sek"]
            C[0] |= cov[0]
            C[1] |= cov[1]
            print(
                f"{'ok    ' if not diff else 'FEHLER'} {name:22s} Saat {saat}  {inf['sek']:6.1f} s  {inf['frames'][0]}/{inf['frames'][1]} Frames  Stack {inf['sp'][0]:#x}/{inf['sp'][1]:#x}  Tempo {inf['bild'][1] / max(1, inf['bild'][0]):.3f}  RAM {inf['ram']}{'  (Takt: %d)' % inf['takt'] if inf['takt'] else ''}"
            )
            TK += bool(inf["takt"] and not diff)
            if a.v:
                print(
                    "   Zeitpunkte ms alt/neu:",
                    ", ".join(f"{n} {x:.0f}/{y:.0f}" for n, x, y in inf["t"]),
                    " Anteil Hauptprogramm",
                    "/".join(f"{x:.1%}" for x in inf["main"]),
                )
            for n, k, d in diff:
                print(f"   [{n}] {k}:\n      {d}")
    code = {
        p
        for p, (w, t) in load_dis(a.sdis).items()
        if t and 0x7CDE <= p < 0x28F9E and t.split()[0] not in ("nop", "nopr")
    }
    print(
        f"Doppellauf: {len(names) * a.s - bad}/{len(names) * a.s} Laeufe gleich (davon {TK} nur mit Taktverschiebung), {zeit:.0f} s Geraetezeit je Firmware in {time.time() - t0:.0f} s, Befehlsabdeckung Original {len(C[0] & code) / len(code):.1%}, Bildaufbau neu/alt {B[1] / max(1, B[0]):.3f}"
    )
    return bad > 0


if __name__ == "__main__":
    sys.exit(main())
