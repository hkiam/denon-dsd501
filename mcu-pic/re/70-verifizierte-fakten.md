# 70 — Verifizierte Fakten (ersetzt widersprechende Aussagen in 00–60 und 99)

## Vorlage
Adressen in dieser Datei gelten für **V510** (`div0002`). Unterschiede zu V508: `CHANGELOG.md`.

## Speicher
- Das Image ist eine **Bootloader-Anwendung ab PA `0x5000`** (Datei-Offset = (PA − 0x5000)·2), Ende `0x2AC00`.
- `0x5000–0x50F7`: Vektortabelle der App, je Eintrag ein `goto` (2 Worte). `0x50FA`/`0x50FE`: Boot-Merker.
- Config-Words sind enthalten: `CONFIG1=3F7F`, `CONFIG2=789F`, `CONFIG3=FFFF`.
- Konstanten liegen in PSV-Seite 1 (`0x8000–0xFDBB`), RAM-Variablen bis `0x3D31`, Stack `0x3D32–0x47F0`.

## Takt
- `CONFIG2=789F` → FRC **ohne** PLL, Taktumschaltung gesperrt: **Fcy ≈ 4 MHz** (nicht 16 MHz).
  Gegenprobe: `U1BRG=8`, BRGH=1 ergibt 115200 Bd mit OSCTUN-Trimmung; `I2C1BRG=0x27` ergibt 100 kHz.

## Anschlüsse
| Funktion | Anbindung |
|---|---|
| CX870-Modul | SPI1, CS=RD4 (low), **Request=RD5**, Neustart über RF0/RE0 |
| ADSP-21489 | SPI1, **CS=RF3**, Reset=RD9, Bereit=RE7 (LSB zuerst übertragen) |
| Externes Flash (Fonts, Einstellungen) | SPI1, CS=RF2 |
| AD83586 ×2 | I2C1 `0x60`/`0x62` (8 Bit), Reset=RC14, Freigabe=RB7, Fehler=RE3 (low) |
| Touch-Controller | I2C1 `0x56`, Interrupt **INT1** (RP11/RD0) |
| RTC | I2C1 `0xA2` (sehr wahrscheinlich PCF8563) |
| OLED SSD1305 | **I2C2** `0x78`, Reset=RG8, Versorgung=RG9 |
| IR | **RF6/CN72**, Dekodierung in `isr_cn_ir` |
| Debug-Konsole / Panel | UART1 / UART2, je 115200 Bd |

## Modul-Protokoll (`src/link.c`)
Vollständige Beschreibung: `docs/02-modul-schnittstelle.md` und `docs/03-modul-register.md`.
- SPI-Modus **3** (CPOL = 1, CPHA = 1); „Mode 2“ in älteren Notizen ist falsch gezählt.
- Schreiben: `FF 00 reg w1 w2` — immer zwei Wertbytes, auch bei DRC (`48 xx 00`).
- Anfordern: `FF 01 reg 00 00`. Block schreiben: `FF 02 reg len 00 daten…`.
- Empfang: Füllbyte `FF` senden, bis etwas anderes als `FF` kommt; Typ 1 = Kurzantwort, Typ 3 = Block mit 16-Bit-Länge.
- Stuffing ab dem Registerbyte: `27`→`27 27`, `FF`→`27 01`.

## Regeln für Änderungen am C-Code
- **Eigene Variablen** liegen in `0x3D32–0x3F31`, der Stack beginnt dahinter bei `0x3F32`. Initialisiert werden sie über
  einen Hook im Startcode, den das Original nicht benutzt (`0x5110–0x5118`, dort `call 0x0`), siehe `src/ext_init.s`.
- **Eigene Texte** liegen ab `0xFDBC` in PSV-Seite 1, weil PSVPAG fest auf 1 steht.
- Zeitkritische Schleifen (`delay`, `delay_poll`) nicht verändern, ohne die Takte zu zählen.
- Nach jeder Änderung an einer Funktion, die gleich bleiben soll: `tools/build.sh test <funktion>`.

## Quellen (`g_source`)
0 = iPod, 5 = AUX, 6 = AirPlay; 1, 2, 3 und 8 sind Netzwerkquellen (Internetradio, Server, Favoriten; Reihenfolge
nicht belegt), 7 = DLNA (Konsolentexte), 4 = USB (wahrscheinlich). Beleg: `ui_refresh` sendet zu jeder Quelle Kennung und Namen an das Modul.

## Bekannte Schwaechen des Originals (unveraendert uebernommen)
- `parse_wifi_list`: SSID bzw. Feldinhalt bis 255 Zeichen in einen 30-Byte-Puffer.
- `parse_now_playing`: Feldinhalt ohne Laengenpruefung in 10- bzw. 4-Byte-Puffer.
- `draw_icon8/16`, `oled_draw_text_ram`: keine Begrenzung auf die Puffergroesse.
- `handle_remote_command`: Laenge `g_rx_data0 - 2` ohne Pruefung auf Werte unter 2.
Vor Erweiterungen am Netzwerkteil sollten diese Stellen Laengenpruefungen bekommen.

## Stackbedarf
Laengster Aufrufpfad plus alle Interrupts: Original 1542 von 2750 Bytes, neue Firmware rund 1200 von 2238 Bytes
(`stack.py`, Rekursion einfach gezaehlt; für V510 nachgemessen: 1206 Bytes).
