# 4. Weitere Schnittstellen

## 4.1 DSP ADSP-21489 (`dsp.c`)

SPI1, CS = RF3, Reset = RD9 (low), Bereit = RE7 (high). Jeder Zugriff überträgt 32 Bit und liest gleichzeitig 32 Bit:

| Byte | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Inhalt | Wert low | Wert high | Register low | Register high, zum Schreiben ODER 20 |

**Jedes Byte wird bitweise umgekehrt gesendet** (niederwertigstes Bit zuerst). Zwischen den Bytes liegen mindestens rund
90 µs (`DSP_BYTE_GAP`), darauf ist die DSP-Software abgestimmt. Kommandos stehen in Register 0; fertig ist der DSP, wenn
ein Lesen von Register 0 den Wert 0 liefert. Diese Warteschleifen haben **keine Zeitgrenze**.

| Ablauf | Zugriffe |
|---|---|
| Start, `dsp_init()` | Reset, Reg 106 = A5, warten auf RE7, bis Bit 0 von Reg 0 gesetzt ist |
| Start für Flash-Zugriff, `dsp_init_flash()` | Reset, Reg 6 = A5, sonst gleich |
| Lautstärke, `amp.c: volume_set()` | Reg 1 = Wert aus Tabelle 0xEF7A, Kommando 42 |
| Eingang und Loudness, `dsp_source()` | Reg 1 = 8000 (Loudness) oder 0, Reg 2 = 1 (AUX) oder 0, Reg 3 = 3800, Kommando 10 |
| Quellenwechsel, `dsp_testmode()` | Kommando 4, Register wie oben, Kommando 10, 6, 5, 2 |
| Testmodus 1–4 | wie oben mit Reg 3 = 0, 2000, 800, 1000 |
| Version, `dsp_boot_check()` | Kommando B5, dann Reg 36–39 lesen; Reg 37 = Haupt- und Nebenversion |
| Flash löschen, `dsp_flash_erase()` | Reg 1 = 0, Kommando B0; Reg 1 = 416, Kommando B1 |
| Flash schreiben, `dsp_flash_write()` | 64 Worte ab Reg 1000, Adresse in Reg 1 und 2, Kommando B2 |
| Prüfen, `dsp_boot_start()` | Reg 1–4 = 0, 0, FFF, FF00, Kommando BD, Ergebnis in Reg 33 (wird nicht ausgewertet) |

Meldet der DSP Version FF.FF, gilt er als nicht vorhanden (`g_dsp_absent` = 1). Dann sind DSP-Zugriffe und
`volume_set()` wirkungslos, und die Firmware beginnt von selbst ein Update (`stock_main()`).

## 4.2 Verstärker AD83586 (`amp.c`)

Zwei Bausteine an I2C1, 8-Bit-Adressen 60 und 62. Reset = RC14 (low), Freigabe = RB7 (high), Fehler = RE3 (low).

| Register | Verwendung |
|---|---|
| 00–2B | Grundeinstellung, je 44 Bytes aus dem Programmspeicher (`amp_init()`) |
| 02 | Kanal-Stummschaltung; 0 = alle an |
| 03 | Gesamtlautstärke aus Tabelle 0xEF16: Stufe 0 = FF, Stufe 1 = DE, Stufe 99 = 00 |
| 04–06 | Kanallautstärken, nur im Testmodus |
| 13 | Nullerkennung: 0B ein, 08 aus |
| 14 | Adresse im Koeffizientenspeicher |
| 15–23 | fünf 24-Bit-Koeffizienten, höchstes Byte zuerst |
| 24 | Übernahme: 1 = ein Koeffizient, 2 = ganzer Biquad |

`amp_eq_init()` lädt je Baustein 20 Biquads (Adressen 0, 5, … 95) und 17 Einzelwerte (100–116).
Stummschalten heißt: Koeffizienten 6A und 6B auf 0; aufheben: auf 7FFFFF (`amp_mute()`, `amp_unmute()`).

I2C1 läuft mit rund 100 kHz. Jeder Warteschritt endet nach 200 Abfragen, dann erscheint „I2C1 error“, und der Bus wird
neu eingerichtet. Der Aufrufer erfährt davon nichts.

## 4.3 Touch-Controller

I2C1-Adresse 56, Interrupt INT1 an RD0 (steigende Flanke). `buttons.c: touch_poll()` liest zwei Bytes, das erste ist die
Tastenmaske. `system_boot()` liest vier Bytes, die letzten beiden gelten als Kennung bzw. Version.

| Bit | Taste |
|---|---|
| 01 | Quelle („Mode select“) |
| 02 | Play/Pause, im Menü Auswahl |
| 04 | lauter, nach oben |
| 08 | leiser, nach unten |
| 10 | Standby, eigene Taste an RE5 (low) |
| 20 | NetLink, meldet das Modul über F1 `0B` |
| 40 | WPS, meldet das Modul über F1 `0C` |

