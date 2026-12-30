# Abläufe

Was die Firmware wann tut. Alle Zeiten berücksichtigen, dass `delay()` im Betrieb rund sechsmal so lange dauert wie nach Takten
gerechnet ([hardware.md](hardware.md#takt-und-rechenzeit)).

## Aufbau des Programms

Es gibt kein Betriebssystem. `system.c: stock_main()` ist die Hauptschleife: Anzeige, Loudness-Schalter, Uhr, Tasten,
Fernbedienung, Konsole, Update-Pakete, Modul (`link_req_poll()`), Standby, iPod, Schutz.

Jedes Menü hat eine eigene Schleife und ruft darin `system_poll()` auf, das den größten Teil der Hauptschleife wiederholt. **Wer
etwas Regelmäßiges ergänzt, muss es deshalb an beiden Stellen tun.** Interrupts setzen nur Merker und Zähler, mit einer Ausnahme:
`isr_timer4()` liest den Touch-Controller über I2C1.

## Einschalten

```mermaid
flowchart TD
  A["Reset"] --> B{"Boot-Merker 50FA ungleich 0?"}
  B -->|ja| C["auf 0 setzen, Neustart"] --> A
  B -->|nein| D["warten auf Standby-Taste,<br/>IR Power oder Play"]
  D --> E["system_boot()"] --> F["warten auf Status 21 des Moduls"]
  F --> G["DSP, Verstärker, 30 Einstellungen"] --> H["Startseite"]
```

Nach Netzanschluss startet das Gerät ohne Tastendruck, nach dem Ausschalten wartet es.

`system_boot()`: Versorgungen und Resets, Zeitgeber und Schnittstellen, Touch-Controller, Schriftwahl, Anzeige mit „Cocoon“,
Modul aus dem Reset (0,75 s). Dann wartet es **ohne Zeitgrenze**, bis das Modul Request erst auf low, dann auf high legt.
Bis zur Startseite vergehen im Simulator rund 53 s; so lange zählt auch die Prozentanzeige.

## Standby und Ausschalten

Welcher Zustand folgt, bestimmt „Netzwerk in Standby“ (`g_network_control`).

| | Netzwerk-Standby (1) | Aus (0) |
|---|---|---|
| Aufruf | `system_power_off(1, 1)` | `E2 00 00` ans Modul, nach Antwort `E2 01` oder 3 s `system_power_off(1, 0)` |
| Modul | läuft weiter | im Reset |
| Verstärker | aus, im Reset | aus, im Reset |
| Aufwecken | Standby- oder Play-Taste, IR Power oder Play, App (F0 03, 62), Streamstart (Register 51), DLNA, AirPlay, iPod | Taste oder IR, vollständiger Start |

Geänderte Einstellungen schreibt die Firmware dabei ins Modul zurück.

**Reihenfolge beim Ausschalten:** stummschalten → Einstellungen speichern → RB13, RF1 low → 3 s → Anzeige aus → Touch-Register
BB = 00, 80 → 0,2 s → RB7 (Verstärkerfreigabe) low → 0,4 s → RC14 (Verstärker-Reset) low → 0,4 s → RG8, RF1, RE0, RE4, RF0, RE2
low → RB13, RE6 high → RB11, RG9 low → SPI1 aus. Den DSP-Reset fasst sie nicht an.

**Von selbst:** Auto-Standby nach 30 min ohne Bedienung; Wiedergabe oder AUX-Stecker setzen die Zeit zurück. Die Sleep-Zeit läuft
unabhängig davon.

**Einschlafen** bei AirPlay oder DLNA wechselt auf iPod und gibt die Übernahme ab. **Aufwecken** richtet den Verstärker neu ein, setzt
die Startlautstärke und startet die Wiedergabe wieder.

## Quellenwechsel

`g_prev_source` und `g_source` setzen, dann `source.c: source_changed()`:

1. Verstärkerfilter für 1 s auf 0, damit es nicht knackt
2. alte Quelle beenden: iPod `04 01 01 05`, AirPlay `03 01 01 05`, sonst DRC B2
3. DSP-Eingang: AUX = 1, alles andere = 0
4. zu oder von AirPlay: RB13 und RF1 aus, 0,6 s, USB-Weg RE6 umschalten, wieder an
5. neue Quelle anstoßen: Netzwerkquelle nach 2 s (`radio_autoplay()`), iPod `30 34 31`, DLNA DRC 9A, 04, 1E
6. Zustand ans Modul melden (F0 05, 45, 4F, 49)

Die Quellentaste läuft 1 → 2 → 3 → 5 (nur mit AUX-Stecker) → 0 → 1. USB (4) überspringt sie. Quelle 8 ist nur per App
erreichbar, AirPlay und DLNA nur durch das Modul.

## Lautstärke

`g_volume` läuft von 0 bis `g_volume_max` (höchstens 99). `volume_set()` schreibt Register 03 beider Verstärker und Register 1
des DSP. Die Gegenstellen rechnen anders:

| Quelle | Wert ans Modul |
|---|---|
| AirPlay | 240 − Lautstärke · 240 / Maximum |
| iPod | Lautstärke · 255 / Maximum |
| DLNA | Lautstärke · 100 / Maximum |

Die Tasten heben zuerst nur die Stummschaltung auf und ändern erst beim nächsten Druck die Lautstärke.

## Menüs

Quellentaste gut 2 s halten öffnet das Menü. Auf/Ab wählt, Play bestätigt, Quelle verlässt.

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

Einige Namen der Uhrmenüs passen nicht zum Inhalt; maßgeblich ist die Beschreibung in Klammern.

## Tastenkombinationen

**Beim Einschalten halten:**

| Tasten | Funktion |
|---|---|
| Quelle | Versionsanzeige |
| Play | Schutzcodes anzeigen; Play weiter halten löscht sie |
| lauter | „DPMS Mode“, Update-Menü |
| Play und lauter | „Develop mode“, Update-Menü mit zweiter Server-Adresse |
| lauter und leiser | **Werkseinstellungen, ohne Rückfrage** |

**Im Betrieb halten:** NetLink und WPS zusammen schalten nach sieben Zählschritten das Telnet des Moduls frei
(`CommunicationSettings/Shell` = `TELNET`). NetLink allein öffnet `menu_netlink()`.

## Firmware-Update

Drei Teile nacheinander (`g_update_step`): 0 = DSP, 1 = Modul, 2 = PIC. Gesucht wird 3 s nach dem Netzaufbau und alle 24 h.
Angeboten wird ein Teil nur, wenn seine Versionsnummer beim Server höher ist.

| `g_update_state` | Bedeutung | weiter durch |
|---|---|---|
| FF | Ruhe | Start |
| 0 | Modul geht in den Bootloader 2 | Status 23 |
| 1 | warten auf Netz | Register 32 |
| 2, 3 | anmelden (98, 99, 9A), auf Antwort warten | Register 9B |
| 4 | Angaben anfordern (98, 99, 9A, B3) | sofort |
| 5, A | Fehler anzeigen, im Update danach Neustart | – |
| 6 | warten auf Block 9C, höchstens 2 min | `</update_list` |
| 7 | Versionen vergleichen, ggf. Download (98, 99, 9D) | sofort |
| 8, 9 | Download läuft, liegt im Modul | Register 9E |
| B | Teil wird geschrieben | Paketende oder Register 29 `21 20` |

| Ziel | Weg |
|---|---|
| Modul | `28 23 20`; das Modul aktualisiert sich selbst und meldet Fortschritt über Register 29 |
| DSP | Flash löschen, Pakete zu 1024 Bytes ab Adresse 8000 (hex), Version prüfen |
| PIC | externes Flash ab 300000 löschen, Pakete zu 512 Bytes, Boot-Merker setzen, **Sprung nach 0200**; der Bootloader kopiert *(wahrscheinlich)* |

Pakete kommen über UART2 (`board.c: update_download_start()`, `console.c: dsp_update()`). Stimmt die Summe nicht, fordert der PIC
dasselbe Paket bis zu 40-mal neu an und verstellt dabei seinen Oszillator, um den Baudratenfehler auszugleichen. Die Prüfsumme aus der
XML-Datei des Servers wird nie mit dem Ergebnis verglichen.

## Schutz

| Anlass | Bedingung | Reaktion |
|---|---|---|
| Verstärkerfehler | RE3 low | Verstärker neu einrichten; erneut innerhalb 0,5 s: Abschaltung |
| Versorgung | RD11 oder RB6 low in mehr als 1000 Runden der Hauptschleife | Abschaltung |

Bei der Abschaltung schreibt der PIC Schutzcode 1 ins externe Flash, schaltet aus und bleibt in einer **Endlosschleife**. Nur
Netztrennung hilft. Der Watchdog wird nicht bedient.

## Zeitgeber

`isr_timer3()` zählt alle 5 ms herunter; FFFF heißt „aus“.

| Variable | Zweck | Startwert |
|---|---|---|
| `g_ui_timeout` | Menüs | verschieden |
| `g_screen_timer` | bis zur Uhranzeige | 20 s |
| `g_standby_countdown` | Auto-Standby | 30 min |
| `g_sleep_countdown` | Sleep | Minuten |
| `g_power_off_timer` | Ausschalten ohne Antwort des Moduls | 3 s |
| `g16_3844` | Modul muss sich melden, sonst einmal Neustart | 5 s |
| `g16_382a` | Netzwerkquelle starten | 2 s |
| `g16_387c` | Antwort des Update-Servers | 2 min |
| `g32_3814`, `g32_3848` | Zeitabgleich, Update-Prüfung | 24 h |
| `g16_3840` | wiederholter Verstärkerfehler | 0,5 s |

`isr_timer4()` setzt außerdem in `g_tick_flags`: 100 alle 55 ms (Laufschrift), 40 alle 456 ms (Startanzeige), 80 jede Sekunde.
