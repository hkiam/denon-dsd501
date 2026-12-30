# Bauen, testen, ändern

## So entsteht die Firmware

`split.py` zerlegt das Original in Assembler mit Namen. Für jede Funktion, die in `config/symbols.csv` einem C-Modul zugeordnet
ist, tritt der C-Code an ihre Stelle, alles andere läuft als Original weiter. 300 Funktionen sind in C, 46 bleiben Assembler,
vor allem C-Laufzeit und Startcode. Die Firmware ist dadurch jederzeit vollständig.

| Befehl | Zweck | Dauer |
|---|---|---|
| `tools/build.sh stock` | Original zerlegen und neu linken, muss byte-gleich sein | Sekunden |
| `tools/build.sh` | bauen und Startcode prüfen | Sekunden |
| `tools/build.sh test [-n N] [funktion …]` | jede Funktion einzeln gegen das Original | einige Minuten |
| `tools/build.sh deep [-n N] [funktion …]` | Funktionen samt Unterfunktionen | einige Minuten |
| `tools/build.sh lauf [-s N] [-v] [szenario …]` | ganze Firmware im simulierten Gerät | rund 1 Minute je Saat |

Ergebnis in `build/`: `dsd501.hex` für ICSP, `dsd501_conv.bin` im Update-Format, `dsd501.dis` zum Nachlesen.

## Was die Tests zeigen

| Test | Ergebnis | Findet |
|---|---|---|
| Einzeltest | 300 von 300 gleich, 94 % der Befehle erreicht | Logikfehler in einer Funktion |
| Integrationstest | 290 von 290 gleich | falsche Übergaben zwischen Funktionen |
| Doppellauf | 64 Szenarien × 3 Saaten gleich, 56 % der Befehle erreicht | Fehler bei Start, Zeitverhalten, Interrupts und Zusammenspiel |

**Einzel- und Integrationstest** führen beide Fassungen in einem PIC24-Emulator (`emu.py`) mit gleichem Startzustand aus und
vergleichen Registerzugriffe, Aufrufe, Speicher und Rückgabewert. Der Emulator selbst ist gegen Microchips `sim30` geprüft (`simtest.py`).

**Der Doppellauf** startet beide Firmwares ab Reset in einem taktgenauen Modell des Geräts (`geraet.c`): Modul, DSP, Verstärker,
Touch, Uhr, Flash, Anzeige, Fernbedienung, mit echten Interrupts. Verglichen wird alles, was nach außen geht, und nach jedem
Schritt der gesamte Variablenspeicher. Die Abläufe stehen in `szenarien.py`; eine „Saat“ verschiebt die Eingaben zeitlich.
Weicht etwas ab, läuft das Original mit leicht verändertem Tempo noch einmal. Zeigt es dann dasselbe Verhalten, zählt die
Abweichung als reine Taktfrage und wird als solche ausgewiesen.

**Wie gut sind die Tests?** `tools/decomp/gegenprobe.py` baut absichtlich Fehler ein. Von 823 wirksamen fand der Einzeltest 95 %.
Übersehen wurden meist folgenlose Änderungen; schwächer geprüft sind `ui_refresh()`, `link_receive()` und `parse_wifi_list()`.
Der Doppellauf allein findet deutlich weniger, weil viele Zweige in keinem Szenario vorkommen. Er ergänzt den Einzeltest, ersetzt ihn aber nicht.

**Was sie nicht zeigen:** das Verhalten am echten Gerät. Das Gerätemodell beruht auf Datenblättern und dem PIC-Code. Im
Doppellauf fehlt noch die Übertragung von Updates. Und „gleich“ heißt: samt den [Fehlern des Originals](fehler.md).

## Den Code lesen

| Schreibweise | Bedeutung |
|---|---|
| `g_name` | Variable, deren Bedeutung belegt ist |
| `g8_3812`, `g16_…`, `g32_…` | Variable an dieser RAM-Adresse, Bedeutung unbekannt |
| `vN`, `tN`, `argN` | lokal, Bedeutung unbekannt |
| `TXT_…`, `WTXT_… + g_language * n` | Texte im Programmspeicher, ASCII bzw. UTF-16 je Sprache. Das sind Adressen, keine Zeiger |
| `MEM8(a)`, `MEM16(a)` | Zugriff auf eine Adresse |
| `STR_EQ(a, b)`, `TEXT_AT(p, "…")` | Textvergleiche |
| `PIN_HIGH(NAME)`, `PIN_LOW(NAME)` | Ausgang schalten, ein einziger Befehl |
| `reg_write(REG_DRC, DRC_NEXT, 0)` | Kommando ans Modul |

Bedeutung gefunden? `tools/rename.py g8_3812 g_neuer_name "Beschreibung"` ändert alle Stellen.

## Etwas ergänzen

- **Code:** neue `.c`-Dateien in `src/` werden mitgebaut, `ext.c` ist als Anfang gedacht. Frei sind gut 20 KB von 226 KB.
- **Variablen:** normal anlegen, auch mit Anfangswert. Zusammen höchstens 512 Bytes.
- **Texte:** `uart1_puts(TXT("Hallo\r\n"))`, zusammen höchstens 580 Bytes.
- **Regelmäßige Aufgaben:** in `stock_main()` **und** `system_poll()` einhängen.
- **Fernkommando:** freier Fall in `handle_remote_command()`, Quittung mit `sys_command_ack()`.
- **Statusmeldung:** Fall in `ui_refresh()`, höchstens 255 Bytes je Block.
- **Taste, IR-Code:** `button_push()`, `ir_command()`.

Der Build bricht ab, wenn einer der Bereiche überläuft. Bewusst geänderte Funktionen schlagen im Test fehl; alle anderen müssen gleich bleiben.

## Worauf man achten muss

1. **Takte.** `isr_timer2()` muss genau 21 Takte brauchen, sonst ändert sich das Tempo des ganzen Geräts. Auch `delay()`,
   `LOOP_PAUSE` und `DSP_WAIT` sind eingemessen. Nach Änderungen `timing.py` und den Doppellauf bemühen. Zeitkritische Module
   werden mit `-O0` übersetzt (Liste `SLOW` in `build.sh`), so wie das Original.
2. **SPI1 ist geteilt** zwischen Modul, DSP und Flash. Nicht aus Interrupts benutzen.
3. **I2C1** benutzt auch `isr_timer4()`. Eigene Zugriffe mit `g_i2c1_busy` sperren.
4. **Stack:** 2238 Bytes, davon rechnerisch höchstens 1700 belegt (`stack.py`), im Doppellauf rund 1100. `link_dispatch()` hat große
   lokale Puffer, und Menüs rufen sich ineinander auf.
5. **Eigene Texte und Konstanten** müssen in PSV-Seite 1 liegen, `PSVPAG` steht fest auf 1.
