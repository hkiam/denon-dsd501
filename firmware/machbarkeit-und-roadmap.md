# Custom Firmware DSD-501 — Machbarkeit, Feature-Abgleich & Roadmap

> **Korrektur 2026-12-28:** Gewählt wurde der Weg „Modul ersetzen, Stock-PIC behalten". Er ist gebaut und im Emulator geprüft, aber nie auf
> Hardware gelaufen. PIC und Modul sind über SPI verbunden.
> Maßgeblich ist `firmware/stock-dialect-port-design.md`.

Stand: 2026-12-27. Zusammenführung von: RE-Befunden (`../re/`, `../docs/`), zd1-Analyse
(GitHub `pawlowskialex/zd1`), Hardware-Recherche DSD-501/DSD-500 und REA-Prüfung der
`../data/ram-image.bin`. **Dieses Dokument ist die Entscheidungsgrundlage** für das weitere Vorgehen.

---

## 0. Kernaussage zuerst (ehrlich)

Der Wunsch „alle Funktionen, die das zd1-Repo nennt" bedeutet in der Praxis: **AirPlay 2, Snapcast,
(Spotify Connect), Web-Steuerung** — erreicht durch **kompletten Ersatz** der Hersteller-Firmware
durch **Linux + Rust** auf dem Funkmodul **und** durch **eigene MCU-Firmware**.

Das lässt sich auf der DSD-501 **nicht 1:1 übernehmen** und auch nicht in einem Rutsch „fertig bauen".
Zwei harte, hardwarebedingte Gründe (durch die Recherche belegt):

1. **Anderer Begleit-MCU.** Zeppelin Air = **Atmel AVR32 UC3** (SPI/HCR). DSD-501 = **Microchip
   PIC24FJ256GA106** über **UART (primär) + SPI**. zd1 steckt einen großen Teil seiner Arbeit in die
   **eigene AVR32-MCU-Firmware** (`mcu/`), die DSP, Codec, Endstufe, Tasten und das Audio-Routing
   hochfährt. Dieser komplette Teilbaum ist **nicht portierbar** — anderer Chip, andere Toolchain,
   anderes Modul↔MCU-Protokoll, keine öffentliche Doku.
2. **Separater DSP im Audiopfad.** DSD-501/500: `CX870 → I2S → SHARC-DSP (ADSP-2148x) → Class-D
   (AD83586)`. Der DSP (Crossover/EQ/Lautstärke) wird vom **PIC24** initialisiert. Ohne diese
   Initialisierung (proprietäre Denon-Daten, im PIC-Image) kommt **kein Ton** heraus — selbst wenn
   Linux auf dem Modul perfekt liefe. zd1 löst das über seine AVR32-Firmware + `mcu/src/dsp_data.c`
   (B&W-DSP-Daten); ein Äquivalent für die Denon-Kette existiert öffentlich nicht.

**Konsequenz (präzisiert nach Modul-Firmware-Vergleich, siehe `../re/modul-vergleich-mcu-link.md`):**
Der obige „DSP/PIC-Blocker" gilt nur, falls man die **PIC-Firmware mitersetzt**. Behält man die
**Stock-PIC-Firmware** (fährt DSP/Amp/Display weiter hoch) und ersetzt **nur das Modul** durch
zd1-artiges Linux, dann entfällt PIC-/DSP-Reverse-Engineering: Das neue Modul-OS muss „nur" das
**AVRPlayer/RemoteRegister/HCR-Protokoll** zum PIC bedienen (Keepalive/Supervision, Lautstärke/Quelle/
Metadaten, I2S aktiv halten). Dieses Protokoll ist die **gleiche BridgeCo-Abstraktion wie bei zd1** und
im Denon-Image vollständig vorhanden → reversierbar. Damit wird Weg C **tragbar** (Hauptrisiko: die
Stock-Supervision ist evtl. zu starr; dann doch PIC-Eingriff). Modul-Firmware beider Geräte ist zu
~90 % derselbe Stack; gerätespezifisch sind CnE/Resources + die **Transport-Instanz** (SPI vs. UART).

**Gute Nachricht zusätzlich:** Die „modernen Funktionen" (AirPlay/DLNA/Internetradio) stecken ohnehin
schon in der Stock-Firmware (§2/§3) — Weg A bleibt der schnelle, risikoarme Pfad; Weg C ist das echte
Vollersatz-Ziel und jetzt klarer umrissen.