Geschrieben wird nur Register BB: 0F nach dem Einschalten, 00 und 80 vor dem Abschalten, 80 als Neustart bei hängender
Taste, 0F und 10 im Schutzzustand. Die Bedeutung der Bits ist *(offen)*.
Entprellung: fünf gleiche Abfragen im 5-ms-Takt. Gehalten gilt eine Taste nach mehr als 19 weiteren Durchgängen, rund 0,5 s.

## 4.4 Echtzeituhr

I2C1-Adresse A2, *(sehr wahrscheinlich)* PCF8563. Benutzt: 02 Sekunden, 03 Minuten, 04 Stunden (BCD, 24 h) und 0D = 80
(Taktausgang) nach „bereit“. Datum und Wochentag nutzt die Firmware nicht. `rtc_menu.c: rtc_read_clock()` liest die Zeit und
gibt die Ticks bis zur nächsten vollen Minute zurück.

## 4.5 Anzeige SSD1305 (`oled.c`)

I2C2, Adresse 78, Steuerbyte 00 = Kommando, 40 = Daten. Reset = RG8, Versorgung = RG9.
Start: `AD 8E AE A8 15 D3 00 DA 12 40 A1 C8 A6 A4 81 kontrast D5 82 20 02`, danach löschen und `AF`.
Genutzt werden 128 Spalten (Versatz 4) in drei Zeilen zu 8 Punkten: Zeile 0 für Symbole, Zeilen 1 und 2 für Text.
Während `g_ui_page` = 10 (Standby) zeichnen `oled_draw_char()` und alle `oled_draw_bitmap…()` nichts. Auch die Uhr läuft darüber, siehe Kapitel 7.

ASCII-Zeichen (8 × 16 Punkte) kommen aus dem Programmspeicher (`g8_3829` = 0) oder aus dem externen Flash. Menütexte
sind UTF-16-Tabellen, je Sprache ein fester Abstand: `WTXT_… + g_language * n`.

## 4.6 Externes SPI-Flash (`extflash.c`)

SPI1, CS = RF2, 24-Bit-Adressen. Kommandos: 01 Status schreiben, 02 Programmieren, 03 Lesen, 04/06 Schreibsperre
ein/aus, 05 Status, 0B schnelles Lesen, 90 und 9F Kennung, D8 Block (64 KB) löschen.

| Adresse | Inhalt |
|---|---|
| 000000 | erstes Byte wählt die Schrift: 0 = Programmspeicher, sonst Flash. Zeichen c liegt an c · 32 |
| 300000–3DFFFF | Zwischenspeicher für die neue PIC-Firmware |
| 3E0000 | Schutzcode 1 (Überstrom), FF = keiner |
| 3E0001 | Schutzcode 2 (Übertemperatur), wird nur gelesen |

**Die Benutzereinstellungen liegen nicht hier**, sondern über CnE im Modul (Abschnitt 3.7).
`timers.c: settings_append()` und `settings_load_last()` (Ringspeicher mit 7-Byte-Sätzen) haben keinen Aufrufer.

## 4.7 Fernbedienung (`ir.c`)

RF6 (CN72) unterbricht bei jeder Flanke. Timer 2 zählt in Schritten zu 8,25 µs.

- Startsignal: mehr als 216 Schritte (1,78 ms), dann mehr als 100 (0,83 ms).
- 48 Bit, niederwertiges zuerst: Pause bis 69 Schritte (0,57 ms) = 0, über 70 = 1.
- Nach 124 ms ohne Flanke ist das Telegramm fertig. Weitere Rahmen davor zählen als „Taste gehalten“.

Gültig sind Telegramme `54 32 50 b3 b4 b5` mit b3 & 0F = 9. Code = (b4·256 + b3) >> 4. Byte b5 prüft nur `ir_poll()`.

| Code | Taste |
|---|---|
| 403 | Power |
| 404 | lauter |
| 405 | leiser |
| 406 | Mute: **nur Konsolenausgabe, schaltet nicht stumm** |
| 40A | Play/Pause |
| 40C | vor, gehalten: schneller Vorlauf |
| 40D | zurück, gehalten: Rücklauf |
| 430 | Quelle, gehalten: Menü |
| 441 | Light: startet einen fest eingetragenen Radiosender |

Im ausgeschalteten Zustand prüft `ir_poll()` auf zwei vollständige Telegramme: `54 32 50 39 40 29` (Power) und
`54 32 50 A9 40 B9` (Play/Pause).

## 4.8 UART1: Debug-Konsole (`console.c`)

115 200 Bd, 8N1, Echo, Rücktaste, Abschluss mit CR. Groß- und Kleinschreibung zählt. Befehle werden nur ausgeführt, wenn der
Link freigegeben ist, also rund 3 s nach „bereit“.

