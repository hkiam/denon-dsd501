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


def _daten(n, saat=1):
    return bytes(__import__("random").Random(saat).randbytes(n))


def _voll(dsp=2560, pic=2560, modul="1.503", **kw):
    return dict(
        {
            "teile": {
                0x11: dict(version="9.09", daten=_daten(dsp)),
                3: dict(version=modul),
                1: dict(version="05.11", daten=_daten(pic, 2)),
            }
        },
        **kw,
    )


NUR_PIC = dict(
    teile={0x11: dict(version=" 0.01"), 3: dict(version="0.1"), 1: dict(version="05.11", daten=_daten(5000, 3))}
)


def update(L, sek=400):
    """Pruefung abwarten, Angebot annehmen, bis zum Sprung in den Bootloader"""
    an(L)
    L.konsole("checkfirmware\r")
    L.run(45000)
    L.punkt("Angebot")
    L.taste(2)
    L.run(4000)
    L.punkt("Hinweis")
    L.taste(2)
    L.run(3000)
    L.punkt("angenommen")
    for i in range(int(sek / 10)):
        if L.boot or L.fail:
            break
        L.run(10000)
    L.punkt("uebertragen")
    if L.boot and not L.fail:  # der Bootloader muss das unveraenderte Abbild vorfinden
        x = L.m.srv.teile[1]["daten"]
        w = L.d.prog_wort(0x50FE)
        if bytes(L.d.flash[0x300000 : 0x300000 + len(x)]) != x:
            L.fail = "Abbild im externen Flash ist verfaelscht"
        elif w != 0x456:
            L.fail = f"Boot-Merker {w:#x} statt 0x456"


@szenario(server=_voll(modul="2.000"))
def update_alles(L):
    update(L)


@szenario(server=NUR_PIC)
def update_pic(L):
    update(L)


@szenario(server=dict(teile={0x11: dict(version=" 0.01"), 3: dict(version="0.1"), 1: dict(version="05.10")}))
def update_keins(L):
    update(L, 20)


@szenario(
    server=dict(
        NUR_PIC,
        stoerung={
            (1, 1): "summe",
            (2, 1): "summe",
            (2, 2): "summe",
            (3, 1): "kurz",
            (4, 1): "nummer0",
            (5, 1): "laenge",
            (6, 1): "doppelt",
            (8, 1): "fehlt",
        },
    )
)
def update_pic_gestoert(L):
    update(L)


@szenario(server=dict(NUR_PIC, stoerung={(3, 0): "summe"}))
def update_pic_summe_dauernd(L):
    update(L)


@szenario(server=dict(NUR_PIC, stoerung={(2, 0): "nummer0"}))
def update_pic_ungueltig(L):
    update(L)


@szenario(server=dict(NUR_PIC, ab=4))
def update_pic_abbruch(L):
    update(L, 120)


@szenario(server=dict(NUR_PIC, login=2))
def update_anmeldung_abgelehnt(L):
    update(L, 60)


@szenario(server=dict(NUR_PIC, download=2))
def update_download_fehlt(L):
    update(L, 90)


@szenario(server=dict(NUR_PIC, login=0))
def update_server_stumm(L):
    update(L, 150)


def _halten(L, k, ms):
    L.jitter()
    L.m.block(0xF1, [k, 1])
    L.run(ms)
    L.m.block(0xF1, [k, 0])  # NetLink (0B) und WPS (0C) meldet das Modul


@szenario()
def wps_taste(L):
    an(L)
    _halten(L, 0x0C, 200)
    L.run(5000)
    L.punkt("WPS")
    m1(L, 0x6A, 0, 0x30, 7000)
    _halten(L, 0x0C, 200)
    L.run(3000)
    L.punkt("WPS 2")
    m1(L, 0x6A, 0, 0x35, 7000)
    _halten(L, 0x0C, 200)
    L.run(4000)
    L.taste(1)
    L.run(3000)
    L.punkt("abgebrochen")
    _halten(L, 0x0C, 200)
    L.run(3000)
    m1(L, 0x32, 0x32, 0x31, 5000)
    _halten(L, 0x0C, 200)
    L.run(8000)
    L.punkt("mit Kabel")


