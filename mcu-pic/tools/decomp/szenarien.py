"""szenarien.py -- Ablaeufe fuer doppellauf.py.

L.punkt(name) schliesst einen Schritt ab; dort wird verglichen.  Die Umgebung (Modul, Tasten, IR) steht in doppellauf.py.
Tasten: 1 Quelle, 2 Play/Auswahl, 4 lauter/hoch, 8 leiser/runter.  F0-Kommandos s. docs/register.md."""

import collections

SZ = collections.OrderedDict()


def szenario(**kw):
    def f(g):
        SZ[g.__name__] = (g, kw)
        return g

    return f


IR = dict(
    power=0x403, lauter=0x404, leiser=0x405, mute=0x406, play=0x40A, vor=0x40C, zurueck=0x40D, quelle=0x430, light=0x441
)


def an(L):
    L.einschalten()
    L.punkt("Start")


def menue_auf(L):
    L.taste(1, 2800)
    L.run(2600)  # vier Zaehlschritte halten, dann Hinweis abwarten


def f0(L, *b, ms=700):
    L.jitter()
    L.m.f0(*b)
    L.run(ms)
    L.punkt("F0 " + " ".join(f"{x:02x}" for x in b[:4]))


def m1(L, r, a, b, ms=900):
    L.jitter()
    L.m.send(1, r, a, b)
    L.run(ms)
    L.punkt(f"Meldung {r:02x} {a:02x} {b:02x}")


@szenario()
def start(L):
    L.run(400)
    L.punkt("aus")
    an(L)
    L.run(8000)
    L.punkt("Startseite")


@szenario(flash=[(0, 0)], pins=[("B", 12, 1), ("B", 3, 0), ("B", 4, 0)])
def start_andere_hw(L):
    an(L)
    L.run(3000)
    L.punkt("Ruhe")
    L.d.pin("B", 12, 0)
    L.run(6000)
    L.punkt("Loudness aus")
    L.d.pin("B", 12, 1)
    L.run(6000)
    L.punkt("Loudness an")


@szenario()
def lautstaerke(L):
    an(L)
    for i in range(4):
        L.taste(4)
    L.punkt("4x lauter")
    for i in range(6):
        L.taste(8)
    L.punkt("6x leiser")


@szenario()
def lautstaerke_gehalten(L):
    """bis zum Anschlag, damit der Zeitpunkt des Loslassens keine Rolle spielt; am Anschlag wiederholt sich die Meldung"""
    an(L)
    L.einmal = True
    L.taste(4, 55000)
    L.run(500)
    L.punkt("99")
    L.taste(8, 65000)
    L.run(6500)
    L.punkt("0")


@szenario()
def quellen(L):
    an(L)
    for i in range(9):
        L.taste(1)
        L.run(1800)
        L.punkt(f"Quelle {i + 1}")


@szenario()
def fernbedienung(L):
    an(L)
    for n in ("lauter", "lauter", "leiser", "mute", "play", "vor", "zurueck", "quelle", "light", "play"):
        L.ir(IR[n])
        L.run(900)
        L.punkt("IR " + n)
    L.ir(IR["lauter"], 12)
    L.run(500)
    L.punkt("IR lauter gehalten")
    L.ir(IR["vor"], 10)
    L.run(800)
    L.punkt("IR vor gehalten")
    L.ir(IR["quelle"], 24)
    L.run(800)
    L.punkt("IR Menue")


@szenario()
def ir_aus_ein(L):
    an(L)
    L.ir(IR["power"])
    L.run(12000)
    L.punkt("Standby")
    L.ir(IR["power"])
    L.run(9000)
    L.punkt("wieder an")
    L.ir(IR["lauter"])
    L.run(500)
    L.punkt("lauter")


@szenario(modul=dict(cne=dict(NetworkSetup="0")))
def ganz_aus(L):
    an(L)
    L.power()
    L.run(20000)
    L.punkt("aus")
    L.ir(IR["power"])
    L.warte(lambda: L.d.m[0x960] > 29 and L.d.m[0x960] < 128, 70000, "zweiter Start")
    L.run(3000)
    L.punkt("wieder an")