---

## 1. Was zd1 bietet (Blaupause, B&W Zeppelin Air)

| Funktion | Technik | Reife (laut zd1-docs) |
|---|---|---|
| **AirPlay 2** (+ AirPlay 1), Multiroom, 24-bit Lossless | `zd1-airplay` (shairplay-rust-Fork) | läuft auf HW |
| **Snapcast**-Client (PCM/FLAC) | `zd1-snapcast` | läuft auf HW |
| Spotify Connect | `zd1-spotify` (librespot) | verbindet, aber **Audio-Keys verweigert → keine Wiedergabe** |
| USB-Audio (UAC1), AUX analog | **MCU-Firmware (AVR32)** | läuft auf HW |
| Web-UI + CLI (USB/Netz) | `host/web`, `host/cli` | läuft auf HW |
| — kein DLNA/UPnP, kein Bluetooth, kein Roon/Squeezelite | | |

**Architektur:** Nokia-**Linux 2.6.24** + BridgeCo-sulu-Treiber (WLAN/eth/nand/snd) aus `blobs/`,
musl/busybox-Userspace, eigene Rust-Dienste, Warp0-MIPS-Coprozessor für Codec-Decode.
**Build:** Nix + LLVM/clang+lld+musl (ARMv5TE), Linux-Builder nötig; Renode-Emulator (`emu/zemu`).
**Lizenz:** eigener Code MIT; `blobs/`, `re/`, DSP-Daten, Kernel/Treiber **nicht MIT** → nicht einfach
wiederverwendbar. Reifegrad: **Hobbyprojekt auf genau einem Gerät**.

## 2. Was die DSD-501 Stock-Firmware schon kann (aus `ram-image.bin`, REA/strings verifiziert)

Treffer im laufenden Image (Auszug): `AirTunes` 193×, `AirPlay`/`RAOP` (AirPlay-1-Ära), `UPnP/DLNA`
634×, `DMR/DMP` (Media-Renderer), `vTuner/iRadio` (Internetradio), Codecs `ALAC/AAC/FLAC/MP3/Vorbis/PCM`,
`I2S/SPDIF`. Dazu tote Cloud-Dienste: `Napster/Rhapsody/Pandora/Last.fm/SiriusXM/Flickr` (Server abgeschaltet).

**Das heißt:** AirPlay (1), DLNA/UPnP-Renderer und Internetradio sind **bereits an Bord** und laufen
über die **intakte** Audio-Kette. Kaputt sind vor allem: (a) die **toten Denon-/Cloud-Server**
(Update, Registrierung, Streaming-Dienste) und (b) ggf. abgelaufene Zertifikate/hartkodierte Endpunkte.
**Nicht** „fehlende Features" sind das Hauptproblem, sondern tote Server-Abhängigkeiten.

## 3. Hardware-Abgleich DSD-501 ↔ Zeppelin Air

| Aspekt | **DSD-501 (Cocoon Stream)** | **Zeppelin Air (zd1)** | Folge fürs Projekt |
|---|---|---|---|
| Funkmodul/SoC | BridgeCo/Microchip **DM870**, ThreadX+KnOS | DM870, gleich | gemeinsame Basis ✅ |
| Host-MCU | **PIC24FJ256GA106** | **AVR32 UC3** | zd1-`mcu/` **nicht portierbar** ❌ |
| MCU↔Modul | **UART + SPI** | SPI/HCR | anderes Protokoll ❌ |
| Audio Modul→Amp | I2S → **SHARC-DSP** → Class-D | I2S → Codec/Amp | DSP-Init proprietär (im PIC) ⚠️ |
| Display/Bedienung | OLED (MCU) + **I2C-Touch** + IR | LED | MCU-Sache, nicht Modul |
| iPod-Dock | **keiner** (DSD-501 ohne Dock) | kein Dock | — |

Gemeinsam: SoC, Boot-Kette (FLB→BL1→BL2→App), **bCoD-Format (nur CRC-32, keine Signatur)**, sds-Shell,
der guard-vtable-Hijack-Code-Exec und der `flashRead`-Dump-Weg. **Unterschiedlich:** alles „um den SoC
herum" (MCU, DSP-Init, Display/Tasten, Bus).

---