@szenario()
def netlink_lang(L):
    an(L)
    _halten(L, 0x0B, 4400)
    L.run(3000)
    L.punkt("NetLink")
    m1(L, 0x6A, 0, 0x40, 4000)
    m1(L, 0x6A, 0, 0x44, 4000)
    m1(L, 0x6A, 0, 0x42, 9000)
    _halten(L, 0x0B, 4400)
    L.run(3000)
    m1(L, 0x6A, 0, 0x41, 9000)
    _halten(L, 0x0B, 4400)
    L.run(5000)
    m1(L, 0x11, 0x21, 0, 3000)
    L.taste(1)
    L.run(4000)
    L.punkt("abgebrochen")
    _halten(L, 0x0B, 4400)
    L.run(140000)
    L.punkt("Zeit abgelaufen")


@szenario()
def telnet_frei(L):
    an(L)
    L.jitter()
    L.m.block(0xF1, [0x0B, 1])
    L.m.block(0xF1, [0x0C, 1])
    L.run(9000)
    L.m.block(0xF1, [0x0B, 0])
    L.m.block(0xF1, [0x0C, 0])
    L.run(1500)
    L.punkt("Shell")


@szenario(server=NUR_PIC, loeschzeit=1000)
def update_flash_langsam(L):
    update(L)


@szenario(server=NUR_PIC, loeschzeit=3600000)
def update_flash_defekt(L):
    update(L, 100)


@szenario()
def lange_texte_quellen(L):
    an(L)
    x = bytes(33 + i % 90 for i in range(90))
    for q in (0, 3, 2, 1, 9, 0x0A):
        f0(L, 3, q, ms=2500)
        for c in (0x1E, 0x1F, 0x46):
            f0(L, c, *x, ms=500)
            f0(L, c, *x[:20], ms=500)
    L.m.block(0x40, b"\x03\x01\x01\x03")
    L.run(5000)
    for c in (0x1E, 0x1F, 0x46):
        f0(L, c, *x, ms=500)


@szenario(server=NUR_PIC)
def konsole_pruefen(L):
    """Abbild ueber die Konsole laden und mit dem Zwischenspeicher vergleichen"""
    an(L)
    for t in ("2", "31", "4"):
        L.konsole(t + "\r")
        L.run(4000)
        L.punkt("Konsole " + t)
    x = NUR_PIC["teile"][1]["daten"]
    __import__("ctypes").memmove(__import__("ctypes").addressof(L.d.flash) + 0x300000, x, len(x))
    L.konsole("7\r")
    L.run(15000)
    L.punkt("gleich")
    L.d.flash[0x300123] ^= 1
    L.konsole("7\r")
    L.run(15000)
    L.punkt("verfaelscht")


@szenario(server=_voll())
def konsole_dsp_laden(L):
    an(L)
    for t in ("2", "32", "4", "6"):
        L.konsole(t + "\r")
        L.run(12000)
        L.punkt("Konsole " + t)


@szenario(tasten=2)
def schutzcodes_loeschen(L):
    L.run(400)
    L.power()
    L.run(110000)
    L.punkt("lange gehalten")
    L.d.touch[1] = 0
    L.d.pin("D", 0, 1)
    L.run(3)
    L.d.pin("D", 0, 0)
    L.run(3000)
    L.taste(2, 9000)
    L.run(3000)
    L.punkt("erneut")
    L.taste(1)
    L.run(3000)
    L.punkt("verlassen")


def _sprache(n):
    def g(L):
        """Seiten mit langen Texten: Laufschrift haengt an der Sprache"""
        an(L)
        _halten(L, 0x0C, 200)
        L.run(5000)
        L.punkt("WPS")
        m1(L, 0x6A, 0, 0x30, 9000)
        _halten(L, 0x0C, 200)
        L.run(5000)
        m1(L, 0x6A, 0, 0x35, 30000)
        L.taste(1)
        L.run(3000)
        _halten(L, 0x0B, 4400)
        L.run(6000)
        L.punkt("NetLink")
        m1(L, 0x6A, 0, 0x40, 9000)
        m1(L, 0x6A, 0, 0x42, 2000)
        m1(L, 0x11, 0x21, 0, 2000)
        m1(L, 0x32, 0x32, 0x32, 9000)
        L.punkt("verbunden")
        L.konsole("checkfirmware\r")
        L.run(70000)
        L.punkt("Update-Angebot")
        L.taste(1)
        L.run(3000)
        m1(L, 0x6A, 0, 0x81, 9000)
        m1(L, 0x6A, 0, 0x82, 15000)

    g.__name__ = f"sprache_{n}"
    return g


