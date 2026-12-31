#!/usr/bin/env bash
# build.sh -- DSD-501-MCU-Firmware bauen (Vorlage: Original V510 = div0002) (XC16 im Docker-Image dsd501-xc16).
#
#   tools/build.sh stock    Original neu linken; Ergebnis muss byte-identisch sein
#   tools/build.sh          Firmware aus src/*.c + restlichem Original-Assembler
#   tools/build.sh test [-n LAEUFE] [name|modul ...]   bauen und Differenztest
#
#   tools/build.sh deep [-n LAEUFE] [name|modul ...]   bauen und Integrationstest
#   tools/build.sh gezielt [-n LAEUFE] [--probe] [funktion ...]   Auswerter und Empfaenger mit aufgebauten Eingaben
#   tools/build.sh suche [-m MINUTEN] [--neu]   Ablaeufe suchen, die neuen Code erreichen (tools/decomp/funde.json)
#   tools/build.sh laufprobe [-n FEHLER] [--nach]   Doppellauf mit eingebauten Fehlern messen
#   tools/build.sh lauf [-s SAATEN] [-v] [szenario ...]   bauen und Doppellauf im simulierten Geraet (tools/decomp/doppellauf.py)
#
# Ausgabe: build/dsd501_conv.bin (Updateformat, App-Basis 0x5000), dsd501.hex (ICSP, samt Config-Words), .elf, .map
# Fuer Zwischenstaende: ROOT=<verzeichnis mit src/ und config/>.
set -euo pipefail
HERE="$(cd "$(dirname "$0")/.." && pwd)"
ROOT="${ROOT:-$HERE}"; IMG="${XC16_IMAGE:-dsd501-xc16}"; MCU=24FJ256GA106
BIN="$HERE/original/501app_conv_div0002.bin"; W="$HERE/build/work"; O="$ROOT/build"; [ "$ROOT" = "$HERE" ] || O="$ROOT/out"
D="$HERE/tools/decomp"; MODE="${1:-fw}"; [ $# -gt 0 ] && shift
[ -f "$BIN" ] || { echo "Es fehlt $BIN (Denons Original-Firmware, s. README.md)"; exit 1; }
mkdir -p "$W" "$O/obj"
xc() { docker run --rm --network none --platform linux/amd64 -v "$HERE":/work -w /work "$IMG" bash -euc "$1"; }
rel() { python3 -c 'import os,sys;print(os.path.relpath(sys.argv[1],sys.argv[2]))' "$1" "$HERE"; }

# 1) Einmalig (und nach jeder Aenderung an diesem Skript): Original disassemblieren, Linkerskript auf App-Basis umstellen
if [ ! -s "$W/raw.dis" ] || [ ! -s "$W/app.gld" ] || [ "$HERE/tools/build.sh" -nt "$W/app.gld" ] || [ "$BIN" -nt "$W/raw.dis" ]; then
  python3 - "$BIN" "$W/raw.s" <<'PY'
import sys
d = open(sys.argv[1], 'rb').read()
with open(sys.argv[2], 'w') as f:
    f.write('.section stock,code,address(0x5000)\n')
    for i in range(0, len(d) - 16, 4): f.write('.pword 0x%06x\n' % (d[i] | d[i+1] << 8 | d[i+2] << 16))
PY
  xc "cd build/work; xc16-gcc -mcpu=$MCU -c raw.s -o raw.o; xc16-objdump -d raw.o > raw.dis
      sed 's/ORIGIN = 0x200, *LENGTH = 0x2A9F8/ORIGIN = 0x5000, LENGTH = 0x25BF8/' /opt/microchip/xc16/v2.10/support/PIC24F/gld/p$MCU.gld > app.gld
      grep -q 'ORIGIN = 0x5000' app.gld"
fi
LD="-mcpu=$MCU -nostartfiles -nostdlib -T build/work/app.gld -Wl,--no-data-init,--no-ivt,--no-isr,--no-handles,-D__CORESIDENT"

if [ "$MODE" = stock ]; then
  python3 "$D/split.py" "$BIN" "$W/raw.dis" "$ROOT/config/symbols.csv" "$W/stock.s" --stock
  xc "xc16-gcc -mcpu=$MCU -c build/work/stock.s -o build/work/stock.o; xc16-gcc $LD build/work/stock.o -o build/work/stock.elf | grep -v ^Info || true; xc16-bin2hex build/work/stock.elf"
  exec python3 "$HERE/tools/mkconv.py" "$W/stock.hex" "$W/stock.bin" --compare "$BIN"
fi

# 2) Rest-Assembler, C-Module, Link.  Eigene Variablen (.data/.bss) kommen in den Erweiterungsbereich des
#    RAM, eigene Texte (.const) ans Ende der PSV-Seite 1, denn PSVPAG steht fest auf 1.
read -r XRAM XLEN CONST CLEN <<<"$(python3 -c "import sys;sys.path.insert(0,'$D');from stocklib import *;print(hex(EXT_RAM),hex(EXT_RAM_SIZE),hex(EXT_CONST),hex(0x10000-EXT_CONST))")"
sed "s/^\( *data *(a!xr) *: ORIGIN = \)0x800, *LENGTH = 0x4000/\1$XRAM, LENGTH = $XLEN/; s/^__DATA_BASE = .*/__DATA_BASE = $XRAM;/; s/^__DATA_LENGTH = .*/__DATA_LENGTH = $XLEN;/; s/^  usercode :$/  .const $CONST : AT($CONST) { *(.const); } >program\n  usercode :/" "$W/app.gld" > "$O/ext.gld"
LDF="-mcpu=$MCU -nostartfiles -nostdlib -T $(rel "$O")/ext.gld -Wl,--data-init,--no-ivt,--no-isr,--no-handles,-D__CORESIDENT"
python3 "$HERE/tools/gen_addr.py" "$ROOT/src"
RO="$(rel "$O")"; RS="$(rel "$ROOT/src")"
python3 "$D/split.py" "$BIN" "$W/raw.dis" "$ROOT/config/symbols.csv" "$O/rest.s"
# SLOW: mit -O0 wie im Original, damit Interrupts, Busse und Zeichnen gleich viele Takte brauchen (s. timing.py, doppellauf.py).
CF="-mcpu=$MCU -O1 -std=gnu99 -Wall -Wno-unused-variable -Wno-main -mlarge-code -mlarge-data -mno-pa -fno-inline -fno-ipa-pure-const -fno-strict-aliasing -fno-toplevel-reorder -ffunction-sections -Wa,-g"
xc "rm -f $RO/obj/*.o; xc16-gcc -mcpu=$MCU -c $RO/rest.s -o $RO/obj/00rest.o
    SLOW=\" link link_ctrl dsp bootflag timers ir amp oled extflash ui_views \"
    for f in $RS/*.c; do case \"\$SLOW\" in *\" \$(basename \$f .c) \"*) X=-O0;; *) X=;; esac; xc16-gcc $CF \$X -I$RS -c \$f -o $RO/obj/\$(basename \$f .c).o; done
    for f in $RS/*.s; do xc16-gcc -mcpu=$MCU -c \$f -o $RO/obj/\$(basename \$f .s).o; done
    xc16-gcc $LDF -Wl,-Map=$RO/dsd501.map $RO/obj/*.o -o $RO/dsd501.elf | grep -v ^Info || true
    xc16-objdump -h $RO/dsd501.elf | grep -vE ' stock_| \\.text' > $RO/sections.txt
    xc16-bin2hex $RO/dsd501.elf; xc16-objdump -d $RO/dsd501.elf > $RO/dsd501.dis" 2>&1 | tee "$O/build.log" | grep -E 'error|Error|FEHLER|undefined|overflow' | head -40 || true
[ -s "$O/dsd501.hex" ] && ! grep -qE '\berror:|FEHLER|undefined reference|Link Error' "$O/build.log" || { echo "Build fehlgeschlagen, s. $O/build.log"; exit 1; }
python3 - "$O/sections.txt" "$XRAM" "$XLEN" "$CONST" <<'PY'
import re, sys
ram, rlen, const = (int(x, 16) for x in sys.argv[2:5]); u = {'ram': 0, 'const': 0}
for l in open(sys.argv[1]):
    m = re.match(r'\s*\d+ (\.\S+)\s+([0-9a-f]{8})\s+([0-9a-f]{8})', l)
    if not m or not int(m[2], 16): continue
    n, size, at = m[1], int(m[2], 16), int(m[3], 16)
    if n.startswith('.const'):
        if at < const or at + size > 0x10000: sys.exit(f'FEHLER: eigene Texte passen nicht in die PSV-Seite ({size} von {0x10000 - const} Bytes)')
        u['const'] += size
    elif re.match(r'\.n?(data|bss)', n):
        if at < ram or at + size > ram + rlen: sys.exit(f'FEHLER: {n} liegt ausserhalb des Erweiterungsbereichs')
        u['ram'] += size
print(f"Erweiterungen: {u['ram']} von {rlen} Bytes RAM, {u['const']} von {0x10000 - const} Bytes Texte belegt")
PY
mv "$O/dsd501.hex" "$O/obj/link.hex"          # Linkerausgabe ohne Config-Words: nicht zum Flashen
python3 "$HERE/tools/mkconv.py" "$O/obj/link.hex" "$O/dsd501_conv.bin" --icsp "$O/dsd501.hex"
python3 "$D/starttest.py" "$BIN" "$W/raw.dis" "$O/dsd501.dis" "$ROOT/config/symbols.csv"
[ "$MODE" = test ] && exec python3 "$D/difftest.py" "$BIN" "$W/raw.dis" "$O/dsd501.dis" "$ROOT/config/symbols.csv" "$@"
[ "$MODE" = deep ] && exec python3 "$D/deeptest.py" "$BIN" "$W/raw.dis" "$O/dsd501.dis" "$ROOT/config/symbols.csv" "$@"
[ "$MODE" = lauf ] && exec python3 "$D/doppellauf.py" "$BIN" "$W/raw.dis" "$O/dsd501.dis" "$O/dsd501_conv.bin" "$@"
[ "$MODE" = gezielt ] && exec python3 "$D/gezielt.py" "$BIN" "$W/raw.dis" "$O/dsd501.dis" "$O/dsd501_conv.bin" "$ROOT/config/symbols.csv" "$@"
[ "$MODE" = laufprobe ] && exec python3 "$D/laufprobe.py" "$BIN" "$W/raw.dis" "$O/dsd501.dis" "$O/dsd501_conv.bin" "$ROOT/config/symbols.csv" "$@"
[ "$MODE" = suche ] && exec python3 "$D/suche.py" "$BIN" "$W/raw.dis" "$@"
exit 0