@szenario()
def menue(L):
    an(L)
    menue_auf(L)
    L.punkt("Menue")
    for i in range(12):
        L.taste(8)
        L.run(300)
        L.punkt(f"runter {i + 1}")
    for i in range(3):
        L.taste(4)
        L.run(300)
        L.punkt(f"hoch {i + 1}")
    L.taste(1)
    L.run(1500)
    L.punkt("zurueck")


def _punkt(n):
    def g(L):
        an(L)
        menue_auf(L)
        for i in range(n):
            L.taste(8)
            L.run(200)
        L.punkt("Menuepunkt")
        L.taste(2)
        L.run(1200)
        L.punkt("geoeffnet")
        for i, t in enumerate((8, 2, 4, 2, 8, 8, 2)):
            L.taste(t)
            L.run(500)
            L.punkt(f"Schritt {i + 1}")
        L.taste(1)
        L.run(1500)
        L.punkt("zurueck")
        L.taste(1)
        L.run(1500)
        L.punkt("zurueck 2")

    g.__name__ = f"menuepunkt_{n}"
    return g


for _n in range(12):
    szenario()(_punkt(_n))


@szenario()
def airplay(L):
    an(L)
    m1(L, 0x51, 0x2A, 0)
    f0(L, 0x1E, *"Mein Titel".encode())
    f0(L, 0x1F, *"Künstlerin".encode())
    f0(L, 0x46, *b"Album")
    L.run(6000)
    L.punkt("laeuft")
    L.taste(2)
    L.run(900)
    L.punkt("Pause")
    L.taste(2)
    L.run(900)
    L.punkt("weiter")
    L.ir(IR["vor"])
    L.run(500)
    L.punkt("vor")
    m1(L, 0x51, 0, 0, 3000)


@szenario()
def standby_wecken_airplay(L):
    an(L)
    L.ir(IR["power"])
    L.run(12000)
    L.punkt("Standby")
    m1(L, 0x51, 0x2A, 0, 12000)
    m1(L, 0xE3, 0, 0)
    m1(L, 0xE3, 1, 0)
    L.run(5000)
    L.punkt("an")


@szenario()
def standby_wecken_dlna(L):
    an(L)
    L.power()
    L.run(12000)
    L.punkt("Standby")
    m1(L, 0x51, 0x2F, 0, 12000)
    L.run(3000)
    L.punkt("an")


@szenario()
def standby_wecken_ipod(L):
    an(L)
    L.power()
    L.run(12000)
    L.punkt("Standby")
    m1(L, 0x7A, 3, 0, 12000)
    L.run(3000)
    L.punkt("an")
    m1(L, 0x7A, 0, 0, 3000)
    m1(L, 0x7A, 1, 0, 3000)


@szenario()
def standby_app(L):
    an(L)
    f0(L, 0x5B, 1)
    f0(L, 0x62, 0, ms=12000)
    f0(L, 0x62, 1, ms=12000)
    f0(L, 0x03, 1, ms=3000)


@szenario(modul=dict(cne=dict(Source="1")))
def radio(L):
    an(L)
    m1(L, 0x51, 0x20, 0, 2000)
    L.taste(2)
    L.run(1000)
    L.punkt("Pause")
    L.taste(2)
    L.run(1000)
    L.punkt("weiter")
    m1(L, 0x32, 0x30, 0x32, 4000)
    m1(L, 0x32, 0x32, 0x31, 5000)
    L.run(20000)
    L.punkt("Puffern")


@szenario(modul=dict(cne=dict(Source="5")), pins=[("B", 8, 1)])
def aux(L):
    an(L)
    L.taste(2)
    L.run(900)
    L.punkt("stumm")
    L.taste(2)
    L.run(900)
    L.punkt("laut")
    L.d.pin("B", 8, 0)
    L.run(3000)
    L.punkt("gezogen")
    L.d.pin("B", 8, 1)
    L.run(3000)
    L.punkt("gesteckt")