for _n in range(10):
    szenario(server=_voll(modul="2.000"), modul=dict(cne=dict(Language=str(_n))))(_sprache(_n))


@szenario()
def netlink_erfolglos(L):
    an(L)
    _halten(L, 0x0B, 4400)
    L.run(3000)
    m1(L, 0x6A, 0, 0x42, 2000)
    m1(L, 0x11, 0x21, 0, 140000)
    L.punkt("Zeit abgelaufen")


@szenario(modul=dict(cne=dict(Language="4")))
def netlink_erfolglos_lang(L):
    netlink_erfolglos(L)


def _schutz(a, b):
    def g(L):
        L.run(400)
        L.power()
        L.run(60000)
        L.d.touch[1] = 0
        L.d.pin("D", 0, 1)
        L.run(3)
        L.d.pin("D", 0, 0)
        L.run(14000)
        L.punkt("Anzeige")
        L.taste(2, 9000)
        L.run(9000)
        L.punkt("geloescht")

    g.__name__ = f"schutzcode_{a:02x}_{b:02x}"
    return g


for _a, _b in ((1, 255), (255, 1), (1, 1)):
    szenario(tasten=2, flash=[(0x3E0000, _a), (0x3E0001, _b)])(_schutz(_a, _b))


def _alle_punkte(L):
    """alle Unterpunkte des Hauptmenues oeffnen und lange stehen lassen"""
    an(L)
    L.ohne = ("I2C1",)  # V25
    for n in range(L.von, L.von + 3):
        for k in range(5):
            menue_auf(L)
            for i in range(n):
                L.taste(8)
                L.run(250)
            L.taste(2)
            L.run(1200)
            for i in range(k):
                L.taste(8)
                L.run(250)
            L.taste(2)
            L.run(16000)
            L.punkt(f"{n}/{k}")
            L.taste(2)
            L.run(2500)
            L.punkt(f"{n}/{k} Auswahl")
            for i in range(4):
                L.taste(1)
                L.run(700)
            L.run(2500)


def _punkte(v, zeit):
    def g(L):
        L.von = v
        _alle_punkte(L)

    g.__name__ = f"unterpunkte_{v}{'' if zeit else '_ohne_zeit'}"
    return g


for _v in (0, 3, 6):
    szenario(modul=dict(cne=dict(Country="7")))(_punkte(_v, 1))
    szenario(modul=dict(zeit=False, cne=dict(Country="7", Language="4")))(_punkte(_v, 0))


@szenario(modul=dict(cne=dict(Source="4")))
def usb_leer(L):
    an(L)
    m1(L, 0x7A, 1, 0, 3000)
    L.m.block(0x47, b'<view id="msg"><text id="line0">No Device</text></view>')
    L.run(9000)
    L.punkt("kein Geraet")
    m1(L, 0x7A, 0, 0)
    m1(L, 0x7A, 1, 0, 3000)
    f0(L, 0x48, 0, 0, 0, 0, 0, ms=6000)
    f0(L, 0x48, 0, 0, 5, 0, 1, ms=6000)
    f0(L, 0x48, 1, 0, 0, 0, 0, ms=6000)


@szenario(modul=dict(cne=dict(Source="4", Language="6")))
def usb_leer_lang(L):
    an(L)
    m1(L, 0x7A, 1, 0, 3000)
    L.m.block(0x47, b'<view id="msg"><text id="line0">No Device</text></view>')
    L.run(15000)
    L.punkt("kein Geraet")


