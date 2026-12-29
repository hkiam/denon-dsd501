# Changelog

Teil A beschreibt, was **Denon** zwischen den beiden Original-Versionen geändert hat, Teil B **unsere** Änderungen am Nachbau.
Neueste Einträge stehen oben. Regeln für neue Einträge am Ende.

---

## A. Original-Firmware von Denon

Im Dump liegen zwei Versionen. Beide sind vollständige Anwendungen ab 0x5000 mit je 309 248 Bytes, beide ohne Bootloader.

| | V508 | V510 |
|---|---|---|
| Datei in `original/` | `501app_conv_div0001.*` | `501app_conv_div0002.*` |
| Startmeldung UART1 | `V508 DSD500` | `V510 DSD500` |
| schreibt `SystemHost/HostVersion` | `508` | `510` |
| SHA-1 der `.bin` | `face433932b45ce10608896cbadb99774cbfdbbf` | `a9ca94aac3a0dcc81e6e0c2f9acc33c5df3e5f92` |
| Rolle im Projekt | frühere Vorlage, Git-Tag `mcu-pic-v508` | **aktuelle Vorlage** |

Es sind wahrscheinlich keine Varianten für verschiedene Hardware (Begründung in `docs/07`, 7.4). V509 liegt nicht vor. Die Gründe für die Änderungen sind nicht dokumentiert; die Spalte „Wirkung“ ist aus dem Code abgeleitet und
nicht am Gerät beobachtet.

### V510 gegenüber V508

**Übernahme durch AirPlay, DLNA und iPod** (`system.c: external_control_poll()`)

| Nr. | V508 | V510 | Wirkung |
|---|---|---|---|
| 1 | DLNA-Anfrage wird abgelehnt, wenn AirPlay oder ein angeschlossener iPod die Quelle ist | im Standby wird sie trotzdem erlaubt | DLNA kann das schlafende Gerät übernehmen |
| 2 | DLNA-Übernahme weckt nur, wenn die Quelle weder AirPlay noch iPod ist | weckt im Standby bei jeder Quelle und wechselt zu DLNA | kein Übernehmen mehr, bei dem das Gerät im Standby bleibt |
| 3 | AirPlay: erst Quelle wechseln, `03 01 01 04` senden, **danach** aufwecken | **zuerst** aufwecken, dann Quelle wechseln und melden | Verstärker und Anzeige sind bereit, bevor die Übernahme gemeldet wird |
| 4 | iPod-Übernahme weckt nicht | weckt aus dem Standby | iPod-Wiedergabe schaltet das Gerät ein |

Zu Nr. 3: Beim Aufwecken über diesen Weg ist `g8_3856` = 1. Damit entfällt der Wechsel auf iPod in `standby_control(0)` in beiden
Versionen. Sicher belegt ist daher nur die geänderte Reihenfolge.

**Einschlafen** (`system.c: standby_control(1)`)

| Nr. | V508 | V510 | Wirkung |
|---|---|---|---|
| 5 | nur bei Quelle DLNA wird `g16_385c` = 200 gesetzt, die Quelle bleibt | bei DLNA **und AirPlay**; zusätzlich Wechsel auf Quelle iPod mit `source_changed()` | Das Gerät gibt die Übernahme beim Einschlafen ab |

**Weiteres**

| Nr. | Stelle | V510 | Wirkung |
|---|---|---|---|
| 6 | `ui_update.c: link_dispatch()`, Register 51 (hex) mit Wert 2A bei Quelle AirPlay | ruft zusätzlich zweimal `key_enter()` auf | auf der Startseite sendet der PIC dem Modul von sich aus DRC B3 (Pause) und dann FA (Wiedergabe); in einem Menü wirkt es als Eingabe (V23 in `docs/08`) |
| 7 | `system.c: stock_main()` | Testausgabe `123/r/n` auf UART1 entfernt | nur Diagnose |
| 8 | `system.c: system_boot()` und Anfangswert von `g16_3720` | 510 statt 508 | Startmeldung, Versionsmenü, `HostVersion`, Update-Vergleich |