@szenario(modul=dict(cne=dict(Source="4")))
def usb(L):
    an(L)
    m1(L, 0x7A, 1, 0, 4000)
    f0(L, 3, 0x0A, ms=4000)
    m1(L, 0x51, 0x22, 0, 4000)
    f0(L, 0x1E, *b"Stueck")
    L.run(3000)
    L.taste(2)
    L.run(1500)
    L.punkt("Pause")
    L.ir(IR["vor"], 10)
    L.run(1500)
    L.punkt("Vorlauf")
    f0(L, 0x48, 2, 0, 3, 0, 1, ms=2500)
    m1(L, 0x7A, 0, 0, 4000)
    m1(L, 0x7A, 1, 0, 9000)


def _tasten_start(n):
    def g(L):
        L.d.touch[1] = n
        L.run(400)
        L.power()
        L.run(30000)
        L.d.touch[1] = 0
        L.run(40000)
        L.punkt("Sonderstart")
        L.taste(2)
        L.run(2500)
        L.punkt("Auswahl")
        L.taste(8)
        L.run(1500)
        L.taste(2)
        L.run(6000)
        L.punkt("weiter")
        L.taste(1)
        L.run(3000)
        L.punkt("Quelle")

    g.__name__ = f"start_mit_taste_{n:02x}"
    return g


for _n in (1, 2, 4, 6, 0x0C):
    szenario()(_tasten_start(_n))


@szenario()
def dauertest(L):
    an(L)
    L.taste(3, 3600)
    L.taste(1)
    L.run(4000)
    L.punkt("Dauertest")
    L.taste(1)
    L.run(3000)
    L.taste(4)
    L.run(3000)
    L.punkt("Tasten")
    L.taste(0x60, 5500)
    L.run(2000)
    L.punkt("Telnet")


@szenario()
def app_texte(L):
    """alle Anzeigetexte ueber Kommando 71 ersetzen"""
    an(L)
    for n in range(0x3A):
        f0(L, 0x71, 0, n, 0, 0x41 + n % 26, 0, 0x62, 0, 0x63, ms=120)
    menue_auf(L)
    for i in range(12):
        L.taste(8)
        L.run(300)
        L.punkt(f"Punkt {i + 1}")


@szenario(
    modul=dict(
        cne=dict(
            LanguageSetup="2",
            ClockSetup="2",
            AutoStandby="1",
            StarVolume="25",
            AutoAdjust="1",
            Source="6",
            Language="3",
            Contrast="32",
        )
    )
)
def ersteinrichtung(L):
    an(L)
    for c in (0x69, 0x6B, 0x67, 0x23, 0x34, 0x11):
        f0(L, c, ms=350)
    L.taste(1)
    L.run(3000)
    L.punkt("Quelle")
    L.ir(IR["power"])
    L.run(12000)
    L.punkt("Standby")
    L.ir(IR["power"])
    L.run(9000)
    L.punkt("an")


@szenario(modul=dict(cne=dict(Source="6")))
def app_lautstaerke_je_quelle(L):
    an(L)
    for q in (0, 9, 1, 3):
        f0(L, 3, q, ms=2500)
        f0(L, 0, 55)
        f0(L, 0x20)
        L.taste(4)
        L.taste(8)
        L.run(800)
        L.punkt("Tasten")


@szenario()
def ausschalten_warten(L):
    an(L)
    f0(L, 0x16, 1, ms=75000)
    L.punkt("Sleep abgelaufen")
    f0(L, 0x62, 1, ms=12000)


@szenario()
def app_zustand(L):
    an(L)
    for c in (
        0x01,
        0x04,
        0x07,
        0x0B,
        0x0E,
        0x11,
        0x14,
        0x17,
        0x1C,
        0x23,
        0x2F,
        0x34,
        0x36,
        0x38,
        0x44,
        0x49,
        0x4A,
        0x4B,
        0x4C,
        0x4D,
        0x4E,
        0x4F,
        0x50,
        0x53,
        0x57,
        0x59,
        0x63,
        0x65,
        0x67,
        0x69,
        0x6B,
        0x72,
        0x90,
    ):
        f0(L, c, ms=350)