@szenario()
def ipod_steuerung(L):
    """Block 40: Uebernahme durch iPod, AirPlay, DLNA aus verschiedenen Zustaenden"""

    def b(*x, ms=2500):
        L.jitter()
        L.m.block(0x40, bytes(x))
        L.run(ms)
        L.punkt("40 " + bytes(x).hex())

    an(L)
    m1(L, 0x7A, 3, 0, 3000)
    b(4, 1, 1, 0)
    b(4, 1, 1, 3)
    b(4, 1, 1, 6, ms=4000)
    f0(L, 3, 3, ms=3000)
    b(4, 1, 1, 1)
    b(4, 1, 1, 3)
    L.ir(IR["power"])
    L.run(12000)
    b(4, 1, 1, 1, ms=9000)
    b(4, 1, 1, 3)
    b(3, 1, 1, 0)
    b(3, 1, 1, 3, ms=5000)
    b(4, 1, 1, 1)
    b(4, 1, 1, 3)
    b(1, 1, 1, 0)
    b(1, 1, 1, 3, ms=5000)
    L.ir(IR["power"])
    L.run(12000)
    b(3, 1, 1, 3, ms=9000)


@szenario()
def pruefmodus(L):
    """Testmodus mit Tasten-, IR- und Schalterrueckmeldung, auch im Menue"""
    an(L)
    for x in ([0x0A, 1], [8, 1], [9, 1]):
        L.m.block(0xF1, x)
        L.run(400)
    for v in (0, 1, 0):
        L.d.pin("B", 12, v)
        L.run(1500)
    L.punkt("Schalter")
    for t in (1, 2, 4, 8):
        L.taste(t)
        L.run(400)
    _halten(L, 0x0B, 200)
    L.run(900)
    _halten(L, 0x0C, 200)
    L.run(900)
    L.power()
    L.run(900)
    L.punkt("Tasten")
    for n in IR:
        L.ir(IR[n])
        L.run(400)
    L.punkt("IR")
    L.m.block(0xF1, [8, 0])
    L.run(300)
    menue_auf(L)
    L.m.block(0xF1, [8, 1])
    L.run(400)
    for v in (1, 0, 1):
        L.d.pin("B", 12, v)
        L.run(1500)
    L.punkt("Schalter im Menue")


@szenario()
def lange_texte(L):
    an(L)
    m1(L, 0x51, 0x2A, 0)
    x = bytes(33 + i % 90 for i in range(90))
    for c in (0x1E, 0x1F, 0x46):
        f0(L, c, *x, ms=3000)
    for n in (69, 70, 71, 39, 38, 37, 36):
        f0(L, 0x1E, *x[:n])
        f0(L, 0x1B, *x[: min(n, 60)])
    f0(L, 0x0D, 2, 120)
    f0(L, 0x0D, 1)
    f0(L, 0x22, 1, 120)
    f0(L, 0, 255)
    f0(L, 0x42, *(b"http://" + x[:32]))
    for c in (0x27, 0xFF):
        L.m.send(1, c, c, c)
        L.run(400)
        L.m.block(c, bytes([c]) * 5)
        L.run(400)
    L.punkt("Ersatzzeichen")


@szenario()
def lauter_werden(L):
    """jede Lautstaerke einmal, mit AirPlay, iPod und DLNA: die Werte fuer das Modul enthalten 27 und FF"""
    an(L)
    for typ, kenn in ((0x2A, 3), (0x2F, 1), (0, 4)):
        L.m.send(1, 0x7A, 3, 0)
        L.run(500)
        L.m.send(1, 0x51, typ, 0)
        L.run(500)
        L.m.block(0x40, bytes([kenn, 1, 1, 3]))
        L.run(4000)
        for v in range(0, 100):
            L.m.f0(0, v)
            L.run(120)
        for v in (0, 39, 40, 99, 100, 215, 216, 217, 239, 240, 255):
            L.m.block(0x40, bytes([kenn, 3, 1, v]))
            L.run(300)
        L.punkt(f"Quelle {kenn}")


