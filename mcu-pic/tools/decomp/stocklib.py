"""stocklib.py -- gemeinsame Basis der Dekompilierungs-Werkzeuge.

Das Denon-Image (501app_conv_div0002.bin, V510) ist eine Bootloader-Anwendung:
Datei-Offset 0 liegt bei Programmadresse 0x5000, das Ende bei 0x2AC00
(einschliesslich der Config-Words).  PA = 0x5000 + Offset/2.
"""

import csv, re

BASE = 0x5000
END = 0x2AC00
CONFIG = 0x2ABF8  # ab hier Config-Bereich


def load_words(path):
    d = open(path, "rb").read()
    if len(d) != (END - BASE) * 2:
        raise SystemExit(f"{path}: unerwartete Groesse {len(d)}")
    return {BASE + i // 2: d[i] | d[i + 1] << 8 | d[i + 2] << 16 for i in range(0, len(d), 4)}


_LINE = re.compile(r"\s*([0-9a-f]+):\t([0-9a-f]{2}) ([0-9a-f]{2}) ([0-9a-f]{2})\s*(?:\t(.*))?$")


def load_dis(path):
    """objdump -d -> {pa: (wort, text)}; Folgeworte haben text None."""
    out = {}
    last = None
    gap = False
    for l in open(path, errors="replace"):
        if l.strip() == "...":
            gap = True
            continue  # von objdump gekuerzte Nullfolge
        m = _LINE.match(l.rstrip("\n"))
        if m:
            t = m[5]
            if t is not None:
                t = re.sub(r"\s+<.*>$", "", t.strip())
                if t.endswith(" ."):
                    t = t[:-1] + "0x" + m[1]  # Sprung auf sich selbst
            pa = int(m[1], 16)
            if gap and last is not None:
                for q in range(last + 2, pa, 2):
                    out[q] = (0, "nop")
            gap = False
            last = pa
            out[pa] = (int(m[2], 16) | int(m[3], 16) << 8 | int(m[4], 16) << 16, t or None)
        elif l.startswith("Disassembly"):
            gap = False
            last = None
    return out


def load_labels(path):
    """Funktionslabels eines objdump-Listings: {name: pa}."""
    return {
        m[2]: int(m[1], 16) for m in (re.match(r"([0-9a-f]+) <_(\w+)>:", l) for l in open(path, errors="replace")) if m
    }


# Erweiterungsbereich im RAM: wird dem Stack am unteren Ende weggenommen
EXT_RAM = 0x3D32
EXT_RAM_SIZE = 0x200
# Eigene Textkonstanten: Rest der PSV-Seite 1 hinter den Daten des Originals
EXT_CONST = 0xFDBC


def load_symbols(path):
    """config/symbols.csv: adresse,name,signatur,c_modul,beschreibung -> dict nach Adresse."""
    out = {}
    with open(path, newline="") as f:
        for r in csv.DictReader(l for l in f if not l.startswith("#")):
            r["addr"] = int(r["addr"], 16)
            if r["addr"] in out:
                raise SystemExit(f"doppelte Adresse {r['addr']:#x}")
            out[r["addr"]] = r
    return out


def target(text):
    """Statisches Sprungziel einer Instruktion oder None."""
    m = re.match(r"(call|rcall|goto|bra)\s+(?:[A-Za-z]+, )?0x([0-9a-f]+)$", text or "")
    return int(m[2], 16) if m else None


def is_end(text):
    """Kein Weiterlauf zur Folgeinstruktion?"""
    return bool(re.match(r"(return|retfie|retlw\S*|reset|goto|bra\s+0x|bra\s+w)", text or ""))
