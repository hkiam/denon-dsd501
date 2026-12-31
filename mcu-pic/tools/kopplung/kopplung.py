#!/usr/bin/env python3
"""kopplung.py -- Denons Modul-Firmware (in Renode) an beiden PIC-Fassungen (im Geraetesimulator).

  kopplung.py --modul VERZEICHNIS [--nur alt|neu] [--auswerten] [grund menues dienste]

Hier spielt nicht unser Skript das Modul, sondern dessen Originalsoftware: startet sie mit dem PIC hoch, versteht sie dessen Rahmen,
beantwortet sie seine Anfragen?  Und verhaelt sie sich mit dem Nachbau genauso wie mit Denons PIC-Firmware?
VERZEICHNIS enthaelt die Teile eines NAND-Auszugs (Namen s. denon/tools/stock_play.py).  Der Auszug enthaelt Geraetedaten: er und alle
Ergebnisse bleiben unter emu/run, das git nicht aufnimmt.  Voraussetzung: tools/build.sh und das Docker-Image renode-denon:1.17.0."""

import argparse, collections, os, re, struct, subprocess, sys

HIER = os.path.dirname(os.path.abspath(__file__))
PIC = os.path.abspath(f"{HIER}/../..")
ROOT = os.path.dirname(PIC)
sys.path[:0] = [f"{PIC}/tools/decomp", f"{ROOT}/emu", f"{ROOT}/tools", f"{ROOT}/denon/tools"]
IR = dict(power=0x403, lauter=0x404, leiser=0x405, play=0x40A, vor=0x40C, quelle=0x430)


class Ablauf:
    """Bedienung als Liste von Zeitpunkten in ms ab Netzanschluss"""

    def __init__(s):
        s.z = []

    def pin(s, t, p, b, v):
        s.z.append((t, f"pin {'ABCDEFG'.index(p)} {b << 1 | v}"))

    def taste(s, t, m, ms=150):
        s.z.append((t - 0.2, f"touch {m}"))
        s.pin(t, "D", 0, 1)
        s.pin(t + 3, "D", 0, 0)
        s.z.append((t + ms, "touch 0"))
        s.pin(t + ms + 0.2, "D", 0, 1)
        s.pin(t + ms + 3.2, "D", 0, 0)

    def power(s, t):
        s.pin(t, "E", 5, 0)
        s.pin(t + 150, "E", 5, 1)

    def bild(s, t):
        s.z.append((t, "bild"))

    def ir(s, t, n):
        from geraet import ircode

        T = 0.432
        lv = 0
        for d in [8, 4] + [x for by in ircode(IR[n]) for b in range(8) for x in (1, 3 if by >> b & 1 else 1)] + [1]:
            s.pin(t, "F", 6, lv)
            t += d * T
            lv ^= 1
        s.pin(t, "F", 6, 1)

    def text(s):
        return "".join(f"{int(t * 1000)} {x}\n" for t, x in sorted(s.z, key=lambda z: z[0]))

    def konsole(s, t, x):
        for i, c in enumerate(x + "\r"):
            s.z.append((t + 5 * i, f"pin 16 {ord(c)}"))


def menues(a, ab):
    """alle Menuepunkte nacheinander oeffnen, darin blaettern und auswaehlen"""
    t = ab
    for n in range(9):
        a.taste(t, 12)
        t += 5600  # lauter und leiser zugleich: Menue ohne Quellenwechsel, also ohne Radiostart
        for _ in range(n):
            a.taste(t, 8)
            t += 400
        a.taste(t, 2)
        t += 2500
        a.bild(t - 100)
        a.taste(t, 8)
        t += 1200
        a.taste(t, 2)
        t += 2500
        a.bild(t - 100)
        for _ in range(3):
            a.taste(t, 1)
            t += 900
        t += 2500
        a.bild(t - 100)
    return t


