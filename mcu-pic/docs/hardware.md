# Hardware aus Sicht des PIC

Der PIC24FJ256GA106 steuert Versorgung, Anzeige, Tasten, Fernbedienung, Lautstärke, DSP und Verstärker. Netzwerk und
Streaming laufen auf dem CX870-Modul. Der Ton geht nicht durch den PIC.

Zahlen sind hexadezimal, wo sie Register, Adressen oder Bytes meinen. I2C-Adressen stehen in 8-Bit-Schreibweise.
*(wahrscheinlich)* und *(offen)* kennzeichnen, was der Code nicht eindeutig hergibt.

```mermaid
flowchart LR
  MOD["CX870-Modul"] <-->|"SPI1, CS RD4, Request RD5"| PIC["PIC24FJ256GA106"]
  MOD -->|"UART2, Update-Daten"| PIC
  PIC <-->|"SPI1, CS RF3"| DSP["ADSP-21489"]
  PIC <-->|"SPI1, CS RF2"| FL["SPI-Flash<br/>Schrift, Update"]
  PIC -->|"I2C1 60/62"| AMP["2 x AD83586"]
  PIC <-->|"I2C1 56, INT RD0"| TP["Touch-Controller"]
  PIC <-->|"I2C1 A2"| RTC["Uhr"]
  PIC -->|"I2C2 78"| OLED["OLED SSD1305"]
  IR["IR-Empfänger"] -->|"RF6"| PIC
  PIC <-->|"UART1"| CON["Konsole"]
```

## Speicher

| Bereich | Inhalt |
|---|---|
| Programm 0000–4FFF | Bootloader, **liegt uns nicht vor**. Einsprung fürs Update: 0200 |
| Programm 5000–50F7 | Sprungtabelle der Interrupts |
| Programm 50FA, 50FE | Boot-Merker |
| Programm 5100–2ABF7 | Code und Konstanten |
| Programm 2ABFA–2ABFF | CONFIG3 = FFFF, CONFIG2 = 789F, CONFIG1 = 3F7F |
| Daten 8000–FFFF | Konstanten über PSV-Seite 1, ab FDBC frei für eigene Texte |
| RAM 0800–3D31 | Variablen an den Adressen des Originals |
| RAM 3D32–3F31 | Platz für eigene Variablen (im Original Stack) |
| RAM 3F32–47EF | Stack |

Die Update-Datei `501app_conv_*.bin` ist das nackte Abbild ab 5000: je 24-Bit-Wort vier Bytes, das niederwertige zuerst, das
vierte immer 0. Dateiposition = (Adresse − 5000) · 2.

**Boot-Merker:** Ist 50FA ungleich 0 (nach frischem Programmieren), setzt die Firmware ihn auf 0 und startet neu. In 50FE
hinterlässt sie dem Bootloader *(wahrscheinlich)*, dass ein Update bereitliegt.

## Takt und Rechenzeit

Der PIC läuft mit dem internen Oszillator ohne PLL, also mit **4 Millionen Befehlen pro Sekunde**.

| Baustein | Ergebnis |
|---|---|
| UART1, UART2 | rechnerisch 111 111 Bd, gemeint sind 115 200 (−3,5 %) |
| I2C1 / I2C2 | rund 100 kHz / 900 kHz |
| SPI1 | 4 MHz, nach `module_power_cycle()` nur noch 8,9 kHz |
| Timer 2 | Interrupt alle 33 Takte, Zeitbasis der Fernbedienung |
| Timer 3 und 4 | alle 5 ms |

Timer 2 frisst fast alles auf: Seine Routine braucht mit Ein- und Aussprung rund 27 der 33 Takte. Dem Hauptprogramm bleiben
nur etwa **17 % der Rechenzeit**. `delay(n)` dauert deshalb nicht n · 0,5 µs, wie der Code vermuten lässt, sondern rund
n · 3 µs. Wer `isr_timer2()` um wenige Takte ändert, ändert alle Wartezeiten des Geräts.

## DSP ADSP-21489 (`dsp.c`)

SPI1, CS = RF3, Reset = RD9 (low), bereit = RE7 (high). Der DSP startet selbstständig, der PIC lädt ihm kein Programm.
Jeder Zugriff überträgt 32 Bit und liest gleichzeitig 32 Bit:

| Byte | 1 | 2 | 3 | 4 |
|---|---|---|---|---|
| Inhalt | Wert low | Wert high | Register low | Register high, zum Schreiben ODER 20 |

Jedes Byte geht mit dem **niederwertigsten Bit zuerst** hinaus. Zwischen den Bytes liegen rund 0,65 ms, nach dem letzten bleibt
CS noch 0,9 ms low. Kommandos stehen in Register 0; fertig ist der DSP, wenn Register 0 wieder 0 liefert.