## 4. Drei Wege — Aufwand, Risiko, Ergebnis

### Weg A — Revive & Modernisieren der Stock-Firmware  ⭐ EMPFOHLEN als Primärziel
**Idee:** Stock-ThreadX-App behalten (Audio-Kette bleibt intakt!), nur die toten/kaputten Teile
patchen und AirPlay/DLNA mit heutigen Geräten nutzbar machen; moderne Mehrraum-/Dienst-Features bei
Bedarf per **Netzwerk-Bridge** (shairport-sync/Snapcast auf Pi/NAS) ergänzen.
- **Was man gewinnt:** AirPlay-1-Streaming von aktuellen iPhones/Macs (iOS unterstützt Legacy-AirPlay
  weiter), DLNA/UPnP von Android (BubbleUPnP) & PC, Internetradio (eigener vTuner-Ersatz-Endpunkt),
  Spotify → per AirPlay aus der Spotify-App. Über eine Bridge zusätzlich AirPlay-2-Multiroom/Snapcast.
- **Aufwand:** niedrig–mittel. **Risiko:** niedrig (gezielte Patches, BL1-Recovery).
- **Schritte:** NAND-Backup → App-`.bcd` extrahieren → tote Endpunkte/Certs patchen → `.bcd` repacken
  (CRC neu) → über BL2-Web-Updater einspielen. Werkzeuge dafür sind in diesem Repo (siehe §6).

### Weg B — Gezielte Funktions-Patches / Shell-Automation (ohne/mit Flash)
**Idee:** Einzelne Verhaltensänderungen am Stock-System: Config-Umbiegen (`set`/persparam), kleine
Binär-Patches (Strings/Endpunkte/Defaults), eigener Code via guard-Hijack (RAM-only, reversibel).
- **Aufwand:** niedrig. **Risiko:** niedrig (RAM-only) bis mittel (persistenter Flash).
- Gut als Zwischenschritt in Weg A oder zum Experimentieren/Diagnose.

### Weg C — zd1-artiger Voll-Ersatz (nur Modul-OS, Stock-PIC behalten)  ⭐ Zielbild des Nutzers
**Idee (präzisiert):** NUR die Modul-App durch zd1-artiges Linux+Rust ersetzen, die **Stock-PIC24-
Firmware behalten** (hält DSP/Amp/Display offen). Das Modul-OS bedient den PIC über das vorhandene
**AVRPlayer/RemoteRegister/HCR-Protokoll** (gleiche BridgeCo-Abstraktion wie zd1). Kein PIC-/DSP-RE.
- **Aufwand:** hoch, aber umrissen: (1) Link-Protokoll aus `ram-image.bin` reversen + Diff gegen zd1,
  (2) NAND-Dump, (3) Modul-OS portieren (Board-Bring-up: NAND/Clock/WLAN) mit Denon-Transport-Treiber.
- **Risiko:** mittel–hoch. Hauptrisiko: Stock-Supervision zu starr → doch PIC-Eingriff. Brick durch Dual-
  Slot/BL1-Menü abgesichert. **Ergebnis:** AirPlay2/Snapcast nativ auf dem Gerät.
- **Reihenfolge:** erst Analyse-Phase (Link-RE, offline), dann Emulator-first (Renode/zemu), zuletzt HW.
- Details & Belege: `../re/modul-vergleich-mcu-link.md`.

---

## 5. Empfohlene Roadmap (schrittweise, jederzeit abbrechbar)

**Phase 0 — Sicherheitsnetz (PFLICHT, vor jedem Flash)**
1. **NAND-Backup** der relevanten Partitionen über die neue Harness (`tools/nand_dump.py`, §6) —
   mindestens `bl2`, `app`, `cne`, `res`, `pers`. Für ein vollständiges Roh-Backup inkl. Spare/ECC
   zusätzlich der Offline-TSOP-Weg (`../docs/nand-dump-offline.md`).
2. Recovery-Weg testen/bereithalten: BL1-Menü über UART1 (`../docs/recovery.md`).

**Phase 1 — Analyse der echten Denon-App (nach dem Dump)**
3. `app.bin` (das Denon-`.bcd`) mit `bcod.py`/REA öffnen: Container-Layout, Model-ID/HWID, Sektionen,
   Stage-2-Checksumme bestimmen (Denon-`.bcd` = Magic@0x00-Layout, nicht das KEF-`.fw`-Layout).
