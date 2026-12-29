> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 00 — Disassembler-Setup (PIC24FJ256GA106)

**Ergebnis:** Ghidra (headless) mit dem eingebauten **PIC-24F-Sprachmodul** läuft reproduzierbar über Docker.
REA kann PIC24 nicht (Arch-Liste 6502/x86/arm/arm64/m68k) — bestätigt, deshalb Ghidra.

## Werkzeug
- Image: `blacktop/ghidra:latest` (Ghidra 12.2). Kein lokales Ghidra/Java-Setup nötig; `docker` genügt.
- Sprach-ID: **`PIC-24F:LE:24:default`** (nicht `dsPIC33F…`). Ghidra listet dedizierte PIC-24E/F/H-Module —
  `PIC-24F` ist exakt der PIC24FJ256GA106.
- Loader: **Intel Hex**. Input ist `tools/work/div0001.mchp.hex`, erzeugt aus der Stock-FW mit
  `tools/mkhex_microchip.py` (Microchip-Layout: Byte-Adresse = 2·PA, 4 Byte je Wort inkl. Phantom-Byte).

## Reproduktion
```
# 1) Microchip-Intel-HEX aus dem Roh-Image bauen
python3 -I tools/mkhex_microchip.py original/501app_conv_div0001.bin tools/work/div0001.mchp.hex

# 2) Headless-Disassembly + Analyse (Java-Postscript, wird on-the-fly kompiliert)
bash tools/ghidra/run_headless.sh tools/work/div0001.mchp.hex tools/work/out_map MapAll.java
```
`run_headless.sh` kapselt `analyzeHeadless … -processor PIC-24F:LE:24:default -import … -postScript …`.
Die Java-Skripte liegen in `tools/ghidra/` (werden in den Container gemountet):
- `FullDisasm.java` — Linear-Sweep der gesamten ROM → `listing.txt` (volle Disassembly, grepbar), `imm.txt`, `strings.txt`.
- `MapAll.java` — baut Funktionen aus CALL-Flow-Zielen, klassifiziert jede Funktion nach Peripherie-SFR-Nutzung
  (SPI1/SPI2/I2C1/U1/U2/Timer), dumpt SPI1-/I2C1-Funktionen im Detail, String-Xrefs.
- `Callers.java` — Aufruf-Kontext (je 8 Instruktionen davor) für ausgewählte Zielfunktionen.
- `Diag*.java` — Kalibrier-/Diagnoseskripte (Adressraum, Byte-Dumps), siehe unten.

## Wichtige Eigenheit: Adress-Skalierung (verifiziert)
Ghidras PIC24-`rom`-Adressraum ist **wort-adressiert** (2 Byte je Adress-Einheit, Phantom-Byte mitgeladen).
Kalibriert mit `Diag3/4/5.java`:
- `toAddr(N)` / `getAddress(N)` **halbieren** N. `toAddr(0x5100)` → `rom:002880` = echter `main`-Einstieg.
- Instruktions-**Positionen** im Linear-Sweep-Listing (`listing.txt`, linke Spalte) = **Datei-Byte-Offsets**
  (= 4·Wort-Index); zuverlässig.
- **Sprung-/Call-Zieladressen** in der schlichten `goto/call 0x…`-Anzeige mappen **nicht** 1:1 auf Datei-Offsets
  (Wort-Adressierung + ein 2×-Versatz, wie der Reset-GOTO zeigt: Ziel `0x5100` landet in einem NOP-Sled bei
  Datei-0xA200, der echte `main` liegt bei Datei-0x5100). **Konsequenz:** Call-Graph nur über Ghidra-interne
  `Address`-Objekte auflösen (so machen es `MapAll`/`Callers`), nie durch Nachrechnen der angezeigten Zielwerte.
- Daten-Speicher-Operanden (SFRs wie `0x0248` = SPI1BUF) sind **nicht** betroffen und absolut korrekt.

## Datenbasis
- `original/501app_conv_div0001.*` = Stock-FW (READ-ONLY). `div0002` ist eine
  **neuere Version** (V510 statt V508) mit geändertem Verhalten, s. `docs/07-offene-punkte.md`, 7.4. Die frühere Angabe
  „unterscheidet sich nur im Default-ISR-Ziel“ war falsch.
- Linear-Sweep ergab **71 287 Instruktionen** aus 77 312 Programmwörtern; Rest ist Daten (UI-Strings/Tabellen).
- Alle Analyse-Ausgaben: `tools/work/out_*/` (regenerierbar; nicht Teil der Quell-FW).
