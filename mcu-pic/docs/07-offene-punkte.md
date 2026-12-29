# 7. Offene Punkte und verdächtige Stellen

## 7.1 Offen

**Hardware**

- Inhalt und Verhalten des Bootloaders, Bedeutung des Merkers 0x50FE
- Bedeutung der Versorgungsleitungen RB11, RE2, RE4, RF1, RC13, RD10
- Pull-down an Request (RD5)
- Touch-Register BB, genaue Typen von Touch-Controller und RTC
- Baudratenfehler von rechnerisch −3,5 % an beiden UARTs am Gerät

**Protokoll**

- DRC-Codes 01, 04, 1E, 97, 98, 9A, C4, DA; Zuordnung von C0 und DC zu Wiederholen und Zufall
- genaue Bedeutung der Navigationscodes 25 bis 29
- Register 49, 53 und 30 (nur aus dem Zusammenhang gedeutet)
- Register 6A mit 20–25, 33, 34; Block 40 mit `04 01 01 06`
- Zuordnung der Quellen 1, 2, 3 zu Internetradio, Server, Favoriten
- letztes Byte der UART2-Pakete
- wann das Modul Request wieder auf low legt

In `regs.h` benannt, aber von der C-Firmware weder gesendet noch ausgewertet: Register 39, 3A, 46, 66, 6B, E1, F6.

## 7.2 Widersprüche zu älteren Unterlagen

| Unterlage | Aussage | Befund |
|---|---|---|
| `re/20`, `re/99`, `firmware/hardware-bringup.md` | SPI1 „Mode 2“ | CON1 = 027F heißt CKP = 1, CKE = 0: Modus **3** in üblicher Zählung |
| `re/00`, `re/10`, `FORMAT.md` (frühere Fassung) | `div0001` und `div0002` seien derselbe Build | zwei Versionen, V508 und V510 (7.4) |

## 7.3 Verdächtige Stellen im Code

Alle entsprechen dem Original; nach „Wirkung“ geordnet.

**Speicherfehler durch Daten vom Modul**

| Stelle | Problem |
|---|---|
| `link.c: link_receive()` | Blocklänge ungeprüft; ab 297 Nutzbytes wird `g_link_flags` überschrieben |
| `nowplaying.c: parse_wifi_list()` | SSID bis 255 Zeichen in einen Puffer von 34 Bytes auf dem Stack |
| `parse_wifi_list()` | Zahl der Netze unbegrenzt; nach 11 Einträgen zu 73 Bytes beginnt bei 0x2EFC `saved_source_names` |
| `nowplaying.c: parse_now_playing()` | Feldinhalte ohne Prüfung in 4 und 18 Bytes auf dem Stack |
| `ui_update.c: handle_remote_command()` | Länge `d0 − 2` bzw. `d0 − 3` ohne Prüfung auf zu kleine und zu große Werte |
| `ui_update.c: link_dispatch()` | Texte der Register 33, 38, 3E, 3F, 5E, 6C ohne Prüfung in feste Puffer |
| `netupdate.c: update_xml_parse()` | Feldnamen und -inhalte ohne Längenprüfung |
| `ui_views.c: draw_icon8()`, `draw_icon16()`, `oled.c: oled_draw_text_ram()` | keine Grenze zur Puffergröße |

**Hängenbleiben**

| Stelle | Problem |
|---|---|
| `link_ctrl.c: link_wait_req_low_high()` | keine Zeitgrenze beim Start |
| `dsp.c` | alle Warteschleifen ohne Zeitgrenze; ein stummer DSP hält die Firmware an |
| `g16_3c76` (UART2) | wird auf 5000 gesetzt und auf 0 geprüft, aber nirgends im C-Code heruntergezählt. Die Meldung „timeout 2 sec“ kann so nicht kommen; geht ein Paket verloren, bleibt das Update stehen |
| `link.c: reg_read16()` | lässt bei Zeitüberschreitung CS low; ohne Aufrufer |

**Falsche Werte**

| Stelle | Problem |
|---|---|
| `link_dispatch()`, CnE-Schritt 15 | `SourceName3` wird auf Platz 9 geladen, beim Abschalten aber mit Platz 8 verglichen und gespeichert. Der gespeicherte Name von Quelle 8 wird nie angezeigt |
| `handle_remote_command()`, Kommando 22 | prüft d1 ≤ 99, übernimmt aber d2 ungeprüft |
| `buttons.c: button_hold()`, `menu_factory_reset_confirm()` | Schutzcode 2 erhält den Wert von Byte 0 statt Byte 1 |
| `console.c: dsp_update()` | Paketnummer: Byte 2 um 2 statt 16 Bit geschoben, Byte 3 um 8 statt 24 |
| `link.c: cne_command()`, `cne_write()` | Längen-High-Byte durch 265 statt 256 geteilt |
| `link_dispatch()`, Register 33, 38, 3E, 3F | die Konsole zeigt den geleerten lokalen Puffer statt der Adresse |
| `link_dispatch()`, Register 29 | läuft in die Auswertung von 9B weiter; ohne Folgen, weil v1 dort nicht vorkommt |
| `ui_refresh()`, Meldungen 45, 4F, 50 | innere Länge fest 3 |
| `ui_refresh()`, Meldung 0C | Namen über 15 Zeichen laufen in den nächsten Eintrag |
| `ir.c: ir_command()` | Mute auf der Fernbedienung schaltet nicht stumm |
| `system.c: system_poll()` | Auto-Standby schaltet aus einem Menü heraus immer ganz ab, auch wenn „Netzwerk in Standby“ gewählt ist; `stock_main()` unterscheidet |
| `system.c: stock_main()`, Standby | ruft bei Auto-Standby = 0 `oled_show_clock()` auf; auf Seite 10 zeichnet `oled_draw_bitmap16()` aber nichts, die Uhr erscheint also nicht |
| `link.c: module_power_cycle()` | SPI1 bleibt langsam, auch für DSP und Flash |

