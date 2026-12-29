# Eigene Firmware — Plan & Vorgehen

Ziel dieses Repos: eine **modifizierte oder vollständig eigene Firmware** für das CX870-3B-Modul
bauen und einspielen. Grundlage: das Format ist offen (bCoD, **nur CRC-32 + Fletcher32, keine
Signatur**), die Boot-Kette und ein sicherer Recovery-Weg sind bekannt. Details: `approach.md`.

## Voraussetzungen (Status)
- [x] Firmware-Format verstanden (bCoD-Container, `tools/bcod.py` parst/extrahiert).
- [x] Boot-Kette + Image-Check (BL2 `checkBCDAndFlashStatus`: CRC-only, keine Signatur).
- [x] Recovery-Weg (BL1-Menü über UART1) — `../docs/recovery.md`.
- [x] Stabiler NAND-Lesepfad (`flashRead @0x6018fdd0`) + Code-Exec-Rezept — `../re/code-exec-nand.md`.
- [x] NAND-Backup der Stock-Partitionen (`backup/`); am 2026-12-28 auch der ganze Herstellerbereich (32 MB, `backup/nand-20261228/`); die 96 MB darüber waren leer.
- [x] `.bcd`-Bau: `zd1-upstream/denon/tools/mkbcd_denon.py`, baut die Stock-Datei byteidentisch nach.
- [ ] Toolchain für Replacement-Code (falls Weg C): `arm-none-eabi-gcc -mcpu=arm926ej-s -march=armv5te`.

## Drei Wege (steigender Aufwand) — Details in `approach.md`
### Weg A — Patch der Stock-App (empfohlen für den Einstieg)
App-`.bcd` (seg0) extrahieren → gezielt Bytes patchen (z. B. Default `Shell`, ein String, ein Feature)
→ **CRC-32 (Container) + Fletcher32 (App) neu** → mit mkbcd packen → über Updater/`fburn`/BL2 einspielen.
**Kein zweiter Slot:** BL2 löscht die einzige App-Partition zu Beginn; Rückweg ist das BL1-Menü.

### Weg B — Eigenen Code über die Shell ausführen (kein Flash, zum Experimentieren)
`flashRead`/Memory lesen, eigene Routinen testen — read-only, RAM-only, reversibel. `../re/code-exec-nand.md`.

### Weg C — Replacement-OS (wie zd1)
Komplett eigenes System (zd1: Linux + Rust auf DM870). Toolchain LLVM/clang+musl ARMv5TE, Renode-Emulator.
Groß, aber zd1 ist die lauffähige Blaupause (`../reference-zd1/`).

## NAND-Partitionen (Backup-/Flash-Ziele)
Struktur wie zd1 (`../reference-zd1/nand_layout.txt`), unser Modul analog:
| Offset | Inhalt |
|---|---|
| 0x020000 | PersParam (MAC, HWID 0xBD, CnEA/U/S, BLDb) |
| 0x040000 | CnE Factory |
| 0x0A0000 | BL2 (Second-Level-Bootloader) |
| 0x240000 | **Application** (app_DMP.bcd → SDRAM 0x60008000) |
| 0xC40000 | Resources (FFS, Web-UI) |
Page 2048 B + Spare (3-Byte-Hamming/512 B). Unsere MAC: **00:05:CD:xx:xx:xx**.

## bCoD-Container (zum Repacken)
- `.fw`-Wrapper + `bCoD`-Magic @0x20; Container-CRC-32 @0x10 über `[0x20:]`; Segment-Tabelle @0x48,
  Stride 0x20, Payload @ `entry.off+0x20`. Segmente: seg0=App, seg1=CnE-Config, seg2=Web/FFS.
- Verifiziert an Referenz-`.fw` (`../data/reffw/`, `tools/bcod.py info/extract`).
- **Repack:** Segment patchen → dessen CRC-32 → Container-CRC-32 @0x10 → fertig (keine Signatur).

## Sicherheit
- Vor jedem persistenten Flash: **NAND-Backup** (es gibt keinen verlässlichen Stock-Download mehr).
- Recovery bei jedem Problem: BL1-Menü über UART1 (`0x02` im Boot-Fenster) → BL2 → Backup zurück.
- Image-Check ist CRC-only → fehlerhafte CRCs werden abgelehnt (kein versehentliches Teil-Flash).
