# 6. Entwicklerhandbuch

## Bauen und Testen

Nötig sind Docker mit dem Image `dsd501-xc16` (`tools/xc16/Dockerfile`), Python 3 und `original/501app_conv_div0002.bin`.

| Befehl | Zweck |
|---|---|
| `tools/build.sh stock` | Original zerlegen und neu linken; muss byte-identisch sein |
| `tools/build.sh` | Firmware bauen |
| `tools/build.sh test [-n N] [Funktion oder Modul …]` | jede Funktion einzeln gegen das Original |
| `tools/build.sh deep [-n N] [Funktion oder Modul …]` | samt Unterfunktionen |

Ausgaben in `build/`: `dsd501_conv.bin` (Updateformat), `dsd501.hex` (für ICSP, ab 0x5000 samt Config-Words, ohne Bootloader), `.elf`, `.map`, `dsd501.dis`, `build.log`.

**So entsteht die Firmware:** `split.py` erzeugt aus dem Original Assembler. Jede Funktion mit eingetragenem Modul in
`config/symbols.csv` wird dort weggelassen, alle Aufrufe binden über den Namen an die C-Fassung. Alles andere läuft als
Original weiter. Zum Schluss prüft der Build die Belegung der Erweiterungsbereiche und führt den Startcode im Emulator
aus (`starttest.py`). 300 Funktionen sind ersetzt, 46 bleiben Assembler (vor allem C-Laufzeit und Startcode).

**Teststand V510 (2026-12-28):** Einzeltest 300 von 300 gleich, Befehlsabdeckung 93,7 %, über 33 000 verschiedene Pfade; Integrationstest
290 von 290 gleich. Verglichen werden auch der Speicherstand bei jedem Unteraufruf und der Inhalt übergebener Puffer und Bilder.

**Wie zuverlässig ist der Test?** Gegenprobe mit 834 absichtlich eingebauten Fehlern (je Funktion bis zu drei: Vergleich, Konstante, Verknüpfung,
fehlende Anweisung). 11 davon ändern das Abbild nicht. Von den übrigen 823 findet der Prüfstand 780 (**95 %**). Die 43 übersehenen sind überwiegend
wirkungslos (überschriebene Startwerte, um eins verschobene Zeitgrenzen, Zweige mit gleichem Ergebnis). Einzelne liegen in seltenen Zweigen, vor allem in
`ui_refresh()`, `link_receive()` und `parse_wifi_list()`. Dort nach Änderungen besonders genau hinsehen.

**Prüfstand geprüft:** `tools/decomp/simtest.py build/work/raw.dis build/dsd501.dis build/work/sim` vergleicht den eigenen Emulator mit
Microchips Simulator `sim30` aus dem XC16-Paket, für jede in den Abbildern vorkommende Rechen-, Lade- und Vergleichsform. Ergebnis: 25 704 Fälle,
alle Rechenergebnisse gleich bis auf eine Schiebeweite über 31 und Zeigerformen, die nur in Datentabellen stehen. Die Flags nach
`div` bildet der Emulator nicht nach; keine Stelle wertet sie aus. Bedingte Sprünge sind enthalten, Aufrufe, Stack- und Table-Befehle nicht.

**Was die Tests nicht zeigen:** Zeitverhalten, Zusammenspiel mit Interrupts und Verhalten am echten Gerät. Gleichheit
heißt außerdem, dass auch die Fehler des Originals enthalten sind.

## Namen

- `g_name`: Bedeutung belegt. `g8_`, `g16_`, `g32_` + Adresse: unbekannt.
- `TXT_…` ASCII-Text, `WTXT_…` UTF-16-Tabelle, beide sind Adressen, keine Zeiger.
- `MEM8(a)`, `MEM16(a)`: Zugriff über eine Adresse. `ADDR(x)`: Adresse eines lokalen Puffers.
- `PIN_HIGH(NAME)`, `PIN_LOW(NAME)`: ein Befehl, unterbrechungssicher.
- `vN`, `tN`, `argN`: lokal, ohne belegte Bedeutung.

Umbenennen: `tools/rename.py g8_3812 g_neuer_name "Beschreibung"`. Das ändert Quellen und `symbols.csv`; danach testen.
`gen.py --force` überschreibt `src/` und darf nicht mehr benutzt werden.

## Regeln für Änderungen

