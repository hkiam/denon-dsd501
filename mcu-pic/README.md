# Nachbau der PIC-Firmware

Im Denon DSD-501 steuert ein PIC24FJ256GA106 alles außer Netzwerk und Streaming: Versorgung, Verstärker, DSP, Anzeige, Tasten und
Fernbedienung. Hier liegt seine Firmware als lesbarer C-Code, zurückgewonnen aus Denons Version **V510**.

**Stand:** Der Nachbau verhält sich in den Tests wie das Original, auch im Simulator des ganzen Geräts und zusammen mit Denons
Modul-Firmware. **Auf einem echten
Gerät ist er nie gelaufen.** Das Projekt braucht ihn derzeit nicht, der Original-PIC bleibt im Gerät. Nützlich ist er

- als Nachschlagewerk: So spricht der PIC mit dem Netzwerkmodul,
- als Grundlage, falls der PIC einmal mehr können oder Fehler verlieren soll.

## Reifegrad

Als Nachbau weit, als Firmware für ein echtes Gerät ein Laborprototyp.

| Bereich | Stand |
|---|---|
| Logik | 300 von 300 Funktionen im Test gleich dem Original |
| Zusammenspiel | 846 von 848 Abläufen im Simulator gleich, die zwei übrigen hängen vom genauen Zeitpunkt ab und sind erklärt |
| Zeitverhalten | nicht taktgleich; Folgen am echten Gerät offen |
| Protokoll | Denons Modul-Firmware läuft im Emulator mit dem Nachbau genauso wie mit dem Original |
| Firmware-Update | Übertragung und Störungen im Simulator gleich; der Bootloader danach ist unbekannt |
| Echte Hardware | nie erprobt |
| Flashen und Rückweg | Bootloader nicht gesichert, Ablauf unerprobt |
| Robustheit | wie das Original, samt seinen [Fehlern](docs/fehler.md) |

Wie das geprüft wurde und wo die Grenzen liegen, steht in [testen.md](docs/testen.md). 46 Funktionen und die Daten stammen weiterhin aus
Denons Datei. Im Gerät brächte der Nachbau heute keinen Vorteil, nur Risiko.

Vor einem Einsatz nötig: Bootloader und externes Flash sichern, Rückweg zum Original durchspielen, Ersttest auf einem Ersatzgerät mit
abgeklemmten Lautsprechern, danach Dauerbetrieb mit Standby, Netzausfall und Schutzabschaltung.

## Dokumentation

| Datei | Inhalt |
|---|---|
| [protokoll.md](docs/protokoll.md) | SPI-Protokoll zwischen PIC und Modul |
| [register.md](docs/register.md) | alle Register und Kommandos |
| [hardware.md](docs/hardware.md) | Bausteine, Pins, Speicher, Takt, Konsole |
| [ablaeufe.md](docs/ablaeufe.md) | Start, Standby, Quellen, Menüs, Tastenkombinationen, Update, Schutz |
| [entwickeln.md](docs/entwickeln.md) | bauen, Code lesen, ändern |
| [testen.md](docs/testen.md) | Vergleich mit dem Original: Tests, Ergebnisse, Grenzen |
| [fehler.md](docs/fehler.md) | bekannte Fehler des Originals, offene Fragen |
| [versionen.md](docs/versionen.md) | Unterschiede zwischen V508 und V510 |
| [flashen.md](docs/flashen.md) | **vor jedem Flashen lesen:** Bootloader sichern |

## Bauen

Nötig sind Docker, Python 3, ein C-Compiler (`cc`) für den Simulator und Denons Original-Firmware. Die gehört Denon und liegt
nicht im Repo. Die Datei `501app_conv.bin` für „division“ 0002 kommt nach `original/501app_conv_div0002.bin`; Prüfsumme in
[versionen.md](docs/versionen.md), Bezugsquelle in
[machbarkeit-und-roadmap.md](../firmware/machbarkeit-und-roadmap.md).

```sh
docker build --platform linux/amd64 -t dsd501-xc16 tools/xc16/   # einmalig, Microchip XC16

tools/build.sh stock    # Original zerlegen und neu linken: muss byte-gleich sein
tools/build.sh          # Firmware bauen -> build/dsd501.hex, build/dsd501_conv.bin
tools/build.sh test     # jede Funktion einzeln gegen das Original
tools/build.sh lauf     # beide Firmwares im simulierten Gerät
```

## Aufbau

| Pfad | Inhalt |
|---|---|
| `src/*.c` | der Quelltext, nach Aufgaben getrennt: `system.c` Hauptschleife und Standby, `link*.c` Modul, `ui_update.c` Meldungen und Fernkommandos, `menu*.c` Menüs, `ui_views.c` und `oled.c` Anzeige, `amp.c`, `dsp.c`, `ir.c`, `buttons.c` … |
| `src/regs.h`, `globals.h`, `texts.h` | Register und Pins, Variablen, Texte |
| `config/symbols.csv` | Adresse, Name und Modul jeder Funktion |
| `tools/build.sh` | Bau und alle Tests |
| `tools/decomp/` | Zerlegung, Emulator, Gerätesimulator (`geraet.c`), Tests |
| `tools/kopplung/` | der simulierte PIC an Denons Modul-Firmware |
| `tools/check_dump.py`, `notfall_image.py` | ICSP-Auszug prüfen; Abbild ohne Bootloader |
| `tools/check_docs.py` | prüft die Doku gegen den Quelltext |

Die ersten Analysenotizen und der einmal benutzte Dekompiler sind nicht mehr dabei; sie stehen in der Git-Historie bis `9ecf762`.
