# Fehler des Originals und offene Fragen

Der Nachbau verhält sich absichtlich wie das Original, einschließlich seiner Fehler. **Nichts davon ist bisher behoben.** Die Nummern sind fest
und werden in anderen Dokumenten benutzt.

## Speicherfehler durch Daten von außen

| Nr. | Stelle | Problem |
|---|---|---|
| V1 | `link.c: link_receive()` | Blocklänge ungeprüft; ab 297 Bytes wird der Zustand des Links überschrieben |
| V2 | `nowplaying.c: parse_wifi_list()` | SSID bis 255 Zeichen in einen 34-Byte-Puffer auf dem Stack; nach 11 Netzen werden fremde Variablen überschrieben |
| V3 | `nowplaying.c: parse_now_playing()` | Feldinhalte ungeprüft in Puffer von 4 und 18 Bytes |
| V4 | `ui_update.c: handle_remote_command()` | Länge wird nicht auf zu kleine und zu große Werte geprüft; Kommando 22 prüft das falsche Byte. **Ein leerer Gerätename (F0 `1B` ohne Text) überschreibt den Speicher und lässt den PIC abstürzen** (im Simulator gezeigt) |
| V5 | `ui_update.c: link_dispatch()` | Texte der Register 33, 38, 3E, 3F, 5E, 6C ungeprüft in feste Puffer |
| V6 | `netupdate.c: update_xml_parse()` | Feldnamen und -inhalte ungeprüft |
| V7 | `ui_views.c: draw_icon8()`, `draw_icon16()`, `oled.c: oled_draw_text_ram()` | keine Grenze zur Puffergröße |

## Hängenbleiben

| Nr. | Stelle | Problem |
|---|---|---|
| V8 | `timers.c: isr_timer3()` | Die Zeitgrenze für Update-Pakete (`g16_3c76`) zählt niemand herunter; geht ein Paket ganz verloren, steht das Update für immer (im Simulator gezeigt). Kommt es nur unvollständig an, fordert der PIC es neu an |
| V9 | `link_ctrl.c: link_wait_req_low_high()` | wartet beim Start ohne Zeitgrenze auf das Modul |
| V10 | `dsp.c` | alle Warteschleifen ohne Zeitgrenze; ein stummer DSP hält die Firmware an |
| V11 | `link.c: module_power_cycle()` | SPI1 bleibt danach langsam, auch für DSP und Flash. Der Neustart des Moduls gelingt trotzdem (mit Denons Modul-Software im Emulator) |
| V27 | `link_dispatch()`, `menu_network_standby()` | Der Hinweis „Netzwerk in Standby“ nach dem Start (EU-Geräte, Einstellung aus) läuft innerhalb der Meldungsauswertung. Startet das Modul währenddessen neu, öffnet er sich in sich selbst; nach einigen Malen läuft der Stack über |
| V28 | `system.c: stock_main()`, `fw_update_start()` | Fehlt der DSP, öffnet und schließt sich nach dem Menü endlos die Update-Seite, rund fünfmal je Sekunde; jedes Mal geht `28 21 20` („in den Bootloader 2“) ans Modul |

## Falsches Verhalten

| Nr. | Stelle | Problem |
|---|---|---|
| V12 | `link_dispatch()`, `system_power_off()` | `SourceName3` wird an anderer Stelle geladen als gespeichert; der Name von Quelle 8 erscheint nie |
| V13 | `system.c: system_poll()` | Auto-Standby aus einem Menü schaltet immer ganz aus, auch bei „Netzwerk in Standby“ |
| V14 | `system.c: stock_main()` | Die Uhr im Standby wird aufgerufen, aber nie gezeichnet |
| V15 | `buttons.c: button_hold()`, `menu_factory_reset_confirm()` | Schutzcode 2 wird aus dem falschen Byte gelesen |
| V16 | `ir.c: ir_command()` | Mute auf der Fernbedienung schaltet nicht stumm |
| V17 | `link.c: cne_command()`, `cne_write()` | Längenbyte durch 265 statt 256 geteilt; folgenlos bis Länge 255 |
| V18 | `console.c: dsp_update()` | Paketnummer ab Byte 2 falsch zusammengesetzt |
| V23 | `link_dispatch()`, Register 51 = 2A | löst zweimal „Play“ aus, auch wenn ein Menü offen ist (neu in V510) |
| V24 | `source.c: ir_volume_repeat()` | gibt teils einen zufälligen Wert zurück; der Nachbau liefert 0 |
| V25 | `amp.c: amp_mute()`, `amp_unmute()` | sperren I2C1 nicht; eine Berührung im falschen Moment stört den Zugriff auf den Verstärker |
| V26 | `dsp.c: dsp_boot_check()`, `menu_update.c` | Die DSP-Version wird mit führendem Leerzeichen gemerkt (`" 1.05"`) und als Text verglichen. Nennt der Server sie ohne Leerzeichen, gilt sie immer als neuer. Was Denons Server schickt, ist *(offen)* |

Kleineres: Auf der Konsole erscheint bei den Registern 33, 38, 3E, 3F ein leerer Text statt der Adresse. Namen über 15 Zeichen laufen in
Meldung 0C in den nächsten Eintrag.

## Aufräumen, falls die Firmware einmal eingesetzt wird

- V19: unbenutzte Funktionen entfernen, zum Beispiel `reg_read16()`, `cne_write_ssid()`, `set_sound_volume()`, `button_ext_hold()`,
  `menu_audyssey_test()`, `settings_append()`, `oled_test_pattern()`, `extflash_read_id()` und die leeren `fn_…`
- V20: den Bootloader über CONFIG3 gegen Überschreiben schützen. Solche Bits lassen sich teils nur durch Komplettlöschung zurücknehmen
- V21: lange `delay()` durch Zeitgeber ersetzen, erst danach Timer 2 entlasten
- V22: restliche `g8_…`, `vN` und `tN` benennen

## Offene Fragen

**Hardware:** Inhalt des Bootloaders. Zweck von RB11, RE2, RE4, RC13, RD10. Hat Request (RD5) einen Pull-down? Genaue Typen von
Touch-Controller und Uhr.

**Protokoll:** Bedeutung der DRC-Codes 01, 04, 1E, 97, 98, 9A, C4, DA und der Navigationscodes 25 bis 29. Welcher von C0 und DC
Wiederholen ist und welcher Zufall. Register 30, 49 und 53. Register 6A mit 20–25, 33, 34. Block 40 mit `04 01 01 06`. Register
56, 5C, 5D, 65 und 66, die das Modul beim Start sendet und der PIC übergeht.
