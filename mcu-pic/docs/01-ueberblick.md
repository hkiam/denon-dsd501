# 1. Überblick und Architektur

## Aufgabe

Der PIC24FJ256GA106 steuert das Gerät: Versorgung, Anzeige, Tasten, Fernbedienung, Lautstärke, DSP und Verstärker.
Netzwerk, Streaming und AirPlay laufen auf dem CX870-Modul. Beide reden über SPI (Kapitel 2 und 3).

```mermaid
flowchart LR
  MOD["CX870-Modul<br/>Netzwerk, Streaming"]
  PIC["PIC24FJ256GA106"]
  DSP["ADSP-21489"]
  FL["SPI-Flash<br/>Schrift, Update, Schutzcode"]
  AMP["2 x AD83586"]
  TP["Touch-Controller"]
  RTC["RTC"]
  OLED["OLED SSD1305"]
  IR["IR-Empfänger"]
  CON["Debug-Konsole"]
  MOD <-->|"SPI1, CS RD4, Request RD5"| PIC
  MOD -->|"UART2, Update-Daten"| PIC
  PIC <-->|"SPI1, CS RF3"| DSP
  PIC <-->|"SPI1, CS RF2"| FL
  PIC -->|"I2C1 60/62"| AMP
  PIC <-->|"I2C1 56, INT RD0"| TP
  PIC <-->|"I2C1 A2"| RTC
  PIC -->|"I2C2 78"| OLED
  IR -->|"RF6"| PIC
  PIC <-->|"UART1"| CON
```

SPI1 ist **ein** Bus für Modul, DSP und externes Flash. Ausgewählt wird allein über die drei CS-Leitungen.
Der Audioweg läuft nicht über den PIC.

## Speicher

| Bereich | Inhalt |
|---|---|
| PA 0x0000–0x4FFF | Bootloader. **Liegt nicht vor.** Einsprung für das Update: 0x0200 |
| PA 0x5000–0x50F7 | Vektortabelle der Anwendung, je Eintrag ein `goto` |
| PA 0x50FA, 0x50FE | Boot-Merker (`bootflag.c`) |
| PA 0x5100–0x2ABF7 | Code und Konstanten |
| PA 0x2ABFA–0x2ABFF | CONFIG3 = FFFF, CONFIG2 = 789F, CONFIG1 = 3F7F |
| Daten 0x8000–0xFDBB | Konstanten über PSV-Seite 1 (`TXT_…`, `WTXT_…`) |
| Daten 0xFDBC–0xFFFF | eigene Texte (`TXT("…")`, 580 Bytes) |
| RAM bis 0x3D31 | Variablen an ihren Originaladressen (`globals.h`) |
| RAM 0x3D32–0x3F31 | eigene Variablen (Erweiterungsbereich, 512 Bytes); im Original Teil des Stacks |
| RAM 0x3F32–0x47F0 | Stack (SPLIM = 0x47F0); im Original ab 0x3D32 |

Datei-Offset im Update-Image = (PA − 0x5000) · 2. Jedes 24-Bit-Wort belegt vier Bytes, das vierte ist 0 (`tools/mkconv.py`).

### Vektoren

| Interrupt | Funktion | Zweck |
|---|---|---|
| Reset | 0x5100 | Startcode, danach `system.c: stock_main()` |
| Timer 2 | `timers.c: isr_timer2()` | Zeitbasis für IR |
| Timer 3 | `timers.c: isr_timer3()` | Software-Zeitgeber |
| Timer 4 | `timers.c: isr_timer4()` | Zeitscheiben, Touch-Abfrage |
| INT1 (RD0) | `ir.c: isr_int1_touch()` | Touch meldet Änderung |
| CN (RF6) | `ir.c: isr_cn_ir()` | IR-Flanken |
| UART1 RX | `console.c: isr_uart1_rx()` | Konsole |
| UART2 RX | `dsp.c: isr_uart2_rx()` | Update-Daten |
| alle übrigen | `isr_default` | Neustart des PIC |

### Boot-Merker (`bootflag.c`)

`bootflag_write(0)` schreibt 0x456 nach 0x50FE, `(1)` schreibt 0x123 nach 0x50FE, `(2)` schreibt 0 nach 0x50FA. Es wird
ohne Löschen programmiert, Bits können also nur von 1 auf 0 gehen. `stock_main()` liest 0x50FA: Ist der Wert ungleich 0
(nach frischem Programmieren), setzt sie ihn auf 0 und startet den PIC neu. Der Wert in 0x50FE richtet sich
*(wahrscheinlich)* an den Bootloader.

## Takt

CONFIG2 wählt den FRC ohne PLL und sperrt die Taktumschaltung: **Fcy ≈ 4 MHz**.

| Baustein | Einstellung | Ergebnis |
|---|---|---|
| UART1, UART2 | BRG = 8, BRGH = 1 | rechnerisch 111 111 Bd, gedacht für 115 200 Bd (−3,5 %) |
| I2C1 | BRG = 0x27 | rund 100 kHz |
| I2C2 | BRG = 3 | rechnerisch rund 900 kHz |
| SPI1 | 1:1 | 4 MHz; nach `module_power_cycle()` rund 8,9 kHz |
| Timer 2 | 1:1, PR = 32 | 8,25 µs |
| Timer 3, Timer 4 | 1:64, PR = 312 | 5,008 ms |

Beim Empfang von Update-Daten verstellt die Firmware `OSCTUN` (Kapitel 5). `delay(n)` dauert rund n · 0,5 µs.

## Module im Quelltext

| Datei | Zuständig für |
|---|---|
| `system.c` | Start, Hauptschleife `stock_main()`, `system_poll()`, Standby, Abschalten, Schutz |
| `link.c` | Frames zum Modul: Senden, Empfangen, CnE-Zugriff, Modul-Neustart |
| `link_ctrl.c` | Boot-Handshake, Quellenanwahl beim Modul, Wiedergabesteuerung |
| `ui_update.c` | `link_dispatch()`, `handle_remote_command()`, `ui_refresh()` |
| `nowplaying.c` | XML-Statusseite, WLAN-Liste |
| `source.c` | Quellenwechsel, `module_command()`, IR-Wiederholung |
| `menu.c`, `menu_update.c`, `rtc_menu.c` | Menüs, Versions- und Update-Ablauf, Uhr |
| `ui_views.c`, `oled.c` | Zeichnen, SSD1305 |
| `buttons.c`, `ir.c` | Tasten und Fernbedienung |
| `amp.c` | Verstärker, Lautstärke, I2C1, Touch- und RTC-Zugriff |
| `dsp.c` | ADSP-21489, UART2-Empfang |
| `extflash.c` | externes Flash |
| `console.c` | Debug-Konsole, Auswertung der Update-Pakete |
| `netupdate.c` | Anfragen an den Update-Server über das Modul |
| `timers.c`, `periph.c`, `board.c`, `bootflag.c` | Zeitgeber, Grundfunktionen, Pins, Boot-Merker |

## Programmstruktur

Es gibt kein Betriebssystem. `stock_main()` ist die Hauptschleife. Jedes Menü hat eine eigene Schleife, die ständig
`system_poll()` aufruft; diese Funktion wiederholt den größten Teil der Hauptschleife (Modul, Tasten, Schutz, Standby).
**Eine Änderung an der einen Stelle muss deshalb meist auch an der anderen erfolgen.**
Interrupts setzen nur Merker und Zähler. Ausnahme: `isr_timer4()` ruft `touch_poll()` auf und greift damit auf I2C1 zu,
gesperrt über `g_i2c1_busy`.