def dienste(a, ab):
    """Konsole, AUX-Stecker, Neustart des Moduls durch den PIC"""
    t = ab
    a.taste(t, 1)
    t += 3000
    for x in ("32", "checkfirmware"):
        a.konsole(t, x)
        t += 4000
    a.pin(t, "B", 8, 1)
    t += 2000
    a.taste(t, 1)
    t += 2500
    a.pin(t, "B", 8, 0)
    t += 2500
    a.bild(t - 100)
    a.konsole(t, "reset")
    t += 130000
    a.bild(t - 100)
    a.taste(t, 4)
    t += 2000
    a.bild(t - 100)
    return t


def bedienung(a, ab):
    """nach dem Start: lauter, leiser, Quellen, Menue mit Netz und Version, Standby und zurueck"""
    t = ab
    for m in (4, 4, 8, 1, 1, 1, 1):
        a.taste(t, m)
        t += 2500
        a.bild(t - 100)
    a.taste(t, 1, 2800)
    t += 6000
    a.bild(t - 100)
    for m in (2, 8, 8, 1, 8, 2, 8, 1, 1):
        a.taste(t, m)
        t += 2500
        a.bild(t - 100)
    a.ir(t, "lauter")
    t += 2000
    a.ir(t, "play")
    t += 2500
    a.ir(t, "power")
    t += 9000
    a.bild(t - 100)
    a.ir(t, "power")
    t += 12000
    a.bild(t - 100)
    return t


# Original unter leicht anderen Umstaenden (Takte je Interrupt in 1/256, Eingaben spaeter in ms): was dann schon abweicht, ist eine Frage des Takts
KONTROLLE = dict(tempo1=(1090, 0), tempo2=(960, 0), tempo3=(1050, 0), spaeter=(1024, 12))
OHNE_NETZ = (
    "menues",
    "dienste",
)  # ohne Internet bleibt die Modul-Software sonst nach einer Weile in der Update-Suche stehen
ABLAUF = dict(grund=bedienung, menues=menues, dienste=dienste)


def modul_nand(quelle, ziel):
    """NAND wie am Geraet zusammensetzen; liefert die Startstufe der Anwendung"""
    import stock_play as sp
    from zeppelin.fw import bcd

    sp.DUMP = quelle
    nand = bytearray(b"\xff" * 0x8000000)
    for at, n in sp.RAW.items():
        d = open(os.path.join(quelle, n), "rb").read()
        nand[at : at + len(d)] = d
    c = sp.factory_cne()
    nand[0x40000 : 0x40000 + len(c)] = c
    bcd.install(nand, open(os.path.join(quelle, sp.STOCK), "rb").read())
    open(f"{ziel}/nand.bin", "wb").write(nand)
    app = nand[0x240080:0xC40000]
    n = struct.unpack_from("<I", app, 0x28)[0]
    open(f"{ziel}/stage2.bin", "wb").write(app[0x2000 : 0x2000 + n])
    return sp


def lesen(f, bis=1e9):
    """{Kanal: [Inhalt]} mit einem Kanal je Register und Richtung: verschiedene Register duerfen sich im Takt ueberholen"""
    K = collections.OrderedDict()
    z = 0
    for l in open(f):
        t, art, *r = l.rstrip("\n").split(" ", 2)
        r = r[0] if r else ""
        if float(t) > bis:
            break
        if art == ">" and r.startswith("ff 01 00") or art == "<" and r.startswith("leer") or art == "REQ":
            continue
        if art == ">":
            k = "PIC an Modul " + r[6:8] + (" " + r[21:23] if r[6:8] == "f0" else "")
        elif art == "<":
            k = "Modul an PIC " + r[3:5]
        elif art == "KON":
            r = re.sub(
                r"Wait for receiving CNE values\.*\(\d+ sec\)|BCO ready at \(\d+%\)|TPAD>?: ?0x[0-9a-f]+", "", r
            ).strip()  # Zeitangaben und Touch-Meldungen fallen mitten in andere Texte
            if not r:
                continue
            k = "Konsole"
        elif art == "BILD":
            k = "Anzeige"
            z += 1
            r = f"{z}:" + r[:96] + r[176:]  # ohne die laufenden Fortschrittspunkte, wie im Doppellauf
        else:
            k = art
            r = "" if art == "NEUSTART" else r
        K.setdefault(k, []).append(r)
    return K


