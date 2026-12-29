> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 99 — Machbarkeits-Verdikt (PIC24-Ersatz-FW)

Stand nach Phase 2 (RE) **und Phase A–D (Toolchain + Firmware-Skelett)**. Ehrlich, ohne Beschönigung.

## Phasen-Status (Build-Lauf)
- **Toolchain: FUNKTIONIERT.** Microchip **XC16 v2.10** reproduzierbar via Docker (`tools/xc16/Dockerfile`,
  `--platform linux/amd64`, emuliert auf Apple Silicon). PIC24FJ256GA106 voll unterstützt (gld + Header).
- **Build-Pipeline: FUNKTIONIERT end-to-end.** `tools/build.sh`: `src/*.c` → `xc16-gcc` → `dsd501.elf` →
  `xc16-bin2hex` → `dsd501.hex` → **`tools/mkconv.py`** → `dsd501_conv.bin` (Denon-Flash-Format).
  `mkconv.py` ist **verifiziert**: Round-Trip der Stock-FW ist byte-identisch.
- **Firmware-Skelett: KOMPILIERT + LINKT.** `__reset` → C-Runtime → `main`; IVT komplett (XC16-Default-Handler);
  unsere Symbole (`_main`, `_reg_write`, `_drc_send`, `_spi_xfer_byte`, `_i2c1_*`, `_audio_*`, `_power_*`) im ELF.
- **Modul-Link (`spi_link`): FUNKTIONAL VOLLSTÄNDIG reversed + implementiert** — SPI1-Master, Frame
  `0xFF 0x00 <reg> <val>` + Byte-Stuffing (0x27→27 27, 0xFF→27 01), Register-Map + DRC-Tabelle (`src/registers.h`),
  `reg_write`/`drc_send`. Das ist der Kern der funktionalen Kompatibilität zum Modul.
- **Gestubbt mit `TODO(HW)`:** I2C-Treiber steht, aber Codec/CS2000/Amp-**Werte+Sequenz** hardware-gated;
  SPI-Link **Empfangs/Poll-Timing**, Power-Pins, IR-RC6-Decode, OLED-Protokoll — alle klar als `TODO(HW)` markiert.

## Was NICHT ohne Gerät geht (hardware-gated, ehrlich)
- Exakte Codec/CS2000/Amp-Register-Sequenzen + Timing (I2C-Capture nötig), SHARC-Boot-Detail, reale
  Oszillator-/Fuse-Werte, Pin-Mapping (CS/Power/Mute/IR/OLED), SPI-SCK-Rate/Mode, SPI-Link-Poll-Timing.
  Diese sind **nicht statisch verifizierbar** und im Code als `TODO(HW)` gekapselt — **nicht geraten**.

---
### (Ursprüngliches Phase-2-Verdikt, weiter gültig)

## Kurzfassung
Die Lage ist **besser als die bisherige Pessimismus-Annahme**, aber noch nicht „grünes Licht". Der gefürchtete
Hauptblocker — ein aus der FW zurückzubauendes **SHARC-DSP-Image** — existiert im PIC-Flash **nicht**. Damit
verschiebt sich das Verdikt von „Stock behalten (DSP nicht rekonstruierbar)" zu **„gepatchter Stock jetzt,
voller Ersatz als realistisches, aber noch nicht abgesichertes Mittelfrist-Ziel"**.

## Was gesichert ist
- **Disassembler steht** (Ghidra headless, `PIC-24F`, reproduzierbar). 71 287 Instruktionen, 323+ Funktionen,
  Reset/IVT/Struktur gemappt. (`00-…`, `10-…`)
- **Modul-SPI-Link lokalisiert**: SPI1-Master, Byte-Primitive, tabellengetriebene Register-/Frame-Engine,
  Register-Schatten-RAM. (`20-…`)
- **Kein DSP-Firmware-Blob im PIC** (Flash fast voll mit PIC-Code + UI-Strings; kein hochentropischer Bereich).
  (`30-…`)