| Ablauf | Zugriffe |
|---|---|
| Start, `dsp_init()` | Reset, Reg 106 = A5, warten auf RE7, bis Bit 0 gesetzt ist |
| Start für Flash-Zugriff, `dsp_init_flash()` | wie oben, aber Reg 6 = A5 |
| Lautstärke, `amp.c: volume_set()` | Reg 1 = Wert aus Tabelle EF7A, Kommando 42 |
| Eingang und Loudness, `dsp_source()` | Reg 1 = 8000 (Loudness) oder 0, Reg 2 = 1 (AUX) oder 0, Reg 3 = 3800, Kommando 10 |
| Quellenwechsel, `dsp_testmode()` | Kommando 4, Register wie oben, Kommandos 10, 6, 5, 2 |
| Testmodus 1–4 | wie oben mit Reg 3 = 0, 2000, 800, 1000 |
| Version, `dsp_boot_check()` | Kommando B5, dann Reg 36–39 lesen; Reg 37 = Version |
| Flash löschen, `dsp_flash_erase()` | Reg 1 = 0, Kommando B0; Reg 1 = 416, Kommando B1 |
| Flash schreiben, `dsp_flash_write()` | 64 Worte ab Reg 1000, Adresse in Reg 1 und 2, Kommando B2 |

Meldet der DSP die Version FF.FF, gilt er als nicht vorhanden (`g_dsp_absent`), und die Firmware beginnt von selbst ein Update.

## Verstärker AD83586 (`amp.c`)

Zwei Bausteine an I2C1, Adressen 60 und 62. Reset = RC14 (low), Freigabe = RB7 (high), Fehler = RE3 (low).

| Register | Verwendung |
|---|---|
| 00–2B | Grundeinstellung, je 44 Bytes, `amp_init()` |
| 02 | Stummschaltung einzelner Kanäle, 0 = alle an |
| 03 | Gesamtlautstärke aus Tabelle EF16: Stufe 0 = FF, 1 = DE, 99 = 00 |
| 04–06 | Kanallautstärken, nur im Testmodus |
| 13 | Nullerkennung: 0B ein, 08 aus |
| 14, 15–23, 24 | Koeffizienten: Adresse, fünf 24-Bit-Werte (höchstes Byte zuerst), Übernahme (1 = einer, 2 = ganzer Biquad) |

`amp_eq_init()` lädt je Baustein 20 Biquads (Adressen 0, 5, … 95 dezimal) und 17 Einzelwerte (100–116). Stummgeschaltet wird
über die Koeffizienten 6A und 6B: 0 = stumm, 7FFFFF = laut.

## Touch-Controller und Tasten (`buttons.c`)

I2C1-Adresse 56, Interrupt an RD0. `touch_poll()` liest zwei Bytes, das **zweite** ist die Tastenmaske. Beim Start werden vier
Bytes gelesen, die letzten beiden sind Kennung und Version.

| Bit | Taste |
|---|---|
| 01 | Quelle |
| 02 | Play/Pause, im Menü Auswahl |
| 04 / 08 | lauter, hoch / leiser, runter |
| 10 | Standby, eigene Taste an RE5 (low) |
| 20 / 40 | NetLink / WPS, diese meldet das Modul über Register F1 |

Entprellt wird mit fünf gleichen Abfragen im 5-ms-Takt. Nach rund 0,5 s gilt eine Taste als gehalten. Geschrieben wird nur
Register BB (0F nach dem Einschalten, 80 als Neustart bei hängender Taste); die Bedeutung der Bits ist *(offen)*.

## Uhr

I2C1-Adresse A2, *(sehr wahrscheinlich)* ein PCF8563. Benutzt werden 02 Sekunden, 03 Minuten, 04 Stunden (BCD) und 0D = 80
(Taktausgang). Datum und Wochentag nutzt die Firmware nicht.

## Anzeige SSD1305 (`oled.c`)

I2C2, Adresse 78, Steuerbyte 00 = Kommando, 40 = Daten. Reset = RG8, Versorgung = RG9. Genutzt werden 128 Spalten (Versatz 4)
in drei Zeilen zu 8 Punkten: Zeile 0 für Symbole, 1 und 2 für Text.
Start: `AD 8E AE A8 15 D3 00 DA 12 40 A1 C8 A6 A4 81 kontrast D5 82 20 02`, löschen, `AF`.

Die Schrift (8 × 16 Punkte) liegt im externen Flash. Der Code kennt auch einen internen Zeichensatz, der ist in V510 aber nicht
vorhanden: Steht Byte 0 des Flashs auf 0, zeigt die Anzeige Zeichenmüll.

## Externes SPI-Flash (`extflash.c`)

SPI1, CS = RF2, 24-Bit-Adressen, übliche Kommandos (02 schreiben, 0B lesen, D8 Block löschen, 05 Status, 06/04 Schreibsperre).

