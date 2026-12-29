> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 10 — Struktur-Map der Stock-PIC-FW

Alle `rom:…`-Adressen sind Ghidra-interne Adressen aus dem `PIC-24F`-Load (reproduzierbar, siehe `00-…`).
Datei-Offsets in Klammern, wo relevant. Grundlage: `tools/work/out_full/listing.txt`,
`tools/work/out_map/*` (MapAll: 323 Funktionen).

## Reset & Einstieg
- **Reset-Vektor** (Programmwort 0): `goto 0x5100` → echter Einstieg bei **Datei-Offset 0x5100** (= Wort 0x1440).
  Verifiziert: dort beginnt kohärenter Code (C-Runtime/Startup-Sequenz, String-/Config-Vergleiche:
  `mov #imm,W; call <strcmp>; cp0; bra nz`).
- Direkt dahinter viele `mov #…,W0; mov W0,0x3bd0` (Zustands-/Zeiger-Setzen) — typischer `main`-Vorlauf.

## IVT (welche ISRs real genutzt sind)
Alle Vektor-Slots sind GOTOs; **Default-Trap-Handler = `GOTO 0x8f46`** (`0x048f46`, 60 von 126 Slots; bei
div0002 `0x048f9e`). **Nicht-Default-Vektoren = reale ISRs** (PIC24-Vektornummer grob = `(PC−0x14)/2`,
exakte Zuordnung braucht Datenblatt-IVT; Angaben als *wahrscheinlich* markiert):

| Programmwort | GOTO-Ziel | PC | wahrscheinl. Quelle |
|---|---|---|---|
| 0x18 | 0x048b34 | 0x30 | Timer/IC-Bereich |
| 0x1a | 0x048bc0 | 0x34 | Timer |
| **0x20** | **0x0452de** | 0x40 | **große ISR → Fn `0x52de` (4676 B)** — Haupt-Peripherie-ISR (I2C/SPI/Timer) |
| 0x2c | 0x04645c | 0x58 | UART/I2C-Bereich |
| 0x2e | 0x046442 | 0x5a | UART/I2C-Bereich |
| 0x34 | 0x048a66 | 0x68 | I2C1 (SI2C/MI2C) wahrscheinlich |
| 0x3a | 0x045760 | 0x74 | CN/Comparator/Timer4-5 |

→ **7 reale ISRs**, Rest Default. Die ISR bei `0x52de` (via IVT-Slot 0x20) ist mit Abstand die größte
Interrupt-Routine und sitzt zentral im Daten-/Kommunikationspfad.

## Grobe Speicher-/Modulgliederung (Datei-Offsets, aus Code/Daten-Klassifikation)
- `0x0000–0x2000`  Reset + IVT + früher Startup-Code (**CODE**).
- `0x2000–0x6000`  NOP-Sled / Padding + vereinzelt Code.
- **`0x6000–0x16000`  Daten**: mehrsprachige UI-String-Tabellen (UTF-16: *Initialize/Settings/Language/Max Vol
  Level/WPS(PIN)/Firmware Update/Au revoir…*), Menü- und Konstanten-Tabellen. **Kein opakes/hochentropisches
  Blob** (wichtig, s. `30-audio-dsp.md`).
- **`0x16000–0x4A000`  durchgehend CODE**: die eigentliche Applikation (State-Machines, SPI-Link, I2C,
  UI/Menü-Logik). Praktisch die gesamte obere Flash-Hälfte ist Programm.

## Funktions-Landmarken (Ghidra-Adresse / Größe / Rolle)
- `rom:00c344` **14 456 B** — größte Funktion, I2C1-berührend: wahrscheinlich zentrale Zustands-/Dispatch-Maschine.
- `rom:0052de` 4676 B — die reale Haupt-ISR (IVT-Slot 0x20).
- `rom:01516c` 2900 B, `rom:0114d6` 1676 B, `rom:011bb8` 1508 B, `rom:0223c6` 1320 B — große Handler.
- **Register-/SPI-Link** (eigenes Dokument `20-…`): `rom:023182` (SPI-Byte-Primitive, 46 Caller),
  `rom:020b7e` (Register-Engine, 68 Caller), `rom:020abc` (Bit-Serializer, 37 Caller),
  `rom:0110c2`/`rom:011392` (Register-Wrapper, je 47 Caller).
- **Timer-getriebene Funktionen**: ~25 Funktionen referenzieren Timer-SFRs (0x0100–0x0120) → Scheduler/Tick,
  Entprellung, Timeouts (z. B. `0x0110c2` nutzt Timeout-Konstante `#0xea60` = 60000).

## Haupt-Loop
Nicht als eine einzelne enge Schleife isolierbar (C-Code, ereignis-/tabellengetrieben). Das System ist
**interrupt- + tabellengesteuert**: die große ISR `0x52de` bedient die Kommunikation, `rom:00c344` wirkt als
zentraler Dispatcher, und die Register-Engine (`020b7e`) arbeitet auf einem Array von 36-Byte-Deskriptoren im
RAM (@ `0xb1c4`, indexiert über Variable `0x37fa`). Der Modul-SPI-Link und die UI hängen an dieser Engine.