@szenario()
def app_setzen(L):
    an(L)
    for b in (
        [0, 42],
        [0x20],
        [0x21],
        [0x0D, 2, 80],
        [0x0D, 1],
        [0x0D, 0],
        [0x10, 0],
        [0x10, 3],
        [0x10, 1],
        [0x13, 1],
        [0x13, 3],
        [0x13, 0],
        [0x16, 5],
        [0x16, 0],
        [0x1B, *b"Kueche"],
        [0x22, 1, 25],
        [0x22, 0, 0],
        [0x31, 0, 21, 15],
        [0x31, 1],
        [0x32, 40],
        [0x33, 1],
        [0x33, 0],
        [0x55, 1],
        [0x55, 0],
        [0x5B, 0],
        [0x5B, 1],
        [0x5C, 1],
        [0x5C, 0],
        [0x0A, 0, *b"Mein iPod"],
        [0x0A, 1, *b"Kabel"],
        [0x52],
    ):
        f0(L, *b, ms=600)


@szenario()
def app_quellen(L):
    an(L)
    for q in (1, 3, 4, 5, 0x0A, 2, 9, 0):
        f0(L, 3, q, ms=2500)


@szenario()
def app_wiedergabe(L):
    an(L)
    f0(L, 3, 3, ms=2000)
    for c in list(range(0x00, 0x21)):
        f0(L, 6, c, ms=1300)


@szenario()
def app_sender(L):
    an(L)
    f0(L, 0x41, *b"Radio Test")
    f0(L, 0x42, *b"http://example.org/it's.mp3")
    f0(L, 0x42, *b"?a=1")
    f0(L, 0x43, 9, ms=5000)
    m1(L, 0x51, 0x20, 0, 2500)
    f0(L, 0x48, 1, 0, 5, 0, 2, ms=1500)


@szenario()
def app_netz(L):
    an(L)
    f0(L, 0x25, 0, ms=1200)
    for c in range(0x26, 0x2B):
        f0(L, c, *b"192.000.002.042", ms=1000)
    f0(L, 0x2B, 1)
    f0(L, 0x2C, *b"010.000.000.001")
    f0(L, 0x2D, *b"proxy.lan")
    f0(L, 0x2E, 0x1F, 0x90, ms=15000)
    L.run(45000)
    L.punkt("nach Modul-Neustart")


@szenario()
def app_f1(L):
    an(L)
    for b in (
        [7],
        [8, 1],
        [9, 1],
        [0x0E],
        [0x0F],
        [0x10],
        [0x11, 20],
        [0x11, 95],
        [0x12],
        [2, 0, 20],
        [4, 0, 33],
        [5, 0, 12],
    ):
        L.jitter()
        L.m.block(0xF1, b)
        L.run(900)
        L.punkt("F1 " + " ".join(f"{x:02x}" for x in b))
    L.taste(4)
    L.taste(1)
    L.run(1500)
    L.punkt("Tasten gemeldet")
    L.ir(IR["leiser"])
    L.run(500)
    L.punkt("IR gemeldet")
    for b in (
        [0x0A, 1],
        [3, 1],
        [3, 0],
        [3, 2],
        [2, 1, 10],
        [2, 2, 10],
        [4, 3, 10],
        [4, 4, 10],
        [0x0A, 0],
        [8, 0],
        [9, 0],
    ):
        L.jitter()
        L.m.block(0xF1, b)
        L.run(900)
        L.punkt("F1 " + " ".join(f"{x:02x}" for x in b))