4. Tote Abhängigkeiten lokalisieren: Denon-Update-/Registrierungs-Server, vTuner-Endpunkt, Cloud-Dienste,
   evtl. abgelaufene TLS-Certs. (Teile schon in `../re/seg0-analysis.md` kartiert.)

**Phase 2 — Weg A umsetzen (Revive)**
5. Minimal-Patch bauen (z. B. Internetradio-Endpunkt auf einen eigenen/öffentlichen vTuner-Mirror
   biegen, Update-Check stummschalten) → `.bcd` repacken (CRC/Fletcher neu) → über BL2-Web-Updater
   einspielen → Rückweg nur über das BL1-Menü.
6. AirPlay/DLNA mit aktuellen Geräten verifizieren; dokumentieren, was ohne Patch schon geht.

**Phase 3 — Moderne Features ergänzen (optional)**
7. Netzwerk-Bridge (shairport-sync/Snapcast auf Pi/NAS) für AirPlay-2-Multiroom; die DSD-501 bleibt
   AirPlay-1-/DLNA-Senke. Kein Firmware-Risiko.
8. Nur falls wirklich nativer Ersatz gewünscht: Weg C als eigenes RE-Teilprojekt starten (zuerst PIC24-
   Firmware + DSP-Init verstehen — das ist der Gate-Faktor, nicht das Linux).

---

## 6. In dieser Session gebaute Werkzeuge (einsatzbereit)

| Datei | Zweck | Status |
|---|---|---|
| `tools/nandread.S` + `nandread.bin` | parametrisierter NAND-Lese-Payload (flashRead, Status, Chaining) | kompiliert, 60 B, Sentinels verifiziert |
| `tools/knos.py` | Transport-Client (Telnet 10000 **oder** Serial-Bridge) + rd/wr/mlc/guard | Parsing offline getestet |
| `tools/nand_dump.py` | **NAND-Dump-Harness**: guard-Hijack + chunked Dump + Resume + Presets | Logik offline getestet; Geräte-Lauf ausstehend |
| `tools/bcod.py` (erweitert) | `info`/`extract` + **`repack`** (Seg patchen, CRC-32 neu) + **`fletcher32`** | Fletcher32 gegen Standardvektoren verifiziert |

**NAND-Dump starten (am Gerät, Telnet-Weg):**
```bash
# 1) am Gerät Telnet-Shell aktivieren (serielle Konsole wird still, Recovery s. docs/recovery.md):
#    set cne/CommunicationSettings/Shell TELNET   &&   sys reboot
# 2) Verifikation der guard-Kette + flashRead:
python3 tools/nand_dump.py --transport telnet:192.0.2.97 --verify
# 3) relevante Partitionen sichern:
for p in pers cne bl2 app res; do
  python3 tools/nand_dump.py --transport telnet:192.0.2.97 --preset $p -o dump/$p.bin
done
```
Adressen (verifiziert, unser Build): `flashRead=0x6018fdd0`, `guard-obj-global=0x60018740`, Slot 7.

---

## 7. Offene Entscheidungen (für den Nutzer)

1. **Zielbild:** (A) Stock reviven + modernisieren [empfohlen] · (B) nur gezielte Patches · (C) zd1-artiger
   Voll-Ersatz als Langzeit-RE-Projekt?
2. **Welche Funktionen zuerst?** AirPlay · DLNA · Internetradio · Mehrraum (Bridge) · Spotify-Weg?
3. **Flash-Bereitschaft:** Gerät physisch per UART/Telnet verbunden? Bereit, nach NAND-Backup den ersten
   Patch über den BL2-Web-Updater einzuspielen?

## 8. Beifund dieser Session

Der Denon-Datei-Server `firmware2.denon.jp` ist tot (503, AWS-ELB ohne Backend). Der **Info-Server
`firmware.denon.jp` liefert aber mit Basic-Auth** (`ProductId:ProductPWD`) echte Dateien:
`501app_conv.bin` (309 KB, pro „division" verschieden) — gesichert unter `../data/denon-fw/`. Das ist
**nicht** die ARM-App (keine Strings, kein bCoD), sehr wahrscheinlich das **PIC24-MCU-Image** in einem
konvertierten Format — relevant, falls Weg C je verfolgt wird. Format noch nicht geknackt.
