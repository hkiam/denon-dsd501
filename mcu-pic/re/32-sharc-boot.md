> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 32 — SHARC-DSP-Boot (ADSP-2148x) — die entscheidende Machbarkeits-Frage

**Verdikt: Der PIC lädt KEIN DSP-Programm. Die SHARC bootet eigenständig** (eigener Boot-Speicher/SPI-Flash am
DSP, nicht über den PIC). Damit ist der Audio-Vollersatz **nicht durch einen undokumentierten DSP-Image-Download
blockiert** — der gefürchtetste Blocker entfällt.

## Belege (statisch, aus `tools/work/out_full/listing.txt`)
1. **Kein DSP-Blob im PIC-Flash.** Code/Daten-Scan (`30-audio-dsp.md`): der einzige große Nicht-Code-Bereich
   (Datei 0x6000–0x16000) ist mehrsprachiger UI-Text + 16-Bit-Tabellen, kein hochentropisches Binär. Flash ist
   zu ~91 % mit PIC-Code gefüllt → **kein Platz** für ein mehr-KByte-SHARC-Image.
2. **SPI2 praktisch ungenutzt** (nur 20 Operand-Treffer im 0x0260–0x0268-Bereich, keine Konfig als Master-TX-
   Stream). Es gibt **keinen zweiten SPI-Boot-Kanal** zum DSP.
3. **Kein Flash→SPI-Boot-Loop:** nur **8 `tblrd`** im gesamten Image (Programm-Memory-Leser), keiner in einer
   großen Sende-Schleife. Ein DSP-Image-Download (typisch: KBytes per `tblrd`+SPI) existiert nicht.
4. **DSP-Steuerung läuft über den Modul-Link, nicht lokal:** Register `0xF6 JBDSPControl` wird über die
   RemoteRegister-Engine behandelt (kein lokaler Immediate-Pfad) — der PIC *steuert/meldet* DSP-Zustand Richtung
   Modul/Jukebox, lädt ihn aber nicht.

## Konsequenz für die Ersatz-FW
- Eine Ersatz-PIC-FW muss **das DSP-Image NICHT kennen oder erzeugen**. Sie muss die SHARC nur korrekt
  **freigeben/takten/aktivieren** (Reset-/Enable-Pin, Takt über CS2000, Audio-Gate) und die Steuer-Register
  (0xF6 etc.) bedienen.
- Das ist der Kern-Grund, warum das Gesamtprojekt **machbar** ist (s. `99-feasibility.md`).

## ⚠️ Hardware-gated (NICHT statisch verifizierbar — ehrlich markiert)
- **Wie genau** die SHARC bootet (eigener SPI-Flash vs. internes Boot-ROM vs. Parallel-Boot) ist aus der PIC-FW
  allein **nicht beweisbar** — es braucht Board-Inspektion (DSP-Boot-Pins, ein SPI-Flash-IC neben der SHARC) oder
  ein Logic-Analyzer-Capture beim Einschalten.
- **Die exakte Freigabe-/Reset-Sequenz + Timing** der SHARC (welcher GPIO, welche Reihenfolge, welche Wartezeit
  relativ zum Codec/Takt) ist teils in GPIO-/Timer-Code, aber ohne Gerät **nicht als korrekt verifizierbar**.
  → In der Ersatz-FW als `TODO(HW)` zu behandeln, nicht raten.