@szenario()
def netlink_wps(L):
    an(L)
    L.jitter()
    L.m.block(0xF1, [0x0B, 1])
    L.run(2500)
    L.m.block(0xF1, [0x0B, 0])
    L.run(2500)
    L.punkt("NetLink")
    m1(L, 0x6A, 0, 0x40, 2000)
    m1(L, 0x6A, 0, 0x42, 3000)
    L.taste(1)
    L.run(2000)
    L.punkt("zurueck")
    L.m.block(0xF1, [0x0C, 1])
    L.run(2500)
    L.m.block(0xF1, [0x0C, 0])
    L.run(2500)
    L.punkt("WPS")
    m1(L, 0x6A, 0, 0x30, 6000)


@szenario()
def wlan_teilen(L):
    an(L)
    m1(L, 0x6A, 0, 0x81, 3000)
    m1(L, 0x32, 0x32, 0x32, 4000)
    m1(L, 0x6A, 0, 0x82, 6000)


@szenario()
def konsole(L):
    an(L)
    for t in ("1x\r", "hallo\x08\x08o\r", "3\r", "31\r", "2\r", "32\r", "33\r", "version\r"):
        L.konsole(t)
        L.run(2500)
        L.punkt("Konsole " + repr(t))


@szenario()
def konsole_reset(L):
    an(L)
    L.konsole("reset\r")
    L.run(60000)
    L.punkt("reset")


@szenario()
def modul_neustart(L):
    an(L)
    m1(L, 0x11, 0x25, 0, 70000)
    L.taste(4)
    L.run(500)
    L.punkt("danach")


@szenario()
def modul_fehler(L):
    an(L)
    m1(L, 0x11, 0x24, 0)
    m1(L, 0x11, 0x99, 0)
    L.m.q.append(b"\x05\x01\x02\x03\x01\x52\x01\x02")
    L.m.upd()
    L.run(2000)
    L.punkt("Unsinn vor Frame")
    m1(L, 0x37, 0x30, 0)


@szenario()
def modul_bl2(L):
    L.m.auto = False
    L.run(400)
    L.power()
    L.run(4000, lambda: L.m.up)
    L.m.send(1, 0x11, 0x23, 0)
    L.run(40000)
    L.bilder("Bootloader 2")
    L.punkt("Bootloader 2")
    L.taste(2)
    L.run(3000)
    L.punkt("Taste")


@szenario()
def modul_stumm(L):
    L.m.auto = False
    L.run(400)
    L.power()
    L.run(30000)
    L.punkt("keine Antwort")
    L.run(60000)
    L.punkt("Neustartversuch")


@szenario(dsp_tot=1)
def dsp_fehlt(L):
    L.run(400)
    L.power()
    L.run(75000)
    L.punkt("ohne DSP")


@szenario(nak=1)
def touch_fehlt(L):
    an(L)
    L.ir(IR["lauter"])
    L.run(900)
    L.punkt("IR")


@szenario(nak=12)
def verstaerker_fehlt(L):
    an(L)
    L.ir(IR["lauter"])
    L.run(900)
    L.punkt("IR")


@szenario()
def schutz_verstaerker(L):
    an(L)
    L.d.pin("E", 3, 0)
    L.run(20)
    L.d.pin("E", 3, 1)
    L.run(9000)
    L.punkt("kurz")
    L.d.pin("E", 3, 0)
    L.run(25000)
    L.punkt("dauernd")


@szenario()
def schutz_versorgung(L):
    an(L)
    L.d.pin("D", 11, 0)
    L.run(100)
    L.d.pin("D", 11, 1)
    L.run(3000)
    L.punkt("kurzer Einbruch")
    L.d.pin("B", 6, 0)
    L.run(60000)
    L.punkt("Abschaltung")


@szenario()
def update_check(L):
    an(L)
    L.run(4000)
    L.punkt("Pruefung")
    m1(L, 0x9B, 1, 0, 4000)
    m1(L, 0x9B, 4, 0, 4000)
    m1(L, 0x29, 0x22, 50, 2000)
    m1(L, 0x29, 0x21, 0x23, 2000)