**Nie belegte Variablen im Original.** Hier hängt das Ergebnis von zufälligen Resten auf dem Stack ab. Der Nachbau liefert stattdessen 0
oder einen festen Inhalt. Beides ist gleichwertig, weil jeder Interrupt diese Reste überschreiben kann.

| Stelle | Wann | Folge im Original |
|---|---|---|
| `source.c: ir_volume_repeat()` | Taste auf der Fernbedienung gehalten, außer Nächster, Voriger und Power | Rückgabewert zufällig, landet in `g_last_key`. Zufällig 9D oder 6C würde Netzwerk-Reset oder WPS auslösen |
| `ui_views.c: draw_time_zone_item()` | Zeitzonen-Index außerhalb der Liste | zufälliger Text; kommt im normalen Ablauf nicht vor |
| `ui_views.c: draw_clock_menu_item()` | Einstellwert außerhalb des Bereichs | wie oben |

**Toter Code** (kein Aufrufer im C-Code): `reg_read16()`, `cne_write_ssid()`, `set_device_name()`, `module_wifi_reset()`,
`enter_standby_mode()`, `source_select_by_priority()`, `cne_read_url()`, `cne_write_url()`, `set_sound_volume()`,
`button_ext_hold()`, `poll_inputs()`, `menu_message_ok()`, `menu_audyssey_test()`, `settings_append()`, `settings_load_last()`,
`dsp_flash_erase_all()`, `dsp_flash_erase_all_wait()`, `pps_unlock()`, `oled_test_pattern()`, `oled_test_pattern_i2c1()`,
`i2c1_read_reg()`, `uart2_putc()`, `extflash_read_id()`, `extflash_read_jedec_id()`, `extflash_read_to()`, `extflash_program_page()`,
`extflash_write_status()` und die meist leeren `fn_…`. `source_select_by_priority()` ruft nur sich selbst auf. `enter_sleep_mode()` wird nur erreicht, wenn das Gerät schon im Sleep-Zustand ist, und damit nie.
Die Zweige für die Tastenwerte 9D und 6C in `system_poll()` sind im Nachbau ebenfalls nicht erreichbar, im Original nur durch
den Zufallswert aus `ir_volume_repeat()` (siehe oben).

## 7.4 Zwei Original-Versionen: V508 und V510

`original/` enthält zwei Versionen: `div0001` = V508 und `div0002` = **V510, die Vorlage dieses Nachbaus**. Alle Unterschiede stehen im
[Changelog](../CHANGELOG.md), Teil A.

**Welche läuft auf dem Gerät?** *(wahrscheinlich)* V510. Der PIC liest beim Laden der Einstellungen `SystemHost/HostVersion` und
überschreibt den Wert mit seiner eigenen Versionsnummer, wenn beide abweichen (`ui_update.c: link_dispatch()`, CnE-Schritt 12). Laut Nutzer
steht dort 510. Der Schluss gilt nur, wenn der Wert aus dem laufenden Gerät stammt. Endgültig zeigt es die Startmeldung auf UART1 oder der
ICSP-Auszug (`tools/check_dump.py`).

**Sind es Varianten für verschiedene Hardware?** Nach allem, was vorliegt, nein *(wahrscheinlich)*:

- Hardwarevarianten erkennt die Firmware beim Start selbst, über Widerstände an RB5, RB4 und RB3 (`system.c: system_boot()`,
  `g_model_flags`). Das Service-Manual der DSD-500 nennt diese Pins „For destination setting Pin“ (S. 61). Bits 0 und 1 = Region (CN, NA, JP, EU),
  Bit 2 = Farbe (B, W). V508 und V510 enthalten beide alle Varianten und werten sie gleich aus.
- Beide greifen auf dieselben Hardwareregister gleich oft zu; Config-Words, Verstärker- und DSP-Tabellen sind identisch.
- Alle Unterschiede betreffen die Übernahme durch AirPlay, DLNA und iPod sowie das Einschlafen und wirken wie Fehlerbehebungen.
- Der PIC bietet ein Update nur an, wenn seine Nummer **kleiner** ist als die des Servers. Die Nummern sind also als Reihenfolge gedacht.

*(offen)* Was „division“ auf dem Server bedeutet. Denkbar sind Verteilkanäle, etwa nach Region oder Modell, die verschieden weit aktualisiert
wurden. Der PIC-Code kennt den Begriff nicht. Versionshinweise von Denon zu 508 oder 510 waren nicht zu finden.
