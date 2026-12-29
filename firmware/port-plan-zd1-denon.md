# Portierungsplan: zd1 → Denon DSD-501 (Modul-OS-Ersatz, Stock-PIC behalten)

> **Korrektur 2026-12-28:** Strategie und Wiederverwendung gelten, §3 (Registersatz) und die Annahme „nur Kalibrierung" nicht. Es gibt auf dem
> Denon keinen zweiten Slot. Stand: M0–M5 fertig (nur Emulator), M6–M8 brauchen Hardware.
> Maßgeblich ist `firmware/stock-dialect-port-design.md`.

Stand: 2026-12-27. Grundlage: zd1-Quellbaum (`../zd1-upstream/`, MIT für Eigencode) + Denon-RE
(`../re/`, `../data/ram-image.bin`) + Hardware (`../docs/hardware.md`). Dies ist der verbindliche
Bauplan für den Vollersatz nach dem Zielbild **„zd1 als Grundlage, angepasst an mein Gerät".**

## 1. Strategie
zd1 als **Fork** übernehmen und nur das **Netzwerk-Modul (DM870)** durch zd1-Linux ersetzen; die
**Stock-PIC24-Firmware bleibt** (fährt DSP/Amp/OLED/Touch weiter hoch). Unser Modul-OS spricht den
**BridgeCo-Stock-SPI-Registersatz** (RemoteRegister) zum PIC — damit hält der PIC die Audio-Kette offen,
akzeptiert Lautstärke/Quelle/Metadaten und seine Supervision resettet das Gerät nicht.
→ **Kein PIC-/DSP-/MCU-Reverse-Engineering** (zd1s `mcu/` und die „Ours"-Register entfallen).

**Warum das tragbar ist (verifiziert):**
- Linux-Kernel = **Nokia BCoLinux 2.6.24.7 `mach-sulu`** (zd1 `blobs/nokia-hd1/`) — **SoC-Ebene** (CR870/
  DM870-Familie), NICHT B&W-spezifisch → läuft auch auf dem Denon-Modul.
- MCU-Link = **BridgeCo SPI-RemoteRegister/DRC**-Protokoll — im Denon-Image nachgewiesen
  (`RemoteRegister`, `DRC_Command`, `SpiAppCtrl`, `<Play`, `IconId`); zd1s `protocol/spi` + `module/link`
  implementieren genau das. Nur **Kalibrierung** (Versions-String, Volume-Stufen, DRC-Codes, Play-XML,
  GPIO) ist Denon-spezifisch und aus `ram-image.bin` reversierbar.
- Board = gleicher SoC → zd1 `module/dm870` (Mmio, SPI-Slave, GPIO, Clocks, NAND) weitgehend gültig.

## 2. Reuse-Matrix (jede zd1-Komponente → Denon-Aktion)
| zd1-Komponente | Aktion | Begründung |
|---|---|---|
| `blobs/nokia-hd1/` (Kernel, sulu-Treiber WLAN/AV/snd/Warp, WLAN-FW) | **übernehmen** | SoC-Ebene, geräteunabhängig |
| `blobs/dm870/preloader.bin` | **ersetzen** durch Denon-Preloader (aus NAND-Dump, App-Section 0) | korrekte Board-Clock/NAND-Init des Denon |
| `module/os/` (rootfs, busybox, wpa_supplicant, apps) | **übernehmen** + anpassen | Linux-Userspace, SoC-gleich |
| `module/os/apps/zd1-airplay/-snapcast/-spotify/-audio/-netd` | **übernehmen** | die Zielfunktionen; laufen auf dem SoC |
| `module/os/apps/zd1-linkd` | **anpassen** | spricht den Link; Denon-Registersatz statt „Ours"-Native |
| `module/link` (`zd1-link`) | **anpassen** | Stock-Registersatz zum PIC; „Ours"-Erweiterungen weglassen/ungenutzt |
| `protocol/spi` (`zd1-spi`) | **anpassen (Kalibrierung)** | Register existieren; Denon-Werte (Version/Volume/DRC/XML) kalibrieren |
| `protocol/host`, `protocol/noise`, `host/` | **optional** | Netz-/USB-Host-Steuerung & Web-UI; nice-to-have, später |
| `module/dm870` | **verifizieren/anpassen** | Adressen gleich (SoC), GPIO-Request-Line/Pads ggf. anders verdrahtet |
| `module/boot` (`linuxboot`, `mini`) | **anpassen** | Boot-Stub; Link-Knock + Slots; Denon-Boot-Header |
| `module/codecs`, `module/warp0`, `module/wifi` | **übernehmen** | SoC-gleich (ALAC/AAC/FLAC/Vorbis, Warp-Decode, WLAN) |
| `mcu/` (AVR32-Firmware) | **entfällt** | Stock-PIC bleibt; wir ersetzen den MCU nicht |
| `blobs/zd1/`, `blobs/zd1l/` (B&W-Images) | **nur Referenz** | zum Diff; nicht einspielen |
| CnE/Resources | **Denon-eigene** (aus NAND-Dump / `data/config/`) | Branding/Identität/Web-UI des Denon |
| `emu/` (Renode/zemu) | **anpassen** | Board-Modell für Denon zum HW-freien Testen |
| `tools/zeppelin` (bcd/mkbcd/nand/bl2web) | **übernehmen/anpassen** | Image bauen & über Denon-BL2 einspielen |

## 3. Die Link-Schicht (Kern der Anpassung)
zd1 `protocol/spi/src/spec.rs` = dokumentierter Registersatz. **Stock-Register (geräteübergreifend, für uns
relevant):** `0x0C` PENDING, `0x11` STATUS (0x2100 ready / 0x2300 BL2), `0x25` VERSION_IMAGE, `0x28` HCR,
`0x29` HCR_STATUS, `0x32` NET_STATUS, `0x38/39/3A` IP/Mask/GW, `0x40` VOLUME (72 Stufen), `0x45` CONFIG,
`0x47` DRC_XML (Play-Icon pl/pa/em), `0x48` DRC, `0x58` DEVICE_NAME, `0x5A` ActiveProfile, `0xE2` SHUTDOWN,
`0xE3` DRC_ACK. **„Ours" (0xC0–0xD9): weglassen** (zd1-Native für Ersatz-MCU).

**Aus `ram-image.bin` zu reversen (Denon-Kalibrierung), Modul-SENDER-Seite:**
1. VERSION_IMAGE-Format, das der Denon-PIC erwartet (B&W: „9112" in Zeichen 13..16; Denon-Build `edmp 9112`).
2. VOLUME-Kodierung (03 03 01 vv? Stufenzahl/Attenuation-Mapping).
3. DRC-Codes + DRC_ACK, Play-XML-Schema (`<Play…>` + IconId) wie der Denon es baut (`avr setTitle/URL/Mime`).
4. HCR/STATUS-Handshake + **Keepalive/Supervision-Timing** (`TimeoutKeepAlive`, `ctxSupervision`).
5. SPI-Slave-Basis + **Request-Line-GPIO** (zd1: DM870 GPIO 6) am Denon-Board.
Methode: REA-Decompile von `AVRPlayerServiceImpl` + der aktiven `RemoteRegisterTransportLayer`
(SPI) im Modul-Image; Diff gegen `protocol/spi/src/spec.rs` (die [RE 0x8000..]-Anker sind die **MCU-Seite**;
unsere Anker im Modul liegen bei 0x60xxxxxx). Ergebnis → `re/denon-spi-register-spec.md`.

## 4. Boot- & Flash-Kette (Denon-eigen)
`FLB→BL1→BL2→App`. Wir ersetzen nur die **App** (type 2 @0x240000) durch unser Modul-OS-Image, gepackt
als Denon-`.bcd` (Magic@0x00, Header-CRC@0x2C, Sections@0x30 — `tools/zeppelin/fw/mkbcd.py` als Vorlage,
an Denon-Header/Model-ID/HWID anpassen; Denon-Preloader als Section-0-Stage-1). Einspielen über den
**BL2-Web-Updater** (wie zd1). Absicherung: BL1-Menü (`../docs/recovery.md`). **PFLICHT:
NAND-Backup zuvor** (`tools/nand_dump.py`).

## 5. Build & Emulator
- **Nix** (`flake.nix`; Systeme inkl. `aarch64-darwin`/`x86_64-linux`). Dev-Shell auf dem Mac; das
  Modul-Image ggf. über Linux-Builder. Rust nightly (`rust-toolchain.toml`, `build-std` für `armv5te-none-eabi`).
- **Emulator first:** `emu/zemu` (Renode). Board-Modell für Denon adaptieren (SPI-Slave-Gegenstelle = PIC-
  Stub mit unserem reversen Registersatz) → Link + Boot HW-frei testen, bevor echtes Flashen.

## 6. Lizenz/Blobs
Eigencode MIT. `blobs/nokia-hd1` = Dritt-Dump (wie zd1 ihn nutzt) — gleiche rechtliche Basis. **Keine
B&W-spezifischen Blobs** einspielen; Denon-eigene BL1/BL2/Preloader/CnE kommen aus **unserem** NAND-Dump
(unser Gerät). B&W-`blobs/zd1*` nur als Vergleichsreferenz.

## 7. Meilensteine (Reihenfolge, Risiko)
- **M0 – Setup:** Fork `zd1-upstream` @ Branch `denon-dsd501`; Denon-Board-Crate-Stub; dieser Plan. *(läuft)*
- **M1 – Link-RE (offline):** Denon-Stock-SPI-Registersatz aus `ram-image.bin` reversen → `re/denon-spi-register-spec.md`;
  Diff gegen zd1 `spec.rs`. **Gate-Meilenstein** (entscheidet, wie nah PIC-Erwartung an zd1 ist). Risiko: mittel.
- **M2 – NAND-Dump:** Partitionen sichern (`tools/nand_dump.py`): Denon-BL2/App/Preloader/CnE/Resources. Risiko: niedrig.
- **M3 – mkbcd Denon:** `.bcd`-Packer an Denon-Header kalibrieren (Vorlage = gedumpte Stock-App), Roundtrip verifizieren. Risiko: niedrig.
- **M4 – Emulator-Bring-up:** zemu/Renode-Board für Denon; Boot-Stub + Link gegen PIC-Stub im Emulator. Risiko: mittel.
- **M5 – `module/link` Denon:** Stock-Registersatz implementieren/kalibrieren; `zd1-linkd` anpassen; im Emu gegen PIC-Stub grün. Risiko: mittel.
- **M6 – HW-Boot (Modul):** Image über BL2-Web-Updater; Boot bis Linux-Prompt (Konsole UART1). BL1-Menü sichert. Risiko: hoch (erster Flash).
- **M7 – Audio:** I2S-TX + Link so, dass der **Stock-PIC** DSP/Amp offen hält → erster Ton (AirPlay). **Gate für das ganze Vorhaben.** Risiko: hoch.
- **M8 – Funktionen:** AirPlay 2, Snapcast, Web-UI scharf schalten; Lautstärke/Quelle/Metadaten über den Link; Stabilität/Supervision.

**Hauptrisiken:** (a) M7 — ist die Stock-PIC-Supervision flexibel genug, dass unser Modul sie bedient,
ohne den PIC zu ändern? (b) M1-Diff — weicht der Denon-Registersatz stark von zd1s B&W-Kalibrierung ab?
Beide klären sich in M1/M4 **vor** jedem Flash.

## 8. Arbeitsstruktur
- `zd1-upstream/` = Fork-Arbeitsbaum (Branch `denon-dsd501`), **gitignored** im RE-Repo (enthält Nicht-MIT-Blobs; re-klonbar). Denon-Änderungen als Commits auf `denon-dsd501` → `git diff main` = der Port.
- Dieses RE-Repo = Companion: Dumps, RE-Specs (`re/denon-spi-register-spec.md`), Tools, Pläne, CnE.
- Später optional: eigener GitHub-Fork; dann pushen wir `denon-dsd501` dorthin.