@szenario()
def dauerlauf(L):
    """viele Eingaben dicht hintereinander, mitten in laufende Aufgaben; die Reihenfolge haengt dann am Takt"""
    an(L)
    L.lose = ("Frames", "DSP")
    L.ohne = (
        "I2C1",
    )  # amp_mute() sperrt den Bus nicht: Touch-Abfrage kann im Original wie im Nachbau dazwischenfunken
    for i in range(12):
        x = i % 6
        if x == 0:
            L.taste(4, 60)
        elif x == 1:
            L.m.f0(0x01)
            L.m.f0(0x04)
            L.taste(8, 60)
        elif x == 2:
            L.d.ir(__import__("geraet").ircode(IR["lauter"]))
            L.m.f0(0x49)
            L.run(300)
        elif x == 3:
            L.m.send(1, 0x51, 0x2A, 0)
            L.taste(2, 60)
        elif x == 4:
            L.m.f0(0, 20 + i)
            L.d.uart(1, b"31\r")
            L.run(400)
        else:
            L.taste(1, 60)
            L.m.f0(0x1E, *b"Titel")
    L.run(8000)
    L.punkt("Ruhe")


def _zufall(schwer):
    def g(L):
        """zufaellige Bedienfolge je Saat, nach jeder Eingabe kurze Ruhe"""
        r = L.r
        L.ohne = ("Konsole", "I2C1")
        an(L)
        laenge = 28
        for i in range(laenge):
            x = r.random()
            d = L.d
            m = L.m
            if x < 0.34:
                n = r.choice((1, 2, 4, 8, 2, 1))
                w = r.random() < 0.3 and n < 4
                L.taste(n, 2800 if w else 150)
                was = f"Taste {n}{' lang' if w else ''}"
            elif x < 0.48:
                n = r.choice(list(IR))
                n = "play" if n == "power" and r.random() < 0.6 else n
                w = 1 if n in ("lauter", "leiser") else r.choice((1, 1, 1, 8))
                L.ir(IR[n], w)
                was = f"IR {n} x{w}"
            elif x < 0.74:
                c = r.choice(
                    [
                        0,
                        1,
                        3,
                        3,
                        4,
                        6,
                        6,
                        7,
                        0x0A,
                        0x0D,
                        0x10,
                        0x13,
                        0x16,
                        0x1B,
                        0x1E,
                        0x1F,
                        0x20,
                        0x21,
                        0x22,
                        0x31,
                        0x32,
                        0x33,
                        0x41,
                        0x42,
                        0x43,
                        0x46,
                        0x48,
                        0x49,
                        0x4F,
                        0x50,
                        0x55,
                        0x5B,
                        0x5C,
                        0x61,
                        0x62,
                        0x71,
                    ]
                )
                b = {
                    0: [r.randrange(100)],
                    3: [r.choice([0, 1, 2, 3, 4, 5, 9, 10])],
                    6: [r.randrange(0x21)],
                    0x0A: [r.randrange(11), *b"Name%d" % i],
                    0x0D: [r.randrange(3), r.randrange(30, 100)],
                    0x10: [r.randrange(4)],
                    0x13: [r.randrange(10)],
                    0x16: [r.choice([0, 15, 90])],
                    0x1B: b"Raum %d" % i,
                    0x1E: "Tïtel mit längerem Text zum Durchlaufen".encode()[: r.randrange(3, 40)],
                    0x1F: b"Interpret",
                    0x22: [r.randrange(2), r.randrange(60)],
                    0x31: [r.randrange(2), r.randrange(24), r.randrange(60)],
                    0x32: [r.randrange(26, 51)],
                    0x33: [r.randrange(2)],
                    0x41: b"Sender",
                    0x42: b"http://a.b/c",
                    0x43: [9],
                    0x46: b"Album",
                    0x48: [r.randrange(3), 0, r.randrange(6), 0, r.randrange(4)],
                    0x55: [r.randrange(2)],
                    0x5B: [r.randrange(2)],
                    0x5C: [r.randrange(2)],
                    0x61: [0],
                    0x62: [1 if r.random() < 0.7 else 0],
                    0x71: [0, r.randrange(0x39), 0, 0x41, 0, 0x42],
                }.get(c, b"")
                L.jitter()
                m.f0(c, *b)
                was = f"F0 {c:02x} " + bytes(b).hex()
            elif x < 0.9:
                a = r.choice(
                    [
                        (0x51, 0x2A),
                        (0x51, 0x2F),
                        (0x51, 0x20),
                        (0x51, 0x22),
                        (0x51, 0),
                        (0x7A, 0),
                        (0x7A, 1),
                        (0x7A, 3),
                        (0xE3, 0),
                        (0xE3, 1),
                        (0xE3, 4),
                        (0x32, 0x30),
                        (0x32, 0x31),
                        (0x32, 0x32),
                        (0x32, 0x33),
                        (0x6A, 0),
                        (0x37, 0x30),
                        (0x9B, 1),
                        (0x9B, 2),
                        (0x9B, 3),
                        (0x9B, 4),
                    ]
                    + ([(0x11, 0x25)] if schwer else [])
                )
                v2 = (
                    r.choice([0x31, 0x32])
                    if a[0] == 0x32
                    else r.choice([0x20, 0x21, 0x30, 0x35, 0x40, 0x42, 0x44, 0x81, 0x82])
                    if a[0] == 0x6A
                    else 0
                )
                L.jitter()
                m.send(1, *a, v2)
                was = f"Meldung {a[0]:02x} {a[1]:02x} {v2:02x}"
            elif x < 0.95:
                b = r.choice(
                    [
                        [7],
                        [0x0B, 1],
                        [0x0B, 0],
                        [0x0C, 1],
                        [0x0C, 0],
                        [0x0E],
                        [0x0F],
                        [0x11, r.randrange(100)],
                        [0x12],
                        [2, 0, r.randrange(100)],
                        [4, 0, r.randrange(100)],
                    ]
                )
                L.jitter()
                m.block(0xF1, b)
                was = "F1 " + bytes(b).hex()
            else:
                p_, b_ = r.choice([("B", 8), ("B", 12)])
                L.jitter()
                d.pin(p_, b_, r.randrange(2))
                was = f"Pin {p_}{b_}"
            L.run(r.choice([900, 1500, 2500, 6000]))
            L.punkt(f"{i} {was}")
        L.run(12000)

    g.__name__ = "zufall_mit_neustart" if schwer else "zufall"
    return g