| Adresse | Inhalt |
|---|---|
| 000000 | Byte 0 wählt die Schrift; Zeichen c liegt an c · 32 (dezimal) |
| 300000–3DFFFF | Zwischenspeicher für ein PIC-Update |
| 3E0000, 3E0001 | Schutzcodes Überstrom und Übertemperatur, FF = keiner |

Die Einstellungen des Benutzers liegen nicht hier, sondern im Modul ([CnE-Schlüssel](register.md#cne-schlüssel-beim-start-register-45)).

## Fernbedienung (`ir.c`)

RF6 unterbricht bei jeder Flanke. Format: 48 Bit, niederwertiges zuerst, `54 32 50 b3 b4 b5` mit b3 & 0F = 9.
Code = (b4 · 256 + b3) >> 4. Nach 124 ms ohne Flanke ist ein Telegramm fertig, weitere davor zählen als „gehalten“.

| Code | Taste |
|---|---|
| 403 | Power |
| 404 | lauter |
| 405 | leiser |
| 406 | Mute, gibt nur eine Meldung auf der Konsole aus |
| 40A | Play/Pause |
| 40C | vor, gehalten: schneller Vorlauf |
| 40D | zurück, gehalten: Rücklauf |
| 430 | Quelle, gehalten: Menü |
| 441 | Light: startet einen fest eingetragenen Radiosender |

Aus dem Aus-Zustand wecken nur `54 32 50 39 40 29` (Power) und `54 32 50 A9 40 B9` (Play).

## UART1: Konsole (`console.c`)

115 200 Bd, 8N1, Abschluss mit CR. Befehle wirken erst rund 3 s nachdem das Modul sich bereit gemeldet hat.

| Befehl | Wirkung |
|---|---|
| `1` | Modul in den Bootloader 2 |
| `2` | Zugangsdaten für den Update-Server ans Modul senden |
| `3`, `31`, `32`, `33` | Update-Angaben holen: alle, PIC, DSP, Modul |
| `4` | gefundene Datei vom Modul laden lassen |
| `5` | Modul-Update starten |
| `6` | Daten über UART2 holen und schreiben. **Löscht Flash** |
| `7` | Zwischenspeicher mit den Daten vergleichen |
| `dbg_msg_on`, `dbg_msg_off` | XML-Statusseiten mitschreiben |
| `mute`, `unmute`, `mm` | Verstärker 62 stumm, laut; Freigabe kurz aus |
| `play`, `pause`, `go_sleep` | Wiedergabe, Standby |
| `reset` | Modul aus- und einschalten; SPI bleibt danach langsam |
| `checkfirmware` | Update-Prüfung |
| `sr` | sperrt alle Interrupts bis zum Neustart |

## UART2: Update-Daten

Nur Empfang. Jedes Paket fordert der PIC über Register 9F an.

| Offset (dezimal) | Inhalt |
|---|---|
| 0–3 | Paketnummer, Byte 0 + Byte 1 · 256 |
| 4 | 0 oder 3 = letztes Paket, 1 oder 2 = weitere folgen |
| 5–6 | Datenlänge n, low zuerst |
| 7 … | n Datenbytes, 512 für den PIC, 1024 für den DSP |
| 7 + n, 8 + n | Summe aller vorherigen Bytes, low zuerst |
| 9 + n | wird empfangen, aber nicht ausgewertet |

## Pins

| Pin | Name | Richtung | Funktion |
|---|---|---|---|
| RB3, RB4, RB5 | – | ein | Modell: RB5/RB4 = Region, RB3 = Farbe |
| RB6, RD11 | – | ein | Versorgungsüberwachung, low = Fehler |
| RB7 | `AMP_ENABLE` | aus | Verstärkerfreigabe |
| RB8 | – | ein | AUX-Stecker erkannt (high) |
| RB11 | `RAIL_B11` | aus | an, sobald das Modul bereit ist *(Zweck offen)* |
| RB12 | – | ein | Loudness-Schalter (high = an) |
| RB13 | `RAIL_B13` | aus | iPod/USB-Versorgung *(wahrscheinlich)* |
| RB14 | – | aus | UART1 TX |
| RC13 | – | aus | high während des Modul-Starts *(Zweck offen)* |
| RC14 | `AMP_RESET` | aus | Verstärker-Reset (low) |
| RD0 | – | ein | Interrupt vom Touch-Controller |
| RD1, RD2, RD3 | – | – | SPI1: SCK, SDO, SDI |
| RD4 | `MODULE_CS` | aus | CS Modul |
| RD5 | – | ein | Request des Moduls (high) |
| RD9 | `DSP_RESET` | aus | DSP-Reset (low) |
| RD10 | – | aus | fest high *(Zweck offen)* |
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
| RF6 | – | ein | Fernbedienung |
| RG8 | `OLED_RESET` | aus | Anzeige-Reset (low) |
| RG9 | `OLED_POWER` | aus | Anzeige-Versorgung |

Über PPS außerdem: U1RX = RP29, U2TX = RP26, U2RX = RP21.
