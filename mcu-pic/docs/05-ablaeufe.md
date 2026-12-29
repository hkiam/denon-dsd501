# 5. Abläufe

## 5.1 Einschalten

```mermaid
flowchart TD
  A["Reset"] --> B{"Boot-Merker 0x50FA ungleich 0?"}
  B -->|ja| C["auf 0 setzen, Neustart"] --> A
  B -->|nein| D["Warten: Standby-Taste, IR Power oder Play,<br/>oder g16_3834 = 0"]
  D --> E["system_boot()"]
  E --> F["Hauptschleife, wartet auf Status 21"]
  F --> G["DSP, Verstärker, CnE-Werte"]
  G --> H["Startseite"]
```

`g16_3834` ist nach dem Reset 0 *(wahrscheinlich, durch den Startcode)*: Nach Netzanschluss startet das Gerät von selbst.
`system_power_off()` setzt 1, danach bleibt es aus, bis eine Taste kommt.

`system.c: system_boot()` der Reihe nach:

1. `board_init()`: RC13, RE0, RE4 an, Modul-Reset low, Anzeige-Reset high, 1 ms, RE2 und RB13 an, rund 60 ms,
   Verstärker und DSP im Reset.
2. PPS, Zeitgeber, IR und Touch, UARTs, SPI1 mit 4 MHz, I2C1, Touch-Controller, I2C2.
3. Ist beim Start eine Taste gedrückt, merkt `g8_381c` eine Sonderfunktion (5.6).
4. Externes Flash, Schriftwahl, DSP- und Modul-Pins, Anzeige mit „Cocoon“.
5. `module_reset()`, dann warten auf Request low und high, **ohne Zeitgrenze**. Danach Vorgabewerte und Schutzcodes lesen.

## 5.2 Standby und Abschalten

Es gibt zwei Zustände, gewählt über `g_network_control` („Netzwerk in Standby“):

| | Netzwerk-Standby (1) | Aus (0) |
|---|---|---|
| Aufruf | `system_power_off(1, 1)` | `reg_write(E2,0,0)`, Antwort `E2 01` oder Ablauf von 3 s, dann `system_power_off(1, 0)` |
| Modul | läuft weiter | im Reset |
| Verstärker | Freigabe low, 65 ms, Reset low | gleich |
| Anzeige | Seite 10, gelöscht (siehe Kapitel 7) | aus |
| Aufwecken | Standby, Play, IR Power oder Play, Kommandos 03 und 62, Register 51, Block 40 (DLNA, AirPlay, iPod) | Taste oder IR, vollständiger Start |

`system_power_off(speichern, standby)`: Mit `speichern` ≠ 0 gehen geänderte Einstellungen per CnE an das Modul.

**Reihenfolge beim Ausschalten** (`standby` = 0):

1. Stummschalten, Einstellungen speichern
2. RB13 und RF1 low, rund 500 ms warten, Anzeige ausblenden und aus
3. Touch-Register BB = 00, dann 80, 30 ms
4. RB7 (Verstärkerfreigabe) low, 65 ms
5. RC14 (Verstärker-Reset) low, 65 ms
6. RG8, RF1, RE0, RE4, RF0, RE2 low
7. RB13 und RE6 high
8. RB11, RG9, RB7 low, RB14 low und Eingang, SPI1 aus

Den DSP-Reset (RD9) fasst diese Funktion nicht an.

**Auto-Standby:** 30 min ohne Bedienung. Wiedergabe oder ein AUX-Stecker setzen die Zeit zurück.
**Sleep:** Minuten · 12 000 Ticks, dann Seite 10. **Aufwecken** (`standby_control(0)`): Verstärker neu einrichten,
Startlautstärke setzen, AirPlay und Quelle 7 werden zu iPod, Wiedergabe fortsetzen, Update-Prüfung nach 3 s.

**Einschlafen** (`standby_control(1)`): Bei AirPlay und Quelle 7 wechselt der PIC auf Quelle 0 und gibt damit die Übernahme ab.

## 5.3 Quellenwechsel (`source.c`)

Der Aufrufer setzt `g_prev_source` und `g_source` und ruft `source_changed()`:

1. Verstärkerfilter für 1 s auf 0 (`amp_filter_off()`, zurück über `g16_3b5a`), Anzeigezustand löschen
2. alte Quelle beenden: iPod `04 01 01 05` (nur bei laufender Übernahme), AirPlay `03 01 01 05`, sonst DRC B2
3. DSP: AUX = Eingang 1, alles andere = Eingang 0
4. Wechsel zu oder von AirPlay: RB13 und RF1 aus, rund 100 ms, RE6 umschalten, wieder an
5. neue Quelle anstoßen: Netzwerkquelle nach 2 s über `radio_autoplay()` (DRC BA, `30 33 31`, Register 52 oder 4E/4F/50),
   iPod `30 34 31`, Quelle 7 DRC 9A, 04, 1E