- **I2C1 aktiv** für Codec/Takt/Amp — die Audio-Konfig ist **Register-Sequenz-RE**, nicht DSP-Compilat-RE.

## Was NICHT gesichert ist (ehrliche Lücken)
- **Wie bootet die SHARC wirklich?** (eigener Boot-Speicher vs. separater SPI-Flash vs. kein Download). Das ist
  die **eine entscheidende offene Frage** für die Audio-Machbarkeit. Ohne Hardware nur indirekt klärbar.
- **Protokoll-Konstanten des Modul-Links** — **inzwischen weitgehend GEKLÄRT** (s. `21-descriptor-engine.md`):
  Frame-Format (SPI1, `0xFF 0x00 <reg> <val>`, Escape 0x27), reg 0x48 = DRC mit **komplett bestätigter B&W-DRC-
  Kernmenge** (Next/Prev/PlayPause/Play/Pause/Release/Enable, MATCH) + Denon-Extras, Register-Map (Write +
  Dispatch). Offen nur noch: Semantik einiger Neben-Register, Volume-Wert-Kodierung, ob reg 0x25 weich geprüft
  wird (kein hartes „9289"-Gate gefunden → Boot-Stub muss „9289" wohl NICHT melden).
- **Codec/Takt/Amp-Sequenzen** (CS2000-Adresse, AD83586-Einschalt-/Schutzablauf) noch nicht extrahiert.
- **XC16-Build-Toolchain** für eine echte Ersatz-FW noch nicht aufgesetzt.

## Optionen

### A) Stock behalten (bisherige Empfehlung)
Weiter valide als Null-Risiko-Rückfall. Aber die Begründung „DSP nicht rekonstruierbar" ist durch diesen Lauf
**geschwächt** — der DSP-Image-Blocker ist nicht belegt.

### B) Gepatchter Stock — **empfohlener nächster konkreter Schritt**
Kleine, gezielte Binär-Patches in der Stock-FW statt Komplettersatz. Machbar, weil: der Disassembler steht, die
Register-Engine und Link-Schicht sind lokalisiert, und Audio/DSP bleiben **unangetastet** (Stock bringt sie hoch).
Realistische Patch-Ziele: Modul-Link-Verhalten (Register-Werte, DRC-Mapping), Friendly-Name/Config, UI-Texte,
ggf. Versionsprüfung deaktivieren. **Niedriges Risiko, hoher Lerneffekt, kein DSP-Rückbau nötig.**

### C) Voller Ersatz — realistisch, aber noch nicht abgesichert
Erst sinnvoll, wenn drei Dinge geklärt sind: (1) SHARC-Boot-Weg (entlastet oder belastet den Audio-Teil
massiv), (2) Codec/Takt/Amp-Register-Sequenzen extrahiert, (3) Modul-Link-Protokoll verifiziert. Dann ist ein
XC16-Skeleton (SPI1-Master-Link + I2C-Audio-Init + minimaler UI/Power-Pfad) ein großes, aber **begrenztes**
Projekt — nicht der vorher angenommene „unmögliche DSP-Rückbau".

## Konkrete nächste Schritte (priorisiert)
1. **Deskriptor-Engine zurückbauen**: Struct-Layout @ RAM 0xb1c4 (36 B) + Programm-Init-Tabelle → liefert die
   echten Registernummern/DRC-Codes und schließt den Modul-Port-Cross-Check (`20-…`) ab.
2. **Audio-Init extrahieren**: I2C1-Handler (`rom:02061a`, `rom:01f3a6`, `rom:00117a`) + die I2C-ISR (0x048a66)
   folgen → CS2000-/Codec-Register-Sequenz + Geräteadressen; Amp-Einschalt-/Schutz-Sequenz (AD83586) lokalisieren.
3. **SHARC-Boot-Frage**: nach einem Streaming-/Boot-Download-Pfad im Code suchen (gibt es einen großen
   SPI-Burst an ein DSP-CS?). Ergebnis entscheidet A/B/C endgültig für den Audio-Teil.