@szenario()
def ir_gestoert(L):
    an(L)
    for k in range(40):
        d = L.d
        t = d.t
        lv = 0
        for i in range(L.r.choice([1, 2, 3, 20, 60])):
            d.pin("F", 6, lv, t)
            t += int(4000 * L.r.choice([0.1, 0.43, 0.43, 1.3, 1.7, 2.6, 3.4, 5, 9]))
            lv ^= 1
        d.pin("F", 6, 1, t)
        L.run(300)
    L.punkt("Stoerungen")
    L.ir(IR["lauter"])
    L.run(900)
    L.punkt("danach")
    L.lose = ()


@szenario(stumm=1)
def modul_antwortet_leer(L):
    L.run(400)
    L.power()
    L.run(3000, lambda: L.m.up)
    L.m.q.append(b"\xff")
    L.m.upd()
    L.m.upd = lambda: L.m.line(1 if L.m.up else 0)
    L.run(60000)
    L.punkt("Request ohne Antwort")


def _server_dsp(**k):
    return dict(_voll(dsp=4096, **k))


@szenario(server=_server_dsp(nummer=990))
def update_dsp_ende(L):
    update(L)


@szenario(
    server=dict(
        teile={0x11: dict(version=" 0.01"), 3: dict(version="0.1"), 1: dict(version="05.11", daten=_daten(0xABD, 5))},
        adressen="{0:08x}",
    )
)
def update_adresse_klein(L):
    update(L)


@szenario(
    server=dict(
        teile={0x11: dict(version=" 0.01"), 3: dict(version="0.1"), 1: dict(version="05.11", daten=_daten(0xDEF, 5))},
        adressen="{0:07X}g",
    )
)
def update_adresse_unsinn(L):
    update(L)


@szenario(server=dict(NUR_PIC, stoerung={(i, v): "summe" for i, k in ((1, 39), (2, 30)) for v in range(1, k)}))
def update_takt_am_anschlag(L):
    update(L)


@szenario(server=_voll())
def konsole_bco_laden(L):
    an(L)
    for t in ("2", "33", "4", "6"):
        L.konsole(t + "\r")
        L.run(12000)
        L.punkt("Konsole " + t)


@szenario(flash=[(0, 0)])
def interne_schrift(L):
    an(L)
    m1(L, 0x51, 0x2A, 0)
    f0(L, 0x1E, *"Künstler 日本 mit langem Titel, der laufen muss".encode(), ms=9000)
    f0(L, 0x1F, *"Ωmega".encode(), ms=6000)
    menue_auf(L)
    L.taste(8)
    L.run(3000)
    L.punkt("Menue")


def _zone(v):
    def g(L):
        an(L)
        for z in range(v, v + 9):
            f0(L, 0x32, 26 + z % 25, ms=600)
            L.m.f0(0x33, z & 1)
            L.run(300)
            L.konsole("version\r")
        menue_auf(L)
        L.taste(1)
        L.run(2000)
        for z in range(v, v + 9):
            f0(L, 0x31, 1, 0, 0, ms=1200)
            f0(L, 0x32, 26 + z % 25, ms=600)

    g.__name__ = f"zeitzonen_{v}"
    return g


for _v in (0, 9, 18):
    szenario(modul=dict(cne=dict(TimeZone=str(_v))))(_zone(_v))


@szenario(modul=dict(cne=dict(Country="7", NetworkSetup="0")))
def hinweis_netzstandby(L):
    """EU-Geraet mit abgeschaltetem Netzwerk-Standby: Hinweisseite nach dem Start"""
    an(L)
    L.run(6000)
    L.punkt("Hinweis")
    for t in (4, 8, 4, 2):
        L.taste(t)
        L.run(1200)
        L.punkt(f"Taste {t}")
    for n in ("lauter", "leiser", "play", "power"):
        L.ir(IR[n])
        L.run(3000)
        L.punkt("IR " + n)
    L.run(20000)


@szenario(modul=dict(cne=dict(Country="7", NetworkSetup="0")))
def hinweis_netzstandby_ir(L):
    an(L)
    L.run(6000)
    for n in ("lauter", "leiser", "lauter", "play"):
        L.ir(IR[n])
        L.run(3000)
        L.punkt("IR " + n)
    L.run(9000)