1. **Eigene Variablen** (global oder `static`, auch mit Anfangswert) sind erlaubt, zusammen 512 Bytes. Sie liegen ab 0x3D32
   und werden vor `stock_main()` über `ext_init.s` vorbelegt. Größe: `EXT_RAM_SIZE` in `tools/decomp/stocklib.py`.
2. **Eigene Texte** mit `TXT("…")`, zusammen 580 Bytes: `uart1_puts(TXT("Hallo\r\n"))`. Mehr passt nicht in PSV-Seite 1, und
   PSVPAG steht fest auf 1. Bei Überlauf bricht der Build ab.
3. **Takte erhalten:** `delay()` und `delay_poll()` nicht ohne Zählen ändern. `link`, `link_ctrl`, `dsp` und `bootflag` werden
   mit `-O0` übersetzt, damit die Byteabstände auf SPI1 nicht kürzer werden.
4. **Beide Schleifen pflegen:** `stock_main()` und `system_poll()`.
5. **SPI1 ist geteilt.** Vor jedem Zugriff muss die CS-Leitung der anderen Teilnehmer high sein. Kein Zugriff aus Interrupts.
6. **I2C1** benutzt auch `isr_timer4()`. Eigene Zugriffe mit `g_i2c1_busy` schützen.
7. **Stack:** 2238 Bytes (Original 2750), längster Pfad samt Interrupts rund 1200, Rekursion einfach gezählt (`tools/decomp/stack.py`). `link_dispatch()` hat große
   lokale Puffer; Menüs rufen sich ineinander auf.
8. Soll eine Funktion gleich bleiben: `tools/build.sh test <funktion>`. Bei gewollter Abweichung schlägt der Test fehl;
   das im Commit begründen.

### Rezepte

- **Eigenes Modul:** neue `.c`-Datei in `src/` (wird automatisch gebaut) oder `src/ext.c`; Aufruf in eine vorhandene Funktion
  einbauen, regelmäßige Aufgaben in `system_poll()` **und** `stock_main()` (Regel 4).
- **Neues Fernkommando:** freien Fall in `ui_update.c: handle_remote_command()` ergänzen, mit `sys_command_ack()` quittieren.
  Nummern der Sperrliste (Abschnitt 3.5) eignen sich; einige davon sind schon als Meldungsnummern vergeben.
- **Neue Statusmeldung:** Fall in `ui_refresh()`. `sys_cmd` fasst 260 Bytes, ein Block höchstens 255.
- **Neue Taste oder IR-Code:** `button_push()` bzw. `ir_command()`; Verhalten je Seite beachten.
- **Neuer Zeitgeber:** Zählen in `isr_timer3()`; die Variable als `volatile` im eigenen Modul anlegen (Regel 1).

## Flashen

> **Warnung:** Der Bootloader (0x0000–0x4FFF) liegt nicht vor, und das Bauergebnis enthält nur die Anwendung ab 0x5000.
> Ein Denon-Update lässt ihn unberührt; eine Komplettlöschung über ICSP vernichtet ihn. **Zuerst sichern:**
> [Kapitel 9](09-bootloader-sichern.md). Dort steht auch, was im Notfall bleibt.

1. Zuerst den **ganzen** Baustein über ICSP auslesen und mit `tools/check_dump.py` prüfen. Ist der Leseschutz aktiv, nicht löschen.
   CONFIG1 im Update-Image (3F7F) sagt nur, was dort steht, nicht, was im Baustein eingestellt ist.
2. `build/dsd501.hex` verwenden, nicht `build/obj/link.hex` (dort fehlen die Config-Words). Nur die Seiten ab 0x5000 löschen und
   schreiben, nie „Chip Erase“.
3. Der Weg über das Update-Verfahren (externes Flash, Sprung nach 0x0200) ist *(am Gerät ungeprüft)*. Was der Bootloader
   prüft und wie er sich bei Fehlern verhält, ist unbekannt.
4. Beim ersten Start UART1 mitschreiben. Nach dem Programmieren startet der PIC wegen des Boot-Merkers einmal neu.

## Bekannte Schwächen

Alle stammen aus dem Original und sind unverändert übernommen. Die Liste mit Fundstellen steht in
[Kapitel 7](07-offene-punkte.md). Geplante Abweichungen sammelt [Kapitel 8](08-verbesserungen.md); umgesetzt ist davon nichts.