6. Meldungen 05, 45, 4F, 49 an das Modul. Bei Netzwerkquellen, AirPlay und Quelle 7 bleibt 49 gesperrt (`g8_383e`), bis
   Register 51 den Stream bestätigt

Die Quellentaste (`buttons.c: source_next()`) läuft 8 → 1 → 2 → 3 → 5 (nur mit AUX-Stecker) → 0 → 1. Quelle 4 wird
übersprungen, 8 ist nur über Kommando 03 oder 43 erreichbar, 6 und 7 nur durch das Modul.

## 5.4 Lautstärke

`g_volume` läuft von 0 bis `g_volume_max` (höchstens 99). `volume_set()` schreibt Register 03 beider Verstärker und
Register 1 des DSP. Für das Modul werden drei Skalen geführt:

| Variable | Quelle | Formel |
|---|---|---|
| `g8_3a54` | AirPlay | 240 − Lautstärke · 240 / Maximum |
| `g8_3a55` | iPod | Lautstärke · 255 / Maximum |
| `g8_3a6a` | Quelle 7 | Lautstärke · 100 / Maximum |

Umgekehrt gilt: Lautstärke = (Maximum + 1) · Wert / Skalenende. `volume_up()` und `volume_down()` heben zuerst eine
Stummschaltung auf und ändern dann die Lautstärke noch nicht.

## 5.5 Hauptschleife

`stock_main()` arbeitet nacheinander ab: Anzeige und Lauftext, Pufferanzeige, Loudness-Schalter, Uhr, Lautstärkeanzeige,
Sonderfunktionen, externe Steuerung, Tasten, IR, Konsole, Update-Pakete, `link_req_poll()`, Sleep und Auto-Standby,
Zeitabgleich, iPod-Erkennung, Update, Schutz.

## 5.6 Menüs und Sonderfunktionen

Menü öffnen: Quellentaste halten (viermal gezählt). Auf/Ab wählt, Play bestätigt, Quelle verlässt.
Jedes Menü ist eine Funktion mit eigener Schleife; `g_menu_exit` = 1 beendet sie.

| Seite | Funktion | Seite | Funktion |
|---|---|---|---|
| 00 | Startseite | 10 | Standby |
| 01 | `menu_main()` | 11 | `menu_info()`, Update-Angebot |
| 02 | `menu_network()` | 12 | `fw_update_start()` |
| 03 | `menu_max_volume()` | 13 | `menu_factory_reset_confirm()` |
| 04 | `menu_wps()` | 14 | `menu_version()` |
| 05 | `menu_clock()` | 16 | `menu_dpms_mode()` |
| 06 | `menu_clock_summer_time_mode()` (Automatik ein/aus) | 17 | `menu_develop_mode()` |
| 07 | `menu_clock_time_zone()` | 19 | `menu_protection()` |
| 08 | `menu_clock_format()` (Sommerzeit ein/aus) | 20, 21 | `menu_message_ok()`, `menu_wait_progress()` |
| 09 | `menu_clock_sync()` | 24 | `menu_auto_standby()` |
| 0A | `rtc_get_time()`, Uhr stellen | 25 | `menu_network_control()` |
| 0B | `menu_netlink()` | 26 | `menu_network_standby()` |
| 0C | `menu_wps_button()` | 27 | `menu_wifi_sharing()` |
| 0D | `menu_factory_reset()` | 28 | Merker „alle Menüs schließen“ |
| 0E | `menu_language()` | 3A | Bedienhinweis |
| 0F | `menu_fw_update()` | 50 | `menu_audyssey_test()` |

Die Namen einiger Uhrmenüs passen nicht zu ihrem Inhalt; maßgeblich ist, was `key_enter()` auf der Seite setzt.

**Taste beim Einschalten halten** (`system_boot()`):

| Maske | Tasten | Funktion |
|---|---|---|
| 01 | Quelle | Versionsanzeige |
| 02 | Play | Schutzcodes anzeigen; Play weiter halten löscht sie |
| 04 | lauter | „DPMS Mode“, Update-Menü |
| 06 | Play und lauter | „Develop mode“, Update-Menü mit der zweiten Server-Adresse |
| 0C | lauter und leiser | **Werkseinstellungen, ohne Rückfrage** |

**Im Betrieb halten:** NetLink und WPS zusammen (60) schalten nach siebenmaligem Zählen das Telnet des Moduls frei: CnE
`CommunicationSettings/Shell` = `TELNET`. NetLink allein öffnet `menu_netlink()`. Quelle und Play (03) bereiten den
Dauerlauftest mit AUX vor.

## 5.7 Firmware-Update