@szenario(modul=dict(cne=dict(Country="7", NetworkSetup="0")))
def hinweis_netzstandby_aus(L):
    an(L)
    L.run(6000)
    f0(L, 0x62, 0, ms=3000)
    L.power()
    L.run(15000)
    L.punkt("aus")


@szenario(server=_voll(modul="2.000"))
def update_angebot_neustart(L):
    an(L)
    L.konsole("checkfirmware\r")
    L.run(20000)
    L.punkt("Angebot")
    L.taste(2)
    L.run(3000)
    L.taste(8)
    L.run(900)
    L.taste(2)
    L.run(4000)
    L.punkt("spaeter")
    m1(L, 0x11, 0x25, 0, 70000)
    L.punkt("Neustart")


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
        L.ohne = ("I2C1",)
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
    L.ohne = ("I2C1",)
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


# ---- Mit Eingriff: Zustaende, die das Original selbst nie herstellt.  Beide Fassungen bekommen dieselben Werte an dieselben Adressen. ----
def setze(L, *av):
    """(Adresse, Wert) als Byte, (Adresse, Wert, 2) als Wort"""
    for a, v, *n in av:
        for i in range(n[0] if n else 1):
            L.d.m[a + i] = v >> 8 * i & 255


@szenario()
def eingriff_h_pruefseite(L):
    """g8_372b = 1 setzt nur menu_audyssey_test(), das niemand aufruft"""
    an(L)
    setze(L, (0x372B, 1))
    L.run(500)
    L.punkt("ein")
    for t in (4, 4, 8, 1, 1, 1, 1, 1, 2, 16):
        L.taste(t)
        L.run(1500)
        L.punkt(f"Taste {t}")
    m1(L, 0x7A, 3, 0)
    L.taste(1)
    L.run(2000)
    L.m.block(0x40, b"\x04\x01\x01\x01")
    L.run(3000)
    L.m.block(0x40, b"\x04\x01\x01\x03")
    L.run(3000)
    L.punkt("iPod")
    for n in ("lauter", "leiser", "play", "power"):
        L.ir(IR[n])
        L.run(900)
    L.taste(4, 3000)
    L.taste(8, 60000)
    L.punkt("gehalten")


def _schlaf(quelle, wert, ipod):
    def g(L):
        """Schlafmodus: sein Zaehler laeuft nur, wenn er schon aktiv ist"""
        an(L)
        L.m.send(1, 0x7A, 3, 0) if ipod else None
        L.run(1500)
        f0(L, 3, quelle, ms=3000)
        if quelle == 9:
            L.m.send(1, 0x51, 0x2A, 0)
            L.m.block(0x40, b"\x03\x01\x01\x03")
            L.run(5000)
        setze(L, (0x3CD8, 5, 2), (0x3CD6, 60000, 2), (0x3A68, wert, 2))
        L.run(3000)
        L.punkt("schlaeft")
        setze(L, (0x3702, 1, 2))
        L.m.block(0x40, b"\x03\x01\x01\x03")
        L.run(6000)
        L.punkt("wach")
        menue_auf(L)
        setze(L, (0x3CD8, 5, 2), (0x3CD6, 60000, 2))
        L.run(3000)
        L.punkt("aus dem Menue")
        setze(L, (0x3A57, 2))
        L.m.block(0x40, b"\x03\x01\x01\x03")
        L.run(6000)

    g.__name__ = f"eingriff_h_schlaf_{quelle}_{wert}"
    return g


for _q, _w, _i in ((0, 1, 1), (0, 2, 1), (3, 0, 0), (9, 0, 0)):
    szenario()(_schlaf(_q, _w, _i))


@szenario()
def eingriff_h_jbconnect(L):
    """button_ext_hold() liefert die Codes 9D und 6C, wird aber nicht aufgerufen"""
    an(L)
    for im_menue in (0, 1):
        if im_menue:
            menue_auf(L)
        for k in (0x9D, 0x6C):
            for i in range(6):
                setze(L, (0x39C2, k, 2), (0x1A76, L.d.m[0x1A76] | 1), (0x36DA, i & 1, 2))
                L.run(37)
            L.run(900)
            L.punkt(f"{im_menue} {k:02x}")
        setze(L, (0x36C6, 1, 2), (0x36DA, 1, 2))
        L.run(900)
        setze(L, (0x36C6, 1, 2))
        L.m.send(1, 0x11, 0x21, 0)
        L.run(12000)
        L.punkt(f"{im_menue} Neustart")