| Befehl | Wirkung |
|---|---|
| `1` | „DPMS_EnterBSL“: Modul in den Bootloader 2 |
| `2` | „DPMS_Login“: Zugangsdaten und Adresse senden |
| `3` | „DPMS_GetAllInfo“: B3 mit 00 00, Ziel 0 |
| `31` | Angaben zur PIC-Firmware, Ziel 1 |
| `32` | Angaben zur DSP-Software, Ziel 2 |
| `33` | Angaben zum Modul-Image, Ziel 3 |
| `4` | gefundene Datei vom Modul herunterladen lassen |
| `5` | Modul-Update starten |
| `6` | Daten über UART2 holen und schreiben, je nach Ziel. **Löscht Flash** |
| `7` | „DPMS_VerifyMCU“: Zwischenspeicher vergleichen, Ziel 5 |
| `dbg_msg_on`, `dbg_msg_off` | XML-Statusseiten auf der Konsole zeigen |
| `mute`, `unmute` | Verstärker 62, Register 02 = 8 bzw. 0 |
| `mm` | Verstärkerfreigabe kurz aus |
| `play`, `pause` | Wiedergabe |
| `go_sleep` | Standby nach 1 s |
| `reset` | `module_power_cycle()`, danach langsamer SPI-Takt |
| `checkfirmware` | Update-Prüfung |
| `sr` | setzt die CPU-Priorität auf 7: **alle Interrupts gesperrt**, bis zum Neustart |

`6` und `7` wirken nur bei `g_net_state` = 20 (Datei liegt im Modul).

## 4.9 UART2: Update-Daten

115 200 Bd, 8N1, nur Empfang wird benutzt. Angefordert wird jedes Paket über den SPI-Link mit Register 9F.

| Offset | Inhalt |
|---|---|
| 0–3 | Paketnummer: Byte 0 + Byte 1 · 256 (+ Byte 2 · 4 + Byte 3 · 256, siehe Kapitel 7) |
| 4 | Typ: 0 oder 3 = letztes Paket, 1 oder 2 = weitere folgen |
| 5–6 | Datenlänge n, low zuerst |
| 7 … | n Datenbytes |
| 7 + n, 8 + n | Summe aller vorherigen Bytes, 16 Bit, low zuerst |
| 9 + n | wird empfangen, aber nicht ausgewertet *(offen)* |

Gesamtlänge n + 10, höchstens 1034. Paketgröße: 200 (hex) für PIC-Firmware und Vergleich, 400 (hex) für den DSP.
Der Ablauf steht in Abschnitt 5.7.

## 4.10 GPIO

| Pin | Name | Richtung | Funktion |
|---|---|---|---|
| RB3, RB4, RB5 | – | ein | Modell: RB5 = Bit 0, RB4 = Bit 1 (Region), RB3 = Bit 2 (Farbe) |
| RB6 | – | ein | Versorgungsüberwachung, low = Fehler |
| RB7 | `AMP_ENABLE` | aus | Verstärkerfreigabe |
| RB8 | – | ein | AUX-Stecker erkannt (high) |
| RB11 | `RAIL_B11` | aus | an ab „bereit“ *(Zweck offen)* |
| RB12 | – | ein | Loudness-Schalter (high = an) |
| RB13 | `RAIL_B13` | aus | iPod/USB-Versorgung *(wahrscheinlich)*: an bei angeschlossenem iPod |
| RB14 | RP14 | aus | UART1 TX; beim Abschalten Eingang |
| RC13 | – | aus | high während des Modul-Starts *(Zweck offen)* |
| RC14 | `AMP_RESET` | aus | Verstärker-Reset (low) |
| RD0 | RP11 | ein | INT1 vom Touch-Controller |
| RD1, RD2 | – | aus | SPI1 SCK (RP24) und SDO (RP23) *(Zuordnung nach Datenblatt)* |
| RD3 | – | ein | SPI1 SDI (RP22) *(Zuordnung nach Datenblatt)* |
| RD4 | `MODULE_CS` | aus | CS Modul |
| RD5 | – | ein | Request des Moduls (high) |
| RD6, RD7 | – | ein | eingerichtet, im C-Code nicht gelesen |
| RD9 | `DSP_RESET` | aus | DSP-Reset (low) |
| RD10 | – | aus | fest high *(Zweck offen)* |
| RD11 | – | ein | Versorgungsüberwachung, low = Fehler |
| RE0 | `RAIL_E0` | aus | Modul-Versorgung *(wahrscheinlich)* |
| RE2 | `RAIL_E2` | aus | Versorgung *(Zweck offen)* |
| RE3 | – | ein | Verstärkerfehler (low) |
| RE4 | `RAIL_E4` | aus | Versorgung *(Zweck offen)* |
| RE5 | – | ein | Standby-Taste (low) |
| RE6 | `USB_TO_HOST` | aus | USB-Weg: low bei AirPlay, sonst high |
| RE7 | – | ein | DSP bereit (high) |
| RF0 | `MODULE_RESET` | aus | Modul-Reset (low) |
| RF1 | `RAIL_F1` | aus | Versorgung im USB-Zweig *(wahrscheinlich)* |
| RF2 | `EXTFLASH_CS` | aus | CS externes Flash |
| RF3 | `DSP_CS` | aus | CS DSP |
| RF6 | CN72 | ein | IR |
| RG8 | `OLED_RESET` | aus | Anzeige-Reset (low) |
| RG9 | `OLED_POWER` | aus | Anzeige-Versorgung |

Weitere Zuordnungen über PPS (`board.c: pps_init()`): U1RX = RP29, U2TX = RP26, U2RX = RP21.
