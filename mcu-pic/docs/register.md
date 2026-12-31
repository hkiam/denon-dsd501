# Register und Kommandos zwischen PIC und Modul

Nachschlagewerk zu [protokoll.md](protokoll.md). Alle Werte hexadezimal, sofern nicht anders vermerkt. Die Spalte
„Auslöser“ nennt die Funktion im Quelltext; empfangene Register wertet ohne weitere Angabe `ui_update.c: link_dispatch()`
aus. *(wahrscheinlich)* ist aus Texten oder Zusammenhang geschlossen, *(offen)* unbekannt, alles andere steht so im Code.

**Quellen (`g_source`):** 0 iPod · 1, 2, 3 Preset 1 bis 3 · 4 USB · 5 AUX · 6 AirPlay ·
7 DLNA („Music Server“) · 8 Internetradio mit vorgegebener URL · 80, 81 Testmodi · 255 keine

| Abschnitt | Richtung |
|---|---|
| [Register schreiben](#register-schreiben), [DRC-Codes](#drc-codes-register-48), [Blöcke und Anfragen](#blöcke-und-anfragen) | PIC → Modul |
| [Register F1](#register-f1-test-und-hardware), [Register F0](#register-f0-zustand-und-fernsteuerung) | beide |
| [Kurzantworten](#kurzantworten), [Blöcke vom Modul](#blöcke-vom-modul) | Modul → PIC |
| [Codes](#codes), [XML-Inhalte](#xml-inhalte) | – |

## Register schreiben

| Reg | v1 v2 | Bedeutung | Auslöser |
|---|---|---|---|
| 28 | 21 20 | Modul in den Bootloader 2 („EnterBSL“) | `buttons.c: key_enter()`, `menu_update.c: fw_update_start()`, `handle_remote_command()` 61/2, Status 26, Konsole `1` |
| 28 | 23 20 | Modul-Update starten („StartModuleUpdate“) | `fw_update_start()`, `menu_info()`, Konsole `5` |
| 28 | 24 20 | Modul neu starten. `reg_write()` löscht dabei `g_module_ready` | Status 25, CnE-Zeitüberschreitung in `stock_main()`, Kommando 2E, `source.c: module_wifi_reset()` (ohne Aufrufer) |
| 28 | 24 21 | Modul auf Werkseinstellungen | `ui_views.c: draw_factory_reset_item()`, `menu_update.c: menu_factory_reset_confirm()` |
| 30 | 33 31 | Autoplay der Netzwerkquellen | `system.c: radio_autoplay()` |
| 30 | 34 31 | Autoplay iPod *(wahrscheinlich)* | `source.c: source_changed()` |
| 30 | 35 31 | Autoplay USB *(wahrscheinlich)* | `nowplaying.c: usb_autoplay_start()` |
| 48 | code 00 | DRC-Kommando, siehe DRC-Codes | viele |
| 49 | 00 01 | DRC-Leitungen, genaue Bedeutung *(offen)* | nach Status 21 |
| 50 | mime 00 | MIME-Typ der URL aus 4F; startet die Wiedergabe *(wahrscheinlich)* | `link_ctrl.c: server_connect()` |
| 50 | 3D 00 | wie oben mit festem Typ | `ir.c: ir_command()`, Taste Light |
| 52 | 00 00 | Netzwerkquelle 1 anwählen | `server_connect()` |
| 52 | 01 00 | Netzwerkquelle 2 anwählen | `server_connect()` |
| 52 | 02 00 | Netzwerkquelle 3 anwählen | `server_connect()` |
| 53 | 00 00, 01 00, 02 00 | *(offen)*; nur bei Netzwerkquellen | Kommando 06 mit 18, 19, 1A |
| B3 | 01 01 | Update-Angaben zur PIC-Firmware holen („GetMCU“) | `netupdate.c: update_query_mcu()` |
| B3 | 03 01 | Update-Angaben zum Modul holen („GetBCO“) | `netupdate.c: update_query_module()` |
| B3 | 11 01 | Update-Angaben zum DSP holen („GetADSP“) | `netupdate.c: update_query_dsp()` |
| B3 | 00 00 | alle Update-Angaben holen („GetAllInfo“) | `netupdate.c: update_cmd()`, Konsole `3` |
| CE | 20 zone | Zeitabgleich: Zeitzone, siehe Codes | Menü Uhr, Kommando 31, alle 24 h |
| CE | 22 00 | Zeitabgleich starten; Antwort Block CF | folgt immer auf `CE 20` |
| E2 | 00 00 | Abschalten anmelden; Antwort `E2 01` | Taste und IR Standby, Kommando 62/0, wenn „Netzwerk in Standby aus“ |

`reg_write()` sendet immer zwei Wertbytes.

## DRC-Codes (Register 48)

| Code | Bedeutung | Auslöser |
|---|---|---|
| 01 | *(offen)*, Teil des USB-Starts nach 9A | `usb_autoplay_start()` |
| 04 | *(offen)*, Teil des Wechsels auf Quelle 7 | `source_changed()`, Register 7A |
| 1E | *(offen)*, Teil des USB-Starts und des Wechsels auf Quelle 7 | wie 01 und 04 |
| 25 | Navigation *(wahrscheinlich)* | Kommando 06/00, 48 |
| 26 | Navigation; 06/07 bis 06/0B senden ihn 1- bis 5-mal | Kommando 06/02 |
| 27 | Navigation *(wahrscheinlich Auswahl)* | Kommando 06/01, 48, `usb_autoplay_start()` |
| 28 | Navigation; 06/0C bis 06/10 senden ihn 1- bis 5-mal | Kommando 06/03, 48 |
| 29 | Navigation *(wahrscheinlich)* | Kommando 06/04 |
| 97 | *(offen)* | Kommando 06/05 |
| 98 | *(offen)* | Kommando 06/06 |
| 9A | *(offen)*, erster Schritt beim Wechsel auf Quelle 7 und beim USB-Start | `source_changed()`, `usb_autoplay_start()`, Register 7A |
| 9D | JBConnect starten *(wahrscheinlich)* | Status 21 auf Seite NetLink, `stock_main()`, `system_poll()` |
| 9E | Netzwerk zurücksetzen („Do network reset“), Beginn NetLink | `menu.c: menu_netlink()`, `system_poll()` |
| 9F | NetLink abbrechen *(wahrscheinlich)* | `menu_netlink()` nach 2 min, `system_poll()` |
| B0 | `DRC_NEXT` | IR, Kommando 06/13 |
| B1 | `DRC_PREV` | IR, Kommando 06/14 |
| B2 | `DRC_STOP` | Quellenwechsel, Standby, Verbindungsabbruch, 06/12 |
| B3 | `DRC_PLAYPAUSE` | `link_ctrl.c: playback_control()`, `source_changed()`, `source.c: enter_sleep_mode()` |
| BA | Internetradio | Register 51 mit 20, `radio_autoplay()` |
| C0 | Wiederholen oder Zufall *(offen, welches)* | Kommando 06/15 |
| C1 | schneller Vorlauf | IR Next gehalten, `source.c: ir_volume_repeat()` |
| C2 | schneller Rücklauf | IR Prev gehalten |
| C3 | Vor-/Rücklauf beenden | IR-Taste losgelassen, `stock_main()`, `system_poll()` |
| C4 | *(offen)*, Wechsel iPod ↔ andere Quelle | `source.c: set_status_led()` |
| DA | *(offen)*, Taste NetLink auf der Startseite | `buttons.c: button_push()` |
| DC | Wiederholen oder Zufall *(offen, welches)* | Kommando 06/16 |
| DE | `DRC_PAUSE` | Wechsel weg von AirPlay |
| DF | `DRC_PLAY` | Wechsel zu AirPlay, Register E3 mit 04, `stock_main()`, `system_poll()` |
| E1 | `DRC_RELEASE` | Register E3 mit 01 |
| E2 | `DRC_ENABLE` | Register E3 mit 00 bei Quelle AirPlay |
| FA | Wiedergabe fortsetzen | `playback_control(0)` bei iPod und AirPlay |

## Blöcke und Anfragen

| Reg | Nutzdaten | Bedeutung | Auslöser |
|---|---|---|---|
| 40 | `id 01 01 zustand` | Freigabe externer Steuerung, siehe [unten](#externe-steuerung-register-40) | `source.c: module_command()` |
| 40 | `id 03 01 wert` | Lautstärke an die Quelle, siehe [unten](#externe-steuerung-register-40) | `link.c: cne_write()` |
| 40 | `01 05 01 wert` | Antwort auf Lautstärkeabfrage von id 1 | Block 40 `01 05 00 00` |
| 45 | CnE-Zugriff | Einstellungen lesen und schreiben, siehe [protokoll.md](protokoll.md#cne-zugriff-register-45) | `link.c: cne_command()` |
| 4E | Text | Sendername | `server_connect()` bei Quelle 8, IR Light |
| 4F | Text | URL des Senders | wie 4E |
| 58 | Text | Gerätename | Kommando 1B, Abgleich beim Start (`link_send_long()`) |
| 68 | `00 00` | WLAN-Suche starten; Antwort Block 69 | `menu.c: menu_wps()`, `key_enter()` |
| 6C | `01` „PBC“ | WPS per Tastendruck starten | `menu.c: menu_wps_button()`, `cne_write()` |
| 6C | `01` „PIN“ SSID | WPS per PIN für ein Netz; Antwort Block 6C | `key_enter()` auf Seite WPS |
| 6C | `01` „OFF“ | WPS abbrechen | `menu_wps()`, `menu_wps_button()` |
| 98 | Text | Kennung für den Update-Server (`TXT_000300080000`) | `netupdate.c: update_send_credentials()`, `update_report_url()` |
| 99 | Text | Kennwort für den Update-Server | wie 98 |
| 9A | URL | Adresse der Update-Liste; löst die Anmeldung aus *(wahrscheinlich)*, Antwort 9B | `update_send_credentials()` |
| 9D | URL | Datei herunterladen; Antwort 9E | `update_report_url()` |
| 9F | `gr_lo gr_hi nr_lo nr_hi 00 00` | Datenpaket über UART2 anfordern: Paketgröße, Paketnummer ab 1 | `board.c: update_download_start()` |
| F0 | siehe Register F0 | Zustandsmeldungen | `ui_update.c: ui_refresh()` u. a. |
| F1 | siehe Register F1 | Test- und Hardwaremeldungen | siehe dort |

Angefordert werden:

| Typ | Reg | Zweck | Auslöser |
|---|---|---|---|
| 01 | 00 | nächste anstehende Meldung | `link_req_poll()` |
| 01 | 32 | Netzzustand | `key_enter()`, `fw_update_start()`, `menu_info()`, Kommando 61/2 |
| 01 | 37 | DHCP an/aus | `menu.c: menu_network()`, nach Block 33 |
| 03 | 25 | Version des Modul-Images | Start, Menüs Version und Update |
| 03 | 26 | Version des Modul-Bootloaders | `menu_version()` |
| 03 | 33 | MAC-Adresse | `menu_network()` |
| 03 | 38 | IP-Adresse | `menu_network()` |
| 03 | 3E | erster DNS-Server | `menu_network()` |
| 03 | 3F | zweiter DNS-Server | `menu_network()` |

## Register F1: Test und Hardware

### PIC → Modul

| Nutzdaten | Bedeutung | Auslöser |
|---|---|---|
| `07 a b c` | Version der PIC-Firmware (`g8_371f`, `g16_3720`, `g8_3722`) | F1 `07` |
| `08 02 k` | Taste am Gerät, nur nach F1 `08 01`: 0 Quelle, 1 Play, 2 lauter, 3 leiser, 5 NetLink, 6 WPS, 8 Standby | `button_push()` |
| `08 02 07` | Loudness-Eingang (RB12) hat gewechselt; nur Testmodus | `stock_main()`, `system_poll()` |
| `09 02 k` | IR-Taste, nur nach F1 `09 01`: 0 lauter, 1 leiser, 2 zurück, 3 vor, 4 Play, 5 Quelle, 6 Mute, 7 Light, 8 Power | `ir_command()` |
| `0E a b 00` | Kennung des Touch-Controllers | F1 `0E` |
| `0F h m s` | Uhrzeit, binär | F1 `0F` |
| `10 f 00 00` | Ort der Schrift (0 = intern) | F1 `10` |
| `11 00 00` | WLAN-Qualität anfordern | Register 32 mit v2 = 32 |
| `12 a b 00` | Version der DSP-Software | F1 `12` |
| `14 m 00 00` | Ländercode neu schreiben, m = Modellbits 0–7 | CnE-Wert Country passt nicht zur Hardware |

### Modul → PIC (Block F1, erstes Byte = Kommando)

| Byte 0 | Weitere Daten | Wirkung |
|---|---|---|
| 02 | x, Lautstärke | Quelle iPod, `volume_set()` |
| 03 | 0, 1, 2 | nur Testmodus: Anzeige löschen, ganz füllen, auf AUX wechseln |
| 04 | x, Lautstärke | Quelle AUX, `volume_set()` |
| 05 | x, Lautstärke | Quelle 4, `volume_set()` |
| 07 | – | Version melden |
| 08 | 0/1 | Tastenmeldungen aus/an (`g8_36bf`) |
| 09 | 0/1 | IR-Meldungen aus/an (`g8_36c0`) |
| 0A | 0/1 | Testmodus aus/an (`g8_36ba`) |
| 0B | 0/1 | Taste NetLink losgelassen/gedrückt |
| 0C | 0/1 | Taste WPS losgelassen/gedrückt |
| 0E | – | Touch-Kennung melden |
| 0F | – | Uhrzeit melden |
| 10 | – | Ort der Schrift melden |
| 11 | Qualität | WLAN-Symbol neu zeichnen |
| 12 | – | DSP-Version melden |
| 16 | – | Gerät abschalten |

Andere Werte bleiben ohne Wirkung. Bei 02, 04 und 05 wählt x im Testmodus die Stummschaltung einzelner
Verstärkerkanäle (0–4, `amp.c: volume_set()`).

## Register F0: Zustand und Fernsteuerung

Aufbau in beiden Richtungen: `len_lo len_hi cmd daten…`. Die innere Länge zählt cmd und Daten, also Blocklänge − 2.
Darüber läuft *(wahrscheinlich)* die Bedienung per App oder Weboberfläche.

### PIC → Modul

Anfrage `cmd` mit nicht belegter Nummer ruft `ui_refresh(cmd, 0)` auf und liefert die Antwort. Dieselben Meldungen
sendet der PIC unaufgefordert bei Änderungen.

| Anfrage | Meldung | Daten nach cmd |
|---|---|---|
| 01 | 02 | Lautstärke, Lautstärke, 00, Maximum aktiv (0/1), Maximum |
| 04 | 05 | Quellen-Id, Name |
| 0B | 0C | 12 Namen zu je 16 Bytes; Reihenfolge der `g_source`: 6, 0, 1, 2, 3, drei leere, 4, 8, 5, 7 |
| 0E | 0F | Maximum aktiv, Maximum, 00, Maximum |
| 11 | 12 | Helligkeit 0–3 (Kontrast 0, 32, 112, 255) |
| 14 | 15 | Sprache, siehe Codes |
| 17 | 18 | Sleep aktiv, Restminuten |
| 1C | 1D | Gerätename |
| 23 | 24 | Startlautstärke aktiv, Wert, 00, Wert |
| 2F | 30 | 01 (fest, direkt in `handle_remote_command()`) |
| 34, 35 | 35 | 0 = Zeit automatisch, 1 = von Hand; Stunde, Minute, Sommerzeit 0/1 (die Stunde ist **ohne** Sommerzeit, die Anzeige addiert sie selbst) |
| 36 | 37 | Netz verbunden (nicht bei Auto-IP). Danach folgt immer Meldung 02 |
| 38 | 39 | 1 = schwarz, 0 = weiß *(wahrscheinlich)*, aus RB3 |
| 44 | 45 | 01, Region, Quellentyp, 00, Farbe |
| 49 | 49 | 0 Wiedergabe, 1 Pause, 2 Stopp. Danach folgt Meldung 4F |
| 4A | 4A | Menü offen |
| 4B | 4B | 00 |
| 4C | 4C | Wiederholen: 0, 1 oder 2 aus der Statusseite, Zuordnung *(offen)* |
| 4D | 4D | Zufall 0/1 |
| 4E | 4E | 00 |
| 4F | 4F | Text: „No Connection“, „Not Supported“, „Now Playing“ oder „Stop“; Block immer 33 Bytes |
| 50 | 50 | Bitrate als Text; Block immer 20 Bytes |
| 53, 54 | 54 | stumm 0/1 |
| 57, 58 | 58 | Zeitzone + 38 (dezimal) |
| 59 | 59 | 01 |
| 60 | 60 | 0 kein Update, 1 Update vorhanden, 2 Prüfung fehlgeschlagen |
| 63, 64 | 64 | 0 Standby, 1 in Betrieb (`g8_384e`) |
| 65, 66 | 66 | Netzwerk in Standby: 0 aus, 1 an |
| 67, 68 | 68 | Auto-Standby 0/1 |
| 69, 6A | 6A | Uhr eingerichtet: 0, wenn der gespeicherte Wert 2 ist, sonst 1 |
| 6B, 6C | 6C | Sprache eingerichtet: wie 6A |
| 70 | 70 | Sprache, **interner** Wert 0–9 (anders als 15). Als Anfrage gesperrt, nur unaufgefordert |
| 07 | 08 | Gesamtstatus, siehe unten |
| – | 51 | Quittung: `03 00 51 cmd` (`link_ctrl.c: sys_command_ack()`) |

Quellen-Id in Meldung 05: `g_source` 0→00, 5→01, 8→02, 1→03, 2→04, 3→05, 7→09, 4→0A, 6→0B.
Region in 45: Modellbits 0→6 (CN), 1→1 (NA), 2→4 (JP), 3→2 (EU). Quellentyp in 45: 0→2, 1/2/3/8→1, 4→3, 5→5, 6→0, 7→6.

Bei den Meldungen 45, 4F und 50 steht als innere Länge fest `03`, obwohl mehr Daten folgen.
**Der Empfänger muss die äußere Blocklänge verwenden.**

**Gesamtstatus 08** (252 Bytes): Offset 0–1 Länge `FB 00`, 2 `08`, 3 Zustand wie 49, 4 Menü offen, 5–6 null,
7 Wiederholen, 8 Zufall, 9 null, 10 Text wie 4F, 25 Titel (höchstens 70), 95 Interpret (70), 165 Album (70), 235 Bitrate.

### Modul → PIC (`ui_update.c: handle_remote_command()`)

Quittiert wird mit Meldung 51, sofern nicht anders vermerkt. „d1“ ist das erste Byte nach cmd.

| cmd | Daten | Wirkung |
|---|---|---|
| 00 | Lautstärke 0–99 | setzen, hebt Stummschaltung auf |
| 03 | Id | Quelle: 0 iPod, 1 AUX, 2→8, 3→1, 4→2, 5→3, 9→7; weckt aus Standby |
| 06 | Code | Wiedergabe und Navigation, Tabelle unten |
| 07 | – | Gesamtstatus senden (keine Quittung) |
| 0A | Id, Name | Quellennamen setzen; 0A = Quelle 4, sonst Ids wie 03 |
| 0D | 0 / 1 / 2, Wert | Maximum: 0 merkt 99 vor, 2 merkt den Wert vor, 1 übernimmt den vorgemerkten |
| 10 | 0–3 | Helligkeit; 0 schaltet die Anzeige aus |
| 13 | 0–9 | Sprache, siehe Codes |
| 16 | Minuten | Sleep-Zeit, 0 = aus |
| 1B | Text | Gerätename; schreibt CnE `Friendyname` und Register 58 |
| 1E | UTF-8 | Titel |
| 1F | UTF-8 | Interpret |
| 20 | – | lauter |
| 21 | – | leiser |
| 22 | aktiv, Wert | Startlautstärke; 0 = aus |
| 25 | 0/1 | DHCP |
| 26 | `aaa.bbb.ccc.ddd` | IP-Adresse, genau 15 Zeichen mit führenden Nullen |
| 27 | wie 26 | Netzmaske |
| 28 | wie 26 | Gateway |
| 29 | wie 26 | erster DNS-Server |
| 2A | wie 26 | zweiter DNS-Server |
| 2B | 0/1 | Proxy |
| 2C | wie 26 | Proxy als Adresse |
| 2D | Text | Proxy als Name |
| 2E | hi, lo | Proxy-Port; danach Modul-Neustart |
| 2F | – | Meldung 30 (keine Quittung) |
| 31 | 1 / 0, Std, Min | Uhr automatisch / von Hand |
| 32 | Zone + 38 | Zeitzone, stellt die RTC um |
| 33 | 0/1 | Sommerzeit |
| 41 | Text | Sendername für Quelle 8 |
| 42 | Text | URL; beginnt sie mit `http://` oder `mms://`, ersetzt sie die alte, sonst wird angehängt |
| 43 | Typ | Sender starten, MIME-Typ = Typ + 48 (dezimal), Quelle 8 |
| 46 | Text | Album |
| 48 | Art, Anzahl hi/lo, Position hi/lo | Ordnerlage („AMX“) bei Quelle 4; schaltet ggf. mit DRC 25, 28, 27 weiter |
| 52 | – | Titel, Interpret, Album löschen (keine Quittung) |
| 55 | 1 / sonst | stumm an / aus |
| 5B | 0/1 | Netzwerk in Standby |
| 5C | 0/1 | Auto-Standby |
| 61 | 0 / 2 | Menü schließen / Update starten |
| 62 | 0 / sonst | ausschalten / aus Standby wecken |
| 71 | x, Nr, UTF-16BE | Anzeigetext Nr 00–38 ersetzen; 13, 20 und 21 ohne Wirkung (keine Quittung) |

Ohne Wirkung und ohne Antwort: 02, 05, 08, 09, 0C, 0F, 12, 15, 18, 1D, 24, 30, 37, 39, 3A, 3B, 3C, 3D, 3E, 3F, 40, 45, 47,
51, 54, 56, 5A, 5D, 5E, 5F, 60, 6D, 6E, 6F, 70 und alles über 71. Alle übrigen Nummern gehen an `ui_refresh()`; hat auch
diese keinen Eintrag, passiert nichts. Kommandos in dieser Sperrliste sind auch dann keine Anfrage, wenn sie in der oberen
Tabelle vorkommen (54, 60, 70).

**Kommando 06**

| Code | Wirkung |
|---|---|
| 00 | DRC 25 |
| 01 | DRC 27 |
| 02 | DRC 26 |
| 03 | DRC 28 |
| 04 | DRC 29 |
| 05 | DRC 97 |
| 06 | DRC 98 |
| 07, 08, 09, 0A, 0B | DRC 26, 1- bis 5-mal, Abstand rund 0,2 s |
| 0C, 0D, 0E, 0F, 10 | DRC 28, 1- bis 5-mal |
| 11 | Wiedergabe umschalten (nur Startseite und Standby) |
| 12 | DRC B2 |
| 13 | DRC B0, nicht bei AUX und Quelle 7 |
| 14 | DRC B1, nicht bei AUX und Quelle 7 |
| 15 | DRC C0 |
| 16 | DRC DC |
| 18, 19, 1A | Register 53 mit 00, 01, 02, nur Netzwerkquellen |
| 1E | Stummschaltung umschalten |
| 1F | Wiedergabe starten |
| 20 | Pause |

## Kurzantworten

### Register 11: Zustand des Moduls

| v1 | Bedeutung | Reaktion |
|---|---|---|
| 21 | bereit | USB-Umschaltung, DSP und Verstärker einrichten, CnE lesen, `g_module_ready` = 1 |
| 23 | im Bootloader 2 | Update-Zustand |
| 24 | Systemfehler | nur Konsole |
| 25 | bittet um Neustart | `28 24 20`, Handshake |
| 26 | „App → BL2“ | Verstärker aus, `28 21 20`, Zeitgeber und UARTs aus, **PIC springt nach 0x0200** |
| sonst | – | Konsole „exception“ |

### Register 32: Netzzustand

| v1 | Bedeutung |
|---|---|
| 30 | keine Adresse; bei Netzwerkquelle „Verbindung verloren“ |
| 31 | feste Adresse |
| 32 | DHCP-Adresse |
| 33 | Auto-IP; Meldung 37 zeigt trotzdem „nicht verbunden“ |

v2: 31 = Weg B (`g_net_link_b`, *wahrscheinlich* Kabel), 32 = Weg A (`g_net_link_a`, WLAN; der PIC fragt danach die
Qualität über F1 `11` ab). Bei 31 und 32 verbindet der PIC eine gewählte Netzwerkquelle neu und plant nach 3 s die
Update-Prüfung. Immer folgt Meldung 37.

### Register 51: Art des Streams

| v1 | Text der Konsole | Wirkung |
|---|---|---|
| 20 | Internal Radio | Stummschaltung angleichen, DRC BA |
| 21 | UPnP | Merker |
| 22 | USB | Merker |
| 27 | iPod over USB | Merker |
| 2A | AirPlay | AirPlay läuft; bei Quelle AirPlay sendet der PIC auf der Startseite DRC B3 und danach FA |
| 2F | DMR | Quelle 7 läuft |
| sonst | none | Merker löschen |

Jede Meldung 51 weckt das Gerät aus dem Standby, auch „none“.

### Register 6A: WPS und JBConnect (v2 zählt, v1 nur Konsole)

| v2 | Bedeutung |
|---|---|
| 30 | WPS erfolgreich |
| 35 | WPS: Zeit abgelaufen |
| andere außer 30 | auf den WPS-Seiten als Fehlschlag gewertet |
| 40 | NetLink wartet auf Verbindung (Anzeigestufe 1) |
| 41 | JBConnect fehlgeschlagen |
| 42 | JBConnect erfolgreich |
| 44 | Rechner ist mit dem Gerät verbunden |
| 81 | WLAN-Übernahme vom iPod beginnt („WiFi sharing“) |
| 82 | WLAN-Übernahme fehlgeschlagen |
| 20, 21, 22, 23, 24, 25, 33, 34 | *(offen)*, nur interne Merker |

### Übrige Kurzregister

| Reg | v1 | Bedeutung |
|---|---|---|
| 29 | 20 | Update in Ordnung |
| 29 | 21 | Ergebnis in v2: 20 Download ok, 21 CRC-Fehler, 22 Entschlüsselung, 23 kein Netz, 24 kein USB-Medium, 25 Datei fehlt, 26 Speicher voll |
| 29 | 22 | Fortschritt in v2, Prozent |
| 37 | 30, 31 | DHCP aus, an |
| 52 | – | nur Konsole |
| 7A | 00, 01, 03 | iPod/USB: abgezogen, nicht unterstützt, angeschlossen |
| 9B | 01, 02, 03, 04 | Anmeldung am Update-Server: ok, abgelehnt, belegt, Verbindungsfehler |
| 9E | 01, 02, 03, 04 | Download: ok, fehlgeschlagen, belegt, Verbindungsfehler |
| E2 | 01 | Abschalten freigegeben; der PIC schaltet ab |
| E3 | 00 | Zugriff erlaubt; bei AirPlay DRC E2 |
| E3 | 01 | Zugriff verhindert; außer bei AirPlay DRC E1 |
| E3 | 04 | belegt; außer bei AirPlay DRC DF |
| F7 | 03, 04, 05 | iPod extern versorgt: lädt nicht, lädt, geladen; nur Konsole |

## Blöcke vom Modul

| Reg | Inhalt | Wirkung |
|---|---|---|
| 25 | Version des Modul-Images, 13 Zeichen genutzt | Anzeige, Update-Vergleich |
| 26 | Version des Modul-Bootloaders, 13 Zeichen genutzt | Menü Version |
| 33 | MAC-Adresse, Text | Menü Netzwerk |
| 38 | IP-Adresse, Text | Menü Netzwerk |
| 3E | erster DNS-Server | Menü Netzwerk |
| 3F | zweiter DNS-Server | Menü Netzwerk |
| 40 | externe Steuerung, siehe unten | Quellenwechsel, Lautstärke |
| 45 | Wert der nächsten CnE-Anfrage | siehe unten |
| 47 | XML-Statusseite | `nowplaying.c: parse_now_playing()` |
| 5E | SSID | Konsole und Puffer |
| 69 | WLAN-Liste, XML | `nowplaying.c: parse_wifi_list()` |
| 6C | WPS-PIN | Anzeige |
| 9C | Update-Angaben, XML | `netupdate.c: update_xml_parse()` |
| CF | Uhrzeit: zehn Dezimalziffern, Sekunden | Tageszeit = Wert mod 86 400, wird in die RTC geschrieben |
| F0 | Fernkommando | siehe Register F0 |
| F1 | Testkommando | siehe Register F1 |

Der PIC rechnet bei CF keine Zeitzone ein. Das Modul muss also Ortszeit liefern.

### Externe Steuerung (Register 40)

Erstes Byte: 1 = Quelle 7 (DLNA), 3 = AirPlay, 4 = iPod.

| Modul sendet | Bedeutung | Antwort des PIC (`system.c: external_control_poll()`) |
|---|---|---|
| `id 01 01 00` | möchte übernehmen | `id 01 01 02` erlaubt oder `id 01 01 01` abgelehnt |
| `id 01 01 03` | hat übernommen | im Standby zuerst aufwecken, dann Quellenwechsel und `id 01 01 04`; bei iPod weckt schon `01` |
| `04 01 01 06` | *(offen)* | setzt `g16_3a68` = 0 |
| `01 05 00 00` | fragt Lautstärke ab | `01 05 01 wert` |
| `01 03 x wert` | Lautstärke 0–100 | nur bei Quelle 7 |
| `03 03 x wert` | Lautstärke 0–240, 0 = laut | nur bei AirPlay und Streamtyp 2A |
| `04 03 x wert` | Lautstärke 0–255 | nur bei iPod |

`id 01 01 05` sendet der PIC, wenn er die Quelle verlässt oder die Übernahme beendet. Abgelehnt wird id 1, wenn AirPlay
oder ein iPod aktiv ist (im Standby nie), und id 4, wenn kein iPod angeschlossen oder AirPlay aktiv ist. Id 3 wird immer erlaubt.
Vorkommende Aufrufe `module_command(id, zustand)`: 1 mit 1, 2, 4, 5; 3 mit 2, 4, 5; 4 mit 1, 2, 4, 5.
Eine Sekunde nach einer Änderung am Gerät (`g16_3632`) ignoriert der PIC Lautstärken vom Modul, damit sie nicht zurückspringt.

### CnE-Schlüssel beim Start (Register 45)

Werte sind Dezimaltext. „Speichern“ heißt: `system.c: system_power_off()` schreibt geänderte Werte beim Abschalten und
beim Wechsel in den Standby zurück.

| Nr | Schlüssel | Verwendung | Speichern |
|---|---|---|---|
| 0 | `cneDeron/Contrast` | Kontrast 0–255 | ja |
| 1 | `CommunicationSettings/Shell` | bei `TELNET` leuchtet die oberste Zeile | Tastenkombination |
| 2 | `cneDeron/MaxVol` | höchstens 99 | ja |
| 3 | `cneDeron/StarVolume` | Startlautstärke, 100 = aus | ja |
| 4 | `cneDeron/CurrentVolume` | letzte Lautstärke | ja |
| 5 | `cneDeron/Source` | Quelle; 6, 7 und > 8 werden zu 0 | ja |
| 6 | `cneDeron/AutoAdjust` | Uhr automatisch | ja |
| 7 | `cneDeron/TimeZone` | 0–24 | ja |
| 8 | `cneDeron/SummerTime` | 0/1 | ja |
| 9 | `cneDeron/Friendyname` | Gerätename | ja, auch sofort |
| 10 | `cneDeron/Language` | interner Wert 0–9 | ja |
| 11 | `cneDeron/SleepTime` | wird verworfen, Sleep-Zeit = 0 | nein |
| 12 | `SystemHost/HostVersion` | bei Abweichung wird die PIC-Version geschrieben | sofort |
| 13 | `cneDeron/SourceName1` | Name Quelle 0 | ja |
| 14 | `cneDeron/SourceName2` | Name Quelle 5 | ja |
| 15 | `cneDeron/SourceName3` | landet auf Platz 9, gespeichert wird Quelle 8 (V12) | ja |
| 16 | `cneDeron/SourceName4` | Name Quelle 1 | ja |
| 17 | `cneDeron/SourceName5` | Name Quelle 2 | ja |
| 18 | `cneDeron/SourceName6` | Name Quelle 3 | ja |
| 19 | `cneDeron/SourceName7` | wird verworfen | nein |
| 20 | `cneDeron/SourceName8` | wird verworfen | nein |
| 21 | `cneDeron/SourceName9` | wird verworfen | nein |
| 22 | `cneDeron/SourceName10` | Name Quelle 7 | ja |
| 23 | `cneDeron/SourceName11` | Name Quelle 4 | ja |
| 24 | `Networking/IpCfg/DeviceName` | bei Abweichung Register 58 | sofort |
| 25 | `cneDeron/Country` | Vergleich mit den Modellbits; bei Abweichung Sprache nach Region und F1 `14` | über F1 |
| 26 | `cneDeron/AutoStandby` | 2 = Vorgabe: EU an, sonst aus | ja |
| 27 | `cneDeron/NetworkSetup` | Netz in Standby; 2 = Vorgabe: EU aus, sonst an | ja |
| 28 | `cneDeron/LanguageSetup` | 2 = noch nicht eingerichtet | ja, auch sofort |
| 29 | `cneDeron/ClockSetup` | 2 = noch nicht eingerichtet | ja |

Nur geschrieben werden (Kommandos 25 bis 2E): `Networking/IpCfg/Config1/DHCPClient`, `…/IP`, `…/Mask`, `…/DefGW`,
`…/DNSSrv1`, `…/DNSSrv2`, `…/Proxy`, `…/ProxyServer`, `…/ProxyServerPort`.

Nach der letzten Antwort sendet der PIC die Meldungen aus `ui_refresh()` zu 1C, 11, 0E, 23, 01, 14, 0B, 59, 64, 66, 68, 6A,
6C, 38, 04, 53 und 58.

## Codes

**Sprache** (Kommando 13, Meldung 15 ↔ intern): 0↔0, 1↔2, 2↔1, 3↔3, 4↔6, 5↔7, 6↔4, 7↔5, 8↔9, 9↔8. Vorgaben nach Region:
CN intern 9, JP intern 8, NA und EU intern 0.

**Zeitzone** (`rtc_menu.c`): intern 0–24 entspricht +12 h bis −12 h. `CE 20` verwendet diese Codes (hexadezimal):

| intern | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Stunden | +12 | +11 | +10 | +9 | +8 | +7 | +6 | +5 | +4 | +3 | +2 | +1 | 0 |
| Code | 20 | 1F | 1E | 1C | 1B | 1A | 18 | 15 | 13 | 11 | 10 | 0F | 0E |

| intern | 13 | 14 | 15 | 16 | 17 | 18 | 19 | 20 | 21 | 22 | 23 | 24 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Stunden | −1 | −2 | −3 | −4 | −5 | −6 | −7 | −8 | −9 | −10 | −11 | −12 |
| Code | 0D | 0C | 0B | 09 | 08 | 07 | 06 | 05 | 04 | 03 | 02 | 01 |

## Was die echte Modul-Software sendet

Beobachtet mit Denons Modul-Firmware im Emulator (`tools/kopplung/`), Werkseinstellungen, ohne Internet.

- **Vor der Bereitmeldung** `11 21` schickt sie von sich aus: 25, 37, 38, 39 (Netzmaske), 3A (Gateway), 3E, 3F, 3B, 3C, 3D (Proxy), 33, 5C, 5D,
  5E, 65, 66, danach mit Netz noch einmal 38, 39, 3A, 3E und 32. Der PIC übergeht 39 bis 3D, 5C, 5D, 65, 66 und später 56.
- **Quellennamen ab Werk** (SourceName1 bis 11): iPod, AUX, Internet Radio, Preset1 bis Preset6, Music Server, USB.
- **Nach dem Neuschreiben des Ländercodes** (F1 `14`) überträgt sie alle Anzeigetexte mit F0 `71` und bittet mit `11 25` um einen Neustart.
- **Statusseiten** (Block 47) kommen in Stücken zu höchstens 256 Bytes. Der PIC wertet jedes Stück für sich aus.
- **Update-Prüfung ohne Internet:** `9B 04` nach rund 20 s.

## XML-Inhalte

Beide Auswerter suchen feste Zeichenfolgen, sie sind keine XML-Parser. Schreibweise und Abstände müssen genau stimmen.

### Statusseite (Block 47, `parse_now_playing()`)

| Erkennung | Inhalt | Wirkung |
|---|---|---|
| Beginn `<view id="msg">`, darin `t id="l`, Zeichen 10 ist `0` | Meldungszeile 0, Text ab Zeichen 13 (nur Quellen 1, 2, 3, 4, 8) | „Connection Down“, „Server Disconnected“, „Server Error“, „Network problem“: Verbindung verloren. „No Device“: Quelle 4 nicht unterstützt |
| `id="ar`, Zeichen 12 ist `<` | kein Interpret | löscht den Interpreten bei AirPlay |
| `id="re`, Zeichen 12 | `r` → 2, `t` → 1, `e` → 0 | Wiederholen, Meldung 4C |
| `id="sh`, Zeichen 13 | `t` → 1, `e` → 0 | Zufall, Meldung 4D |
| `id="bi` | Text ab Zeichen 13 | Bitrate, Meldung 50 |
| `id="buf` | Text ab Zeichen 30 | Puffer in Prozent; `100` beendet die Wartepunkte |
| `n id="p` | Text ab Zeichen 12 | Wiedergabe: vier Zeichen (`play`) → läuft, `pause`, `empty`; Meldung 49 |

„Zeichen n“ zählt ab dem ersten Zeichen der Erkennung, beginnend mit 0. Ein Text endet vor dem nächsten `</`.
Titel, Interpret und Album kommen **nicht** von hier, sondern über F0 mit 1E, 1F und 46.

### WLAN-Liste (Block 69, `parse_wifi_list()`)

Erkannt werden `<ssid>`, `<quality>` und `<supported>`. Bei `<supported>true` übernimmt der PIC das Netz.
`</bss_list>` setzt die Auswahl auf den ersten Eintrag. Leerzeichen und Steuerzeichen im Inhalt werden verworfen, SSIDs mit
Leerzeichen kommen also verstümmelt an. Der Zustand bleibt über Blöcke hinweg erhalten, eine Liste darf auf mehrere Blöcke
verteilt sein. Eintrag n liegt ab RAM 0x2BD2 + 73·n: SSID, an Offset 50 die Qualität.