@szenario()
def eingriff_h_zaehler(L):
    """Zaehler, die niemand aufzieht"""
    an(L)
    L.m.send(1, 0x7A, 1, 0)
    f0(L, 3, 0x0A, ms=4000)
    for im_menue in (0, 1):
        if im_menue:
            menue_auf(L)
        for a in (0x382C, 0x3704, 0x3C76, 0x382E):
            setze(L, (a, 0, 2))
            L.run(1500)
            L.punkt(f"{im_menue} {a:x}")
        setze(L, (0x36B6, 1, 2), (0x36C2, 0, 2), (0x36B8, 1, 2), (0x36C4, 0, 2))
        L.run(600)
        L.punkt(f"{im_menue} Textpuffer")


@szenario()
def eingriff_h_dock(L):
    an(L)
    m1(L, 0x7A, 3, 0)
    setze(L, (0x3702, 1, 2))
    m1(L, 0xE3, 0, 0, 4000)
    setze(L, (0x37F2, 1))
    f0(L, 6, 0)
    f0(L, 0x55, 1)
    f0(L, 0x55, 0)


@szenario()
def eingriff_h_lautstaerkewerte(L):
    """Lautstaerken ausserhalb des Bereichs und solche, die als Ersatzzeichen gehen"""
    an(L)
    L.m.send(1, 0x51, 0x2A, 0)
    L.m.block(0x40, b"\x03\x01\x01\x03")
    L.run(5000)
    for v in (0x26, 0x27, 0xFE, 0xFF):
        setze(L, (0x3A54, v), (0x3A55, v), (0x3A6A, v))
        L.taste(4)
        L.run(500)
        L.m.block(0x40, bytes([1, 5, 0, 0]))
        L.run(500)
    for v, m in ((99, 99), (120, 60), (255, 255), (99, 120)):
        setze(L, (0x36D5, v), (0x36D7, m))
        L.taste(4)
        L.run(500)
        L.taste(8)
        L.run(500)
        L.m.block(0x40, bytes([3, 3, 1, 100]))
        L.run(500)
        f0(L, 0x0E)
        L.punkt(f"{v}/{m}")


@szenario(server=dict(NUR_PIC, stoerung={(2, 0): "fehlt"}))
def eingriff_h_paket_verloren(L):
    """V8: Die Zeitgrenze fuer Update-Pakete zaehlt niemand; hier laeuft sie ab"""
    an(L)
    L.konsole("checkfirmware\r")
    L.run(45000)
    L.taste(2)
    L.run(4000)
    L.taste(2)
    L.run(60000)
    L.punkt("haengt")
    for i in range(3):
        setze(L, (0x3C76, 0, 2))
        L.run(4000)
        L.punkt(f"abgelaufen {i}")
    L.m.srv.stoerung = {}
    setze(L, (0x3C76, 0, 2))
    L.run(40000)
    L.punkt("weiter")


@szenario(server=dict(NUR_PIC, stoerung={(1, v): "summe" for v in range(1, 9)}))
def eingriff_h_takt_am_anschlag(L):
    an(L)
    L.konsole("checkfirmware\r")
    setze(L, (0x3C73, 38))
    L.run(45000)
    L.taste(2)
    L.run(4000)
    L.taste(2)
    L.run(150000)
    L.punkt("uebertragen")


