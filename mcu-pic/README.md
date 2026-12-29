# mcu-pic — Ersatz-Firmware für den Begleit-PIC des Denon DSD-501

> **Status: derzeit nicht verwendet und nicht gebraucht.** Das Projekt behält bewusst die **Original-PIC-Firmware**
> (siehe Haupt-`README.md`, Abschnitt „Wie es funktioniert"). Dieser Nachbau ist dokumentiert und aufgehoben, weil
> er **in Zukunft** nützlich sein könnte (z. B. Timeouts gegen Hänger oder zusätzliche Funktionen am PIC). Flashen
> braucht ICSP-Hardware und vorher eine Bootloader-Sicherung. Die Original-Denon-Firmware (`original/`) und der
> Build-Ausgabeordner (`build/`) sind **nicht** in diesem öffentlichen Repo enthalten; `original/` ist Denons
> Eigentum und muss aus dem eigenen Gerät gewonnen werden.

Zielbaustein: **PIC24FJ256GA106**. Ziel: die Original-Firmware **V510** (`501app_conv_div0002`) vollständig ersetzen
und danach erweitern können.

## Vorgehen
1. `tools/build.sh stock` zerlegt das Original in symbolischen Assembler und linkt es neu. Ergebnis:
   **byte-identisch** mit dem Original.
2. Funktionen werden durch C in `src/` ersetzt. An der Originaladresse bleibt nur `goto _name`; alles nicht
   Ersetzte läuft als Original-Assembler weiter. Die Firmware ist dadurch jederzeit vollständig.
3. `tools/build.sh test` führt Original- und C-Funktion in einem PIC24-Emulator mit gleichen Startzuständen aus
   und vergleicht SFR-Zugriffe, Aufrufe samt Argumenten und Pufferinhalten, RAM bei jedem Aufruf und Rückgabewert.

```
tools/build.sh                 # Firmware bauen -> build/dsd501_conv.bin
tools/build.sh stock           # Original neu linken und vergleichen
tools/build.sh test [-n N] [funktion|modul ...]   # jede Funktion einzeln gegen das Original
tools/build.sh deep [-n N] [funktion|modul ...]   # samt Unterfunktionen (Integrationstest)
```
Voraussetzungen: Docker-Image `dsd501-xc16` (`tools/xc16/Dockerfile`), Python 3, `original/501app_conv_div0002.bin`.
Die ältere V508 (`div0001`) liegt nur zum Vergleich bei; Unterschiede und eigene Änderungen: `CHANGELOG.md`.

## Aufbau
```
src/*.c                 C-Quellen nach Modulen; das ist die gepflegte Quelle
src/fw.h                Makros (MEM8, STR_EQ, TEXT_AT, PIN_HIGH, link_send ...), bindet die folgenden ein:
src/regs.h              Modulregister, DRC-Kommandos, Seiten, Quellen, IR-Codes, Anschluesse
src/globals.h           Variablen an ihren Originaladressen
src/texts.h             Texte im Programmspeicher
src/functions.h         Prototypen
config/symbols.csv      Adresse, Name, Signatur und C-Modul jeder Funktion; leeres Modul = bleibt Assembler
tools/rename.py         Variable oder Funktion ueberall umbenennen
tools/decomp/           split.py (Zerlegung), difftest.py + deeptest.py (Pruefstand), simtest.py (Emulator
                        gegen Microchips sim30), starttest.py, timing.py, stack.py,
                        gen.py + decomp.py + pretty.py + style.py (einmaliger Bootstrap)
CHANGELOG.md            Unterschiede V508/V510 und eigene Änderungen
tools/check_dump.py     ICSP-Auszug pruefen, Bootloader herausziehen
tools/notfall_image.py  Abbild ohne Bootloader (nur Notfall)
docs/                   Dokumentation: Aufbau, Schnittstellen, Register, Abläufe, Entwicklerhandbuch
re/70-...md             belegte Hardware-Fakten und Regeln fuer Aenderungen
re/00 … 60, 99          aeltere Notizen, in Teilen widerlegt (siehe re/70)
```
`gen.py --force` ueberschreibt `src/` und verwirft alle Handaenderungen. Nicht mehr benutzen.

## Den Code lesen
- `g_name` ist eine Variable mit belegter Bedeutung, `g8_3812` eine noch unbenannte (8 Bit an Adresse 0x3812).
  Bedeutung gefunden? `tools/rename.py g8_3812 g_neuer_name "Beschreibung"`.
- Texte stehen als `TXT_...` (ASCII) und `WTXT_... + g_language * n` (UTF-16, eine Tabelle je Sprache).
- Adressen im RAM sind Zahlen (`text_buf`, `SOURCE_NAME(g_source)`), Zugriff ueber `MEM8(adresse)`.
- `STR_EQ(a, b)`: Texte gleich. `TEXT_AT(p, "id=\"ar")`: steht ab p dieser Text?
- `reg_write(REG_DRC, DRC_NEXT, 0)`: Kommando an das Modul. `PIN_HIGH(AMP_ENABLE)`: Ausgang schalten.
- `vN`, `tN`, `argN` sind lokale Namen ohne belegte Bedeutung.

## Erweitern
Neue `.c`-Dateien in `src/` werden automatisch mitgebaut; `src/ext.c` ist als Startpunkt gedacht.
- **Variablen** (global oder `static`, auch mit Anfangswert) sind erlaubt: 512 Bytes, vom unteren Ende des Stacks
  abgezweigt. Größe: `EXT_RAM_SIZE` in `tools/decomp/stocklib.py`; danach `stack.py` prüfen.
- **Eigene Texte:** `uart1_puts(TXT("Hallo\r\n"))`, zusammen 580 Bytes.
- **Code:** mehrere tausend Worte frei. Der Aufruf wird einfach in die passende vorhandene Funktion eingebaut,
  regelmäßige Aufgaben z. B. in `system_poll`.
- Bewusst geänderte Funktionen schlagen in `build.sh test` fehl; das ist dann erwartet. Alle übrigen müssen
  weiterhin äquivalent sein.
- Der Build prüft jedes Mal die Belegung und führt den Startcode im Emulator aus.

## Grenzen
- Geprüft wird statisch und im Emulator, **nicht am Gerät**. Zeitverhalten und Interrupt-Zusammenspiel prüft der
  Test nicht: C-Code läuft schneller als das unoptimierte Original.
- **`delay()`** hängt direkt am erzeugten Code und muss gleich viele Takte je Durchlauf brauchen (siehe re/70).
- Der Bootloader (`0x0000–0x4FFF`) liegt nicht vor. Vor dem ersten Flashen sichern: `docs/09-bootloader-sichern.md`.
- Die Firmware bleibt vorerst vollständig beim Original; Verbesserungen sammelt `docs/08-verbesserungen.md`.