def vergleich(A, B):
    """[(Kanal, nur in A, nur in B)]; Konsole und Uhrzeit ohne Reihenfolge"""
    o = []
    for k in list(A) + [k for k in B if k not in A]:
        x, y = A.get(k, []), B.get(k, [])
        if x != y:
            x, y = collections.Counter(x), collections.Counter(y)
            o.append((k, list((x - y).elements()), list((y - x).elements())))
    return o


def docker(img, cmd):
    return subprocess.run(
        [
            "docker",
            "run",
            "--rm",
            "-v",
            f"{ROOT}:{ROOT}",
            "-e",
            "DOTNET_TieredPGO=0",
            "--entrypoint",
            "bash",
            img,
            "-c",
            cmd,
        ],
        stdin=subprocess.DEVNULL,
        capture_output=True,
        text=True,
    )


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--modul", required=True)
    ap.add_argument("ablauf", nargs="*", default=["grund"])
    ap.add_argument("--nur")
    ap.add_argument("--auswerten", action="store_true", help="vorhandene Protokolle neu vergleichen")
    ap.add_argument(
        "--verzug", type=int, default=50, help="Laufzeit zwischen PIC und Modul in Mikrosekunden je Richtung"
    )
    ap.add_argument("--start", type=float, default=100)
    a = ap.parse_args()
    a.modul = os.path.expanduser(a.modul)
    if len(a.ablauf) > 1:
        sys.exit(
            max(
                [
                    subprocess.run(
                        [sys.executable, __file__, "--modul", a.modul, n]
                        + ["--verzug", str(a.verzug)]
                        + ["--auswerten"] * a.auswerten
                        + ["--nur", a.nur] * bool(a.nur)
                    ).returncode
                    for n in a.ablauf
                ]
            )
        )
    n = a.ablauf[0]
    print(f"== {n}", flush=True)
    from geraet import Prog, load_words
    from doppellauf import SCHRIFT
    from zemu import rig

    rig.MODELS.append(os.path.relpath(f"{HIER}/PicLauf.cs", rig.RENODE_DIR))
    b = f"{PIC}/build"
    P = dict(
        alt=Prog(f"{b}/work/raw.dis", load_words(f"{PIC}/original/501app_conv_div0002.bin")),
        neu=Prog(f"{b}/dsd501.dis", load_words(f"{b}/dsd501_conv.bin")),
    )
    laeufe = []
    P.update({k: P["alt"] for k in KONTROLLE})
    for w in ("alt", "neu", *KONTROLLE):
        if a.nur and w != a.nur:
            continue
        v = f"{ROOT}/emu/run/kopplung-{n}-{w}"
        os.makedirs(v, exist_ok=True)
        [
            os.remove(f"{v}/{f}")
            for f in ("pic.log", "console.log", "renode.log")
            if not a.auswerten and os.path.exists(f"{v}/{f}")
        ]
        if not a.auswerten:
            sp = modul_nand(a.modul, v)
        open(f"{v}/prog.bin", "wb").write(bytes(P[w].w))
        open(f"{v}/ins.bin", "wb").write(P[w].ins)
        open(f"{v}/flash.bin", "wb").write(b"\x01" + SCHRIFT[1:])
        A = Ablauf()
        tk, sp_ = KONTROLLE.get(w, (1024, 0))
        A.z.append((0, f"tempo {tk}"))
        A.power(400)
        A.bild(a.start * 1000 - 200)
        A.z_ende = ABLAUF[n](A, a.start * 1000 + sp_) - 100 - sp_
        open(f"{v}/ablauf.txt", "w").write(A.text())
        if a.auswerten:
            laeufe.append((w, v, None))
            continue
        e = docker("rust:1.95-bookworm", f"gcc -O2 -shared -fPIC -o {v}/geraet.so {PIC}/tools/decomp/geraet.c")
        if e.returncode:
            raise SystemExit(e.stderr)
        c = [
            f"include @{rig.models_file()}",
            'mach create "cr870"',
            f"machine LoadPlatformDescription @{HIER}/kopplung.repl",
            f'core Patch "{sp.PATCH}"',
            f'core DelayLoops "{sp.DELAYS}"',
            f"nand Load @{v}/nand.bin",
            f"uart1 CreateFileBackend @{v}/console.log true",
            f"core Stage2Image @{v}/stage2.bin",
            "emulation SetGlobalSerialExecution true",
            f'emulation SetGlobalQuantum "{a.verzug / 1e6:.6f}"',
            f"spis.pic Schritt {a.verzug * 500}",
            "core PowerOnAtStart",
            *(["usernet Enabled false"] if n in OHNE_NETZ else []),
            f"spis.pic Starte @{v}",
            f'emulation RunFor "{A.z_ende / 1000 + 1.5:.1f}"',
            "quit",
        ]
        open(f"{v}/boot.resc", "w").write("\n".join(c) + "\n")
        laeufe.append(
            (
                w,
                v,
                subprocess.Popen(
                    [
                        "docker",
                        "run",
                        "--rm",
                        "-m",
                        "1500m",
                        "-v",
                        f"{ROOT}:{ROOT}",
                        "-e",
                        "DOTNET_TieredPGO=0",
                        "--entrypoint",
                        "bash",
                        "renode-denon:1.17.0",
                        "-c",
                        f"cd {v} && renode --disable-xwt --console boot.resc > renode.log 2>&1 < <(tail -f /dev/null)",
                    ],
                    stdin=subprocess.DEVNULL,
                ),
            )
        )
    for w, v, p in laeufe:
        if p:
            p.wait()
        z = open(f"{v}/pic.log").read().splitlines() if os.path.exists(f"{v}/pic.log") else []
        bis = float(z[-1].split()[0]) if z else 0
        print(f"{w}: {len(z)} Zeilen, bis {bis:.0f} s")
        if p and p.returncode or bis < A.z_ende / 1000 - 1:
            raise SystemExit(
                f"ABGEBROCHEN: {w} lief nicht bis zum Ende ({A.z_ende / 1000:.0f} s), s. {v}/renode.log; kein Ergebnis"
            )
    if a.nur:
        return
    for w, v, p in laeufe:
        if os.path.exists(f"{v}/nand.bin"):
            os.remove(f"{v}/nand.bin")
    bis = min(
        [float(z.split()[0]) - 6 for w, v, p in laeufe for z in open(f"{v}/pic.log") if "SPI Timeout" in z] + [1e9]
    )
    if bis < 1e9:
        print(f"  Die Modul-Software antwortet ab {bis + 1:.0f} s nicht mehr; verglichen wird bis dahin")
    A_, N, *T = (lesen(f"{ROOT}/emu/run/kopplung-{n}-{w}/pic.log", bis) for w in ("alt", "neu", *KONTROLLE))
    schlecht = 0
    takt = {}
    for t in T:
        for k, x, y in vergleich(A_, t):
            takt[k] = takt.get(k, collections.Counter()) | (collections.Counter(x) + collections.Counter(y))
    zahl = lambda p: sum(len(v) for k, v in A_.items() if k.startswith(p))
    print(
        f"mit Denons PIC-Firmware {zahl('PIC')} Rahmen an das Modul, {zahl('Modul an')} vom Modul, {zahl('Konsole')} Konsolenzeilen, {zahl('Anzeige')} Bilder"
    )
    for k, x, y in vergleich(A_, N):
        if not x and not y:
            print(f"  Reihenfolge anders: {k}")
            schlecht += k not in takt
            continue
        nr = lambda q: q.split(":")[0] if k == "Anzeige" else q
        e = collections.Counter(map(nr, takt.get(k, {}).elements())) if k in takt else {}
        o = [f"nur {w}: {q[:150]}" for w, L in (("Original", x), ("Nachbau", y)) for q in L if not e.get(nr(q))]
        schlecht += len(o)
        print(
            f"  {k}: {len(x) + len(y)} Abweichungen, davon {len(x) + len(y) - len(o)} auch in den Kontrolllaeufen des Originals"
        )
        [print("     ", q) for q in o[:6]]
    print(f"Kopplung: {schlecht} ungeklaerte Abweichungen")
    sys.exit(schlecht > 0)


if __name__ == "__main__":
    main()
