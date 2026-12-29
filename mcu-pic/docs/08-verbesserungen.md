# 8. Verbesserungen (zurückgestellt)

**Stand: Original V510** (2026-12-28). V1 bis V18 stammen schon aus V508 und sind in V510 nicht behoben: die meisten direkt am
heutigen Code nachgeprüft, V3, V5, V6, V7 und V14 über den Versionsvergleich (dort hat Denon nichts geändert). V23 kam erst mit V510 dazu.

**Nichts davon ist umgesetzt** (Ausnahme V24, siehe Ende). Die Firmware bleibt vorerst vollständig beim Verhalten des Originals V510; der Test gegen das Original muss
für alle Funktionen gelingen. Diese Liste sammelt, was später bewusst abweichen soll. Fundstellen und Einzelheiten stehen in
[Kapitel 7.3](07-offene-punkte.md).

Bei der Umsetzung je Punkt: eigener Commit, geänderte Funktionen nennen, alle übrigen Funktionen bleiben im Test gleich.

## Priorität 1: Speicherfehler durch Daten von außen

| Nr. | Funktion | Todo |
|---|---|---|
| V1 | `link_receive()` | Blocklänge begrenzen, überzählige Bytes lesen und verwerfen |
| V2 | `parse_wifi_list()` | SSID auf Puffergröße kürzen, höchstens 11 Netze übernehmen |
| V3 | `parse_now_playing()` | Feldinhalte vor dem Kopieren begrenzen |
| V4 | `handle_remote_command()` | Längenfeld auf Unter- und Obergrenze prüfen; Kommando 22 auf das übernommene Byte prüfen |
| V5 | `link_dispatch()` | Texte der Register 33, 38, 3E, 3F, 5E, 6C begrenzen |
| V6 | `update_xml_parse()` | Feldnamen und -inhalte begrenzen |
| V7 | `draw_icon8()`, `draw_icon16()`, `oled_draw_text_ram()` | Breite auf den Puffer begrenzen |

## Priorität 2: Hängenbleiben

| Nr. | Funktion | Todo |
|---|---|---|
| V8 | `isr_timer3()` | Zeitüberwachung `g16_3c76` für Update-Pakete tatsächlich herunterzählen |
| V9 | `link_wait_req_low_high()` | Zeitgrenze beim Start |
| V10 | `dsp.c`, Warteschleifen | Zeitgrenze und Fehlermeldung statt Stillstand |
| V11 | `module_power_cycle()` | SPI1 nach dem Neustart wieder auf 4 MHz stellen |

## Priorität 3: Falsches Verhalten

| Nr. | Funktion | Todo |
|---|---|---|
| V12 | `link_dispatch()` / `system_power_off()` | `SourceName3` auf demselben Platz laden und speichern |
| V13 | `system_poll()` | Auto-Standby aus Menüs: Einstellung „Netzwerk in Standby“ beachten |
| V14 | `stock_main()` / Zeichenfunktionen | Uhr im Standby anzeigen oder den wirkungslosen Aufruf entfernen |
| V15 | `button_hold()`, `menu_factory_reset_confirm()` | Schutzcode 2 aus Byte 1 lesen |
| V16 | `ir_command()` | Mute-Taste der Fernbedienung stummschalten lassen |
| V17 | `cne_command()`, `cne_write()` | Längenbyte durch 256 statt 265 teilen |
| V18 | `dsp_update()` | Paketnummer richtig zusammensetzen |
| V23 | `link_dispatch()`, Register 51 = 2A (**neu in V510**) | zweimal `key_enter()` nur auf der Startseite ausführen, dort sendet es B3 und FA. In einem Menü löst es sonst Eingaben aus |

## Priorität 4: Aufräumen und Absichern

| Nr. | Bereich | Todo |
|---|---|---|
| V19 | unbenutzte Funktionen | entfernen (Liste in Kapitel 7.3), schafft Platz |
| V20 | Bootloader-Schutz | Segmentschutz für 0x0000–0x4FFF prüfen (CONFIG3). Vorsicht: Solche Bits lassen sich teils nur durch Komplettlöschung zurücknehmen, das wäre selbst eine Gefahr für den Bootloader |
| V21 | `delay()` | lange Wartezeiten durch Zeitgeber ersetzen |
| V22 | Bezeichner | restliche `g8_…`, `vN`, `tN` benennen, sobald Belege vorliegen |

## Schon anders als im Original

| Nr. | Funktion | Stand |
|---|---|---|
| V24 | `ir_volume_repeat()` | Das Original gibt in mehreren Zweigen einen zufälligen Wert zurück, der Nachbau immer 0. Unvermeidbar, weil der Originalwert undefiniert ist; nichts zu tun |
