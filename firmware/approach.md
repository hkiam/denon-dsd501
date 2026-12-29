# Eigene / modifizierte Firmware auf CX870-3B (DM870) — Leitfaden & Machbarkeit

Stand: 2026-12-27. Modul: BridgeCo/Microchip **DM870** (ARM926EJ-S, ARMv5TE), JukeBlox2,
ThreadX+KnOS. Flash: 128 MB NAND. Ziel 3: eigene oder angepasste Firmware startbar machen.

## Grundlage: Format & Integrität (bestätigt)
- Firmware = **bCoD-Container** (`.bcd` Modul-App bzw. `.fw` Wrapper). Magic `bCoD` @0x20.
- Integrität **nur CRC-32 (Container, @0x10 über [0x20:]) + Fletcher32 (App-intern)** — **KEINE
  kryptografische Signatur**. → Modifizierte/eigene Images werden akzeptiert, wenn die Prüfsummen
  stimmen. (Referenz-.fw verifiziert, siehe `reffw/`, Parser bestätigt alle CRCs.)
- Verschlüsselung optional: Blowfish (`BCDEncryption_BFKey=FEDCBA9876543210`, IV `12345678`),
  `EncryptionMandatory=0` → unverschlüsselt möglich.

## Boot-Kette & NAND-Layout (aus Microchip-Datenblatt + zd1-RE)
```
FLB (First-Level-Bootloader, SMSC)         -> frühes Banner "FLB running @ 24MHz"
  -> BL1  (First-Stage)   : NAND Block 0
  -> BL2  (Second-Stage)  : NAND 0xA0000–0x1FFFFF   (= "RedBoot"-artig; über Netz erreichbar!)
  -> App  (app_DMP.bcd / seg0, ThreadX+KnOS)  : SDRAM, Laufzeit ~0x60000000+
```
- **BL2 ist über Netzwerk erreichbar** (aus dem App-Firmware-Update-Flow heraus; CX870-Issue #34)
  bzw. per **JTAG**. BL2 ist der saubere Weg, eigenen ARM9-Code zu laden/starten.
- **Kein zweiter Slot:** BL2 löscht die einzige App-Partition zu Beginn; Rückweg ist das BL1-Menü.
  „CNEA Recovery" (nach 50 Einschaltzyklen) betrifft nur die Konfiguration.

## Drei realistische Wege (steigender Aufwand)

### Weg A — Eigenen Code JETZT über die Shell ausführen (kein Flashen, RAM-only, sicher)
- Primitive am Gerät bestätigt: `rd` (Lesen, 4 KB/Kmd Wort-Modus) + `wr` (beliebiger RAM-Write).
- Technik (aus unserer seg0-Analyse): Shell ist dynamischer KnOS-Kommandobaum; Kommando-Objekte haben
  **vtable-Zeiger @Wort+0x00** (in beschreibbarem SDRAM). Shellcode nach Scratch `0x61600000` (wr),
  vtable-Eintrag eines selten genutzten Kommandos kapern, Kommando aufrufen → eigener Code läuft.
- **Fertiges Werkzeug:** zd1-Repo `netmodule/inject/` = Payload-Runner über genau diese Stock-Shell.
- Risiko: Fehler = Crash = Reboot (RAM-only, nicht persistent). Recovery bekannt.

### Weg B — Stock-App patchen und neu packen (persistent, moderat)
- Vorgehen: `.bcd`/seg0 extrahieren (unser Parser / zd1 `tools/zeppelin bcd`), Bytes patchen
  (z. B. String, Funktions-Patch, Default `Shell=TELNET` o. Ä.), **CRC-32 (Container) + Fletcher32
  (App) neu berechnen**, mit **`tools/zeppelin mkbcd`** neu packen.
- Einspielen: über den Firmware-Updater (Netz/USB) oder `fburn img`. **Kein zweiter Slot:** BL2 löscht die einzige App-Partition zu Beginn; Rückweg ist das BL1-Menü.
- Gut für kleine, gezielte Änderungen an der bestehenden ThreadX/KnOS-Firmware.

### Weg C — App komplett ersetzen (eigenes OS, hoher Aufwand, aber Referenz existiert)
- **zd1-Projekt** ersetzt die DM870-App durch **Linux (Nokia 2.6.24-Kernel) + Rust-Userspace**
  (AirPlay2/Snapcast) — gleiche SoC-Familie. Toolchain: **LLVM/clang + lld + musl, Target ARMv5TE**;
  Build via **Nix**; **Renode-Emulator** (`emu/`) für Entwicklung ohne Hardware.
- Alternativ **bare-metal ARM9**: minimaler Payload, als bcd gepackt, von BL2/Updater geladen.
- Riesig, aber zd1 ist eine lauffähige Blaupause (inkl. NAND-Layout, Ghidra-Setup, Flash-Tools).

## Konkrete Ressourcen (zd1-Repo, gleiche Plattform)
- `tools/zeppelin` — `bcd` (parse), `nand`, **`mkbcd` (bauen)** der Container.
- `netmodule/inject/` — Payload-Runner über die Stock-Shell (Weg A).
- `netmodule/nand_layout.txt`, `netmodule/nand_blockmap.txt` — NAND-Partitionskarte.
- `netmodule/bl1/README.md`, `re/ghidra/setup.py` (module-app/-pre, bl2/-pre Decompiles), `blobs/`.
- Repo: https://github.com/pawlowskialex/zd1  (Lizenz schließt Vendor-Binaries aus → als Referenz nutzen).

## Flashing-/Einspiel-Pfade am Gerät
- **Netzwerk-Updater** (unsere `.fw`/`.bcd` über den Update-Flow; Blowfish optional, CRC nötig).
- **USB** (Image auf Stick, Updater liest es).
- **`fburn img`** (Shell, schreibt Flash-Image ⚠️ nur mit Backup/BL2-Schutz).
- **BL2** direkt (Netz/JTAG) — robustester Weg für eigenen Code.

## Empfehlung
1. **Weg A zuerst** (eigener Code über Shell, RAM-only) — risikoarm, sofort, beweist Code-Execution.
2. Dann **Weg B** (kleiner Patch + Repack + CRC) als erster persistenter Custom-Build.
3. **Weg C** nur bei echtem Replacement-Bedarf — zd1 als Basis + Renode-Emulator zum Testen.
Immer: NAND-Backup (Offline-Reader) VOR dem ersten persistenten Flash. Das BL1-Menü ist das einzige Netz.