# ---- Ablaeufe als Daten: Funde von suche.py --------------------------------------------------------------------
def schritt(L, o):
    """einen Bedienschritt ausfuehren; o = [Art, Werte ..., Wartezeit danach in ms]"""
    k, *a = o
    w = a.pop()
    d, m = L.d, L.m
    if k == "an":
        L.run(400)
        L.power()
        L.run(75000, lambda: 29 < d.m[0x960] < 128)
        L.run(1500)
        m.send(1, 0x32, 0x32, 0x32) if m.net and m.up else None  # einschalten
    elif k == "t":
        L.taste(*a)  # Tastenmaske, Dauer
    elif k == "p":
        L.power(*a)
    elif k == "i":
        L.ir(*a)  # IR-Code, Wiederholungen
    elif k == "m":
        L.jitter()
        m.send(1, *a)  # Kurzantwort
    elif k == "b":
        L.jitter()
        m.block(a[0], a[1].encode("latin1"))  # Block
    elif k == "f0":
        L.jitter()
        m.f0(*bytes.fromhex(a[0]))
    elif k == "f1":
        L.jitter()
        m.block(0xF1, bytes.fromhex(a[0]))
    elif k == "roh":
        L.jitter()
        m.q.append(bytes.fromhex(a[0]))
        m.upd()
    elif k == "k":
        L.konsole(a[0] + "\r")
    elif k == "pin":
        L.jitter()
        d.pin(*a)
    elif k == "nak":
        d.set(1, a[0])  # stumme I2C-Bausteine
    elif k == "dsp":
        d.set(2, a[0])  # DSP antwortet nicht
    elif k == "cne":
        m.cne[a[0]] = a[1]
    elif k == "srv":
        m.srv = __import__("__main__" if hasattr(__import__("__main__"), "Server") else "doppellauf").Server(
            **server(*a)
        )
    elif k == "ram":  # Zeitsprung: Zaehler (Adresse, Bytes) vorstellen
        for i in range(a[1]):
            d.m[a[0] + i] = a[2] >> 8 * i & 255
    elif k != "w":
        raise ValueError(o)
    L.run(w)


def server(art, stoer=0, n=5):
    """Vorgaben fuer den Update-Server: was neuer ist (Bits 1 DSP, 2 Modul, 4 PIC) und welche Stoerung"""
    t = {
        0x11: dict(version="9.09" if art & 1 else " 0.01", daten=_daten(1024 * n - 500)),
        3: dict(version="2.000" if art & 2 else "0.1"),
        1: dict(version="05.11" if art & 4 else "05.10", daten=_daten(512 * n - 100, 2)),
    }
    z = [
        {},
        dict(login=2),
        dict(login=3),
        dict(login=4),
        dict(login=0),
        dict(download=2),
        dict(download=3),
        dict(download=4),
        dict(download=0),
        dict(ab=2),
        dict(teile={}),
        dict(nummer=989),
        dict(nummer=601),
        dict(stoerung={(1, 1): "summe", (2, 1): "summe", (2, 2): "summe", (3, 1): "nummer0"}),
        dict(stoerung={(2, 0): "summe"}),
        dict(stoerung={(2, 0): "nummer0"}),
        dict(stoerung={(2, 1): "kurz"}),
        dict(stoerung={(2, 1): "laenge"}),
        dict(stoerung={(1, 1): "doppelt"}),
        dict(block=60),
    ]
    return dict(dict(teile=t), **z[stoer % len(z)])


def ablauf(start, schritte):
    def g(L):
        L.ohne = ("I2C1",)  # V25: eine Beruehrung kann Zugriffe auf den Verstaerker stoeren
        for i, o in enumerate(schritte):
            if L.boot or L.fail:
                break
            schritt(L, o)
            L.punkt(f"{i} " + " ".join(str(x)[:24] for x in o))

    return g, start


FUNDE = __import__("os").path.join(__import__("os").path.dirname(__import__("os").path.abspath(__file__)), "funde.json")


def _start(k):
    k = dict(k)
    if "server" in k:
        k["server"] = server(*k["server"])
    if "cne" in k:
        k["modul"] = dict(cne=k.pop("cne"))
    return k


def funde_laden(datei=FUNDE, name="fund"):
    if __import__("os").path.exists(datei):
        for i, l in enumerate(x for x in open(datei) if x.strip()):
            f = __import__("json").loads(l)
            SZ[f"{name}_{i:03d}"] = ablauf(_start(f["start"]), f["schritte"])


EINGRIFFE = FUNDE.replace(
    "funde", "eingriffe"
)  # Ablaeufe, die Variablen setzen, um sonst unerreichbaren Code zu durchlaufen
funde_laden()
funde_laden(EINGRIFFE, "eingriff")