Drei Teile nacheinander, `g_update_step`: **0 = DSP, 1 = Modul, 2 = PIC**. Es laufen `fw_update_start()`, `menu_info()`
(prüfen, dann anbieten) oder `update_check_task()` (stille Prüfung, 3 s nach Netzaufbau und alle 24 h).

| `g_update_state` | Bedeutung | weiter durch |
|---|---|---|
| FF | Ruhe | Start |
| 0 | Modul geht in den Bootloader 2 | Status 23 |
| 1 | warten auf Netz | Register 32 |
| 2 | Anmeldung senden: 98, 99, 9A | sofort |
| 3 | warten auf Anmeldung | Register 9B |
| 4 | Angaben anfordern: 98, 99, 9A, B3 | sofort |
| 5, A | Fehler anzeigen; im Update danach Neustart | – |
| 6 | warten auf Block 9C, höchstens 2 min | `</update_list` |
| 7 | Versionen vergleichen, ggf. Download mit 98, 99, 9D | sofort |
| 8 | warten auf Download | Register 9E |
| 9 | Download liegt im Modul | sofort |
| B | Teil wird geschrieben | Paketende oder Register 29 `21 20` |

Aus der XML-Liste liest `netupdate.c: update_xml_parse()` die Felder `id`, `name`, `version`, `firmware_url`,
`checksum`, `head_addr`, `start_addr`, `end_addr`, `check_addr` und `error_code`. Ausgewertet werden davon nur `version`,
`firmware_url` und `end_addr`.

**Schreiben**

| Ziel | Weg |
|---|---|
| Modul | `28 23 20`; das Modul aktualisiert sich selbst und meldet Fortschritt über Register 29 |
| DSP | `dsp_init_flash()`, löschen, Pakete zu 1024 Bytes ab Adresse 8000, `dsp_boot_check()` |
| PIC | externes Flash 300000–3DFFFF löschen, Pakete zu 512 Bytes, `bootflag_write(0)`, **Sprung nach 0x0200**; der Bootloader übernimmt *(wahrscheinlich)* das Kopieren |

**Paketablauf** (`update_download_start()`, `console.c: dsp_update()`): Register 9F fordert Paket n an, die Daten kommen
über UART2, Summe prüfen, schreiben, n + 1. Bei falscher Summe wird dasselbe Paket bis zu 40-mal neu angefordert und dabei
`OSCTUN` verändert, um den Baudratenfehler auszugleichen. Danach bricht der Vorgang mit einer Konsolenmeldung ab.
Die Prüfsumme aus der XML-Datei wird nicht mit dem Ergebnis verglichen.

## 5.8 Schutz

| Anlass | Bedingung | Reaktion |
|---|---|---|
| Verstärkerfehler | RE3 low | Verstärker einmal neu einrichten; erneut innerhalb 0,5 s: „AMP fail!“ |
| Versorgung | RD11 oder RB6 low in mehr als 1000 Durchläufen nacheinander | „Power8 fail!“ (Hauptschleife) oder „Power9 fail!“ (Menü) |

Beide Wege schreiben Schutzcode 1 = 01 ins externe Flash, sofern dort FF steht, schalten mit `system_power_off(1, 0)` ab,
legen RE0 und RE4 wieder auf high, setzen Touch-Register BB = 0F, 10 und bleiben in einer **Endlosschleife**. Nur Netztrennung hilft.
Der Watchdog wird im C-Code nicht bedient.

## 5.9 Zeitgeber

Timer 3 zählt alle 5 ms herunter (`isr_timer3()`); FFFF bzw. FFFFFFFF heißt „aus“.

| Variable | Zweck | Startwert |
|---|---|---|
| `g_ui_timeout` | Menüs, aktives Warten | verschieden |
| `g_screen_timer` | bis zur Uhranzeige | 4000 = 20 s |
| `g_standby_countdown` | Auto-Standby | 360 000 = 30 min |
| `g_sleep_countdown` | Sleep | Minuten · 12 000 |
| `g_power_off_timer` | Abschalten ohne Antwort | 600 = 3 s |
| `g16_3844` | Modul bereit | 1000 = 5 s |
| `g16_382a` | Autoplay Netzwerkquelle | 400 = 2 s |
| `g16_387c` | Antwort des Update-Servers | 24 000 = 2 min |
| `g32_3814` | Zeitabgleich | 24 h |
| `g32_3848` | Update-Prüfung | 24 h oder 3 s |
| `g16_3840` | Wiederholter Verstärkerfehler | 100 = 0,5 s |
| `g_wps_timer`, `g_wps_button_timer` | WPS-Anzeigen | verschieden |

Timer 4 (5 ms) zählt `g_link_timer` hoch und setzt in `g_tick_flags`: 100 alle 55 ms (Lauftext), 40 alle 456 ms
(Startanzeige), 80 jede Sekunde.