@szenario()
def zufall_menue(L):
    """zufaelliger Weg durch die Menues; hoch, runter und Auswahl, dazwischen Meldungen des Moduls"""
    r = L.r
    L.ohne = ("Konsole", "I2C1")
    an(L)
    menue_auf(L)
    L.punkt("Menue")
    for i in range(45):
        x = r.random()
        if x < 0.1:
            a = r.choice(
                [
                    (0x32, 0x32, 0x32),
                    (0x32, 0x30, 0x31),
                    (0x6A, 0, 0x30),
                    (0x6A, 0, 0x35),
                    (0x6A, 0, 0x42),
                    (0x51, 0x2A, 0),
                    (0x7A, 3, 0),
                    (0x37, 0x30, 0),
                ]
            )
            L.jitter()
            L.m.send(1, *a)
            was = "Meldung %02x %02x %02x" % a
        elif x < 0.14:
            b = r.choice([[0x20], [0x13, r.randrange(10)], [0x61, 0], [0x34], [0x0B]])
            L.jitter()
            L.m.f0(*b)
            was = "F0 " + bytes(b).hex()
        elif x < 0.2:
            L.taste(1)
            was = "Quelle"
        elif x < 0.23:
            menue_auf(L)
            was = "Menue neu"
        elif x < 0.29:
            n = r.choice(("lauter", "leiser", "play"))
            L.ir(IR[n])
            was = "IR " + n
        else:
            n = r.choice((2, 2, 2, 4, 8, 8, 8))
            L.taste(n)
            was = f"Taste {n}"
        L.run(r.choice([300, 700, 1600]))
        L.punkt(f"{i} {was}")
    L.run(8000)


szenario()(_zufall(0))
szenario()(_zufall(1))