**Unverändert** sind alle übrigen der 346 Funktionen, die RAM-Adressen, Texte, Schriften, Verstärker- und DSP-Tabellen und die Config-Words.
Durch den entfallenen Text liegen alle Texte und Tabellen ab 0xE60C um 8 Bytes tiefer; auch Funktionsadressen haben sich verschoben.

**Wie verglichen wurde:** alle 346 Funktionen Befehl für Befehl, 298 davon zusätzlich dekompiliert, dazu alle Datenbereiche.

---

## B. Nachbau

### Unveröffentlicht: Umstellung auf V510 (2026-12-28)

**Firmware**
- **Behoben:** `build/dsd501.hex` enthielt keine Config-Words. Über ICSP geschrieben, hätten Takt und Watchdog andere Einstellungen
  bekommen können. Das HEX ist jetzt vollständig und wird beim Bau zurückgelesen und verglichen. Die `.bin` war immer richtig.
- Alle acht Änderungen aus Teil A übernommen. Vorlage für Bau und Test ist jetzt `div0002`.
- Versionsnummer der Startmeldung als `FW_VERSION` in `src/fw.h`.
- Alle Text- und Tabellenadressen, Funktionsadressen, Sprungmarken und Adresskommentare auf V510 umgestellt.
- Platz für eigene Texte 580 statt 572 Bytes.

**Prüfstand**
- Neue Testphase „Kombinationen“: verändert alle verglichenen Variablen gleichzeitig und prüft jeden neuen Pfad durch eine Funktion.
- Ein Testaufruf mit unbekanntem Namen schlägt jetzt fehl, statt „0/0 gleich“ zu melden.
- Blinde Flecken geschlossen: Speicherstand bei jedem Unteraufruf, Inhalt übergebener Stackpuffer und Bilder und längere Läufe bei
  Schrittlimit werden jetzt mitverglichen. Der Nachbau besteht auch damit.
- Der Integrationstest erkennt Ergebnisse des Originals, die von nie belegtem Stack abhängen, und meldet sie. Drei Stellen gefunden
  (`docs/07`, 7.3), darunter ein echter Fehler im Original: `ir_volume_repeat()` gibt teils Zufallswerte zurück, der Nachbau 0.
- Gegenprobe mit 834 absichtlich eingebauten Fehlern: 95 % der wirksamen werden gefunden. Einzelheiten in `docs/06-entwicklerhandbuch.md`.

### Stand V508, Git-Tag `mcu-pic-v508` (2026-12-28)

- **Behoben, Bau:** `build.sh` verwendete ein veraltetes Linkerskript weiter; ein frischer Checkout ergab ein anderes Abbild.
- **Behoben, Test:** `flash_read_word()` wurde mit Adressen geprüft, an denen beide Abbilder verschieden sein müssen.
- **Neu:** `simtest.py` prüft den eigenen Emulator gegen Microchips Simulator `sim30`.
- **Neu:** `check_dump.py` und `notfall_image.py` zum Sichern des Bootloaders.
- **Neu:** Dokumentation in `docs/`, Liste zurückgestellter Verbesserungen.
- **Neu:** Platz für Erweiterungen (512 Bytes RAM, eigene Texte), Starttest im Bau.
- **Lesbarkeit:** Namen für Variablen, Texte, Register, Seiten und Funktionen; strukturierter Kontrollfluss.
- **Grundlage:** Original dekompiliert, 300 Funktionen in C, Einzel- und Integrationstest gegen das Original.

### Davor

Handgeschriebene Teilfirmware (Start, SPI-Verbindung, Verstärker, Bedienung). Sie bildete das Original nicht vollständig nach und
wurde komplett ersetzt.

---

## Regeln für neue Einträge

- Neueste oben, Gruppen **Firmware**, **Prüfstand**, **Dokumentation**.
- Jede **gewollte Abweichung vom Original** einzeln nennen: Funktion, Verhalten vorher und nachher, Nummer aus `docs/08-verbesserungen.md`.
- Festhalten, was am Gerät geprüft wurde. Bisher: nichts.
