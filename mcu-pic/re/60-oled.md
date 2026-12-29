> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 60 — OLED / Display / Touch (Welle 8, statisch extrahiert)

Grundlage: `tools/work/out_full/listing.txt`. Ziel: den lokalen Display-/Touch-Pfad identifizieren und —
soweit aus Flash dekodierbar — nachbauen (`src/oled.c`/`.h`), Rest als präzise `TODO(HW)`-Capture-Spec.

## Bus-Ausschluss (Negativ-Befunde)
- **SPI2: 0 Operand-Referenzen** (`SPI2STAT/CON/BUF 0x0260–0x0268`). Display NICHT an SPI2.
- Der einzige weitere Teilnehmer am **SPI1**-Bus ist ein **Config-/Kalibrier-Flash** (CS=**RF2**,
  `LATF2`): Treiber `0x046330` sendet `0x90,0x00,0x00,<arg>,0xFF`, `0x046378` sendet `0x9F…` → klassische
  **JEDEC-ID / Read-ID** eines seriellen Flash/EEPROM, **kein Display**.
- I2C2 ist aktiv, aber die UI-Textpfade zeigen dorthin nicht; das Gerät an I2C2 ist unbestimmt (`TODO(HW)`).

## Gefundener lokaler Panel-Bus (bit-bang, MSB first)
**Pin-Init — Stock `0x0410a8` (verbatim übernommen in `oled_init`):**
```
0x0410ac  LATF3 = 1     ; RF3 = CS/Latch, idle HIGH
0x0410b0  TRISF3 = 0    ; RF3 Ausgang
0x0410b4  TRISD1 = 0    ; RD1 Ausgang
0x0410b8  LATD1 = 0
0x0410bc  TRISD2 = 0    ; RD2 Ausgang
0x0410c0  LATD2 = 0
0x0410c4  TRISD3 = 1    ; RD3 Eingang (Read-back / DIN)
```
**Byte-Transfer — Stock `0x0410d0` (Rahmen) + `0x041134` (Shift):**
- CS low um den Transfer (`bclr LATF3` @0x0410f0), CS high danach.
- 8-Bit-Schleife **MSB zuerst**: Bit-Index läuft 7→0 (`subr W0,#0x7` @0x041180, `sl #1` → Maske, `and`
  gegen das Datenwort). Die eigentlichen Pin-Toggles stecken in geteilten Helfern (`call 0x028f0e`/
  `0x028f24`), daher ist **welche von RD1/RD2 Takt vs. Daten ist und die Taktflanke `TODO(HW)`**.
- `oled_write_byte()` implementiert den Shift mit Best-Evidence-Zuordnung RD1=CLK, RD2=DAT.

## Touch
- Keine CN-Matrix (s. re/40). RD3 ist als **Eingang** auf genau diesem Bus konfiguriert → Read-back-Leitung
  (Touch-Daten, Busy-Flag oder Display-MISO). Welche Rolle, ist aus Flash nicht entscheidbar.
- `oled_touch_read()` hält RD3 als reservierte Leitung, liefert bis zur HW-Aufnahme „kein Event".

## Modul-gerenderte UI (Kontext)
Große Teile der sichtbaren UI werden NICHT lokal gezeichnet, sondern an das CX870-Modul geschickt:
`reg_write` (`0x0110c2`) auf RemoteRegister wie `0x53` (`0x019798`). Der lokale Bit-Bang-Bus trägt daher
vermutlich das Status-/Segment-Display bzw. den Touch-Controller, nicht die volle Menü-Grafik.

## `TODO(HW)` — Capture-Spec
1. Logic-Analyzer an **RF3 (CS), RD1, RD2, RD3**; Gerät einschalten + UI bedienen.
2. CS-aktive Transfers aufnehmen → Controller-Typ/Command-Set bestimmen, RD1↔RD2 (CLK/DAT) + Flanke fixieren.
3. RD3 während Touch-Eingaben beobachten → Read-back-Protokoll.
4. Parallel I2C2 (SDA/SCL) sniffen → Geräteadresse/Zweck klären.

## Status Welle 8
**Transport (Pins + Byte-Shift) extrahiert + implementiert (`src/oled.c`), baut.** Controller-Protokoll,
CLK/DAT-Zuordnung und Touch bleiben `TODO(HW)` mit obiger Capture-Spec.