4. **Gepatchter-Stock-PoC (Option B)** parallel: einen risikoarmen Patch (z. B. Friendly-Name/Versionscheck)
   als End-to-End-Durchstich (Patch → `mkhex` → Flash-Image) aufsetzen, sobald HW/ICSP verfügbar ist.
5. XC16 nur dann aufsetzen, wenn 1–3 den vollen Ersatz rechtfertigen.

**Verdikt:** **Nicht Stock-behalten aus Angst vor dem DSP** — dieser Grund trägt nicht mehr. **Empfehlung:
Option B (gepatchter Stock) als Arbeitslinie**, flankiert von den RE-Schritten 1–3, die Option C schrittweise
absichern oder widerlegen. Die Audio-Machbarkeit hängt an **einer** klärbaren Frage (SHARC-Boot), nicht an einem
unrekonstruierbaren Blob.

---
## Wellen-Status (100%-Kompatibilitäts-Lauf, laufend)
Methodik: jede Welle extrahiert exaktes Verhalten aus der Stock-FW; nach jeder Welle baut `tools/build.sh`.
- **Welle 1 (Startup/Clock/PPS/Pins): VOLLSTÄNDIG extrahiert + implementiert.** `src/startup.c`, `re/50`.
  Taktquelle FRC+PLL (OSCTUN/CLKDIV belegt), komplette PPS-Map (SPI1 SDI=RP22/SDO=RP23/SCK=RP24, INT1=RP11,
  U1/U2), TRIS/LAT-Sequenz 1:1, CS/Strobe=RD4. Vorher „HW-gated" Pin-Mapping ist damit **aufgelöst**.
- **Welle 2 (SPI-Link finalisiert): VOLLSTÄNDIG.** `src/spi_link.c`. SPI1CON1=0x027F (Mode 2, Master, 8-bit,
  SMP=1, Polling), CS=RD4, Attention-Line INT1=RP11 im Poll. `re/20` (Welle-2-Abschnitt).
- **Welle 3 (I2C/CS2000): TRANSPORT vollständig, CS2000 HW-gated.** I2C-Steuerbits 1:1 bestätigt, Gerät 0x51
  bestätigt; CS2000-Register-Sequenz tabellengesteuert → `TODO(HW)` (I2C-Capture). `src/i2c.c`, `re/31`.
- **Welle 4 (Codec) / 5 (Amp AD83586) / 8 (OLED): TEILWEISE / HW-gated.** Transport (I2C/GPIO) steht; die
  gerätespezifischen Register-/Pin-Sequenzen sind tabellen-/variablengesteuert und statisch nicht eindeutig
  extrahierbar → als `TODO(HW)` markiert (brauchen Gerät/Capture). `src/audio.c`.
- **Welle 6 (Power/Standby): STRUKTURELL.** Über Modul-Register REG_POWER(0xE1)/REG_ENABLE(0xE2) in `main.c`
  verdrahtet; die physischen Power-/Enable-Pins bleiben `TODO(HW)`.
- **Welle 7 (IR RC6): offen.** Korrektur: IR läuft NICHT über Input Capture (frühere Annahme war ein
  Grep-Fehltreffer); der Decode-Mechanismus ist statisch nicht eindeutig → `TODO(HW)`.
- **Welle 9 (Main-Loop): STRUKTURELL vorhanden** (`main.c` bindet Link/I2C/Power/IR, Stock-Init-Reihenfolge).

**Fazit Wellen-Lauf:** Die strukturell/register-orientierten Subsysteme (Startup, Pins, SPI-Link, I2C-Transport)
sind **vollständig und evidenzbasiert** umgesetzt und bauen. Die gerätespezifischen Audio-/Display-/IR-Sequenzen
sind der ehrlich verbleibende hardware-gated Kern (Capture/Gerät nötig) — nicht geraten, präzise markiert.
