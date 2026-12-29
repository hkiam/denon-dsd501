> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 31 — Audio-Init: I2C-Codec/Takt + Class-D-Amp

Grundlage: Ghidra-Decompiler (`tools/work/out_dec2/decompiled.c`) + Immediate-Scan (`out_full/listing.txt`).
Exakte Register-Werte/Reihenfolgen sind **hardware-gated** — klar markiert.

## I2C1-Master ist aktiv und lokalisiert
SFR-Nutzung (PIC24FJ256GA106 I2C1): `I2C1STAT 0x0208` 100×, `I2C1CON 0x0206` 36×, `I2C1TRN 0x0202` 24×,
`I2C1RCV 0x0200` 9×, `I2C1BRG 0x0204` 7×, `I2C1ADD 0x020a`, `I2C1MSK 0x020c`. → Der PIC ist **I2C1-Master**.

**Routinen:**
- **`func_0x0060a0`** = I2C-Start, **`func_0x0060a4(addr)`** = Adress-Byte senden, zugehörige Stop/Restart-Helfer.
- **`FUN_rom_01f3a6(byte dev_addr, reg, len, mode, *buf)`** (588 B) = **I2C-Write-Transaktion**: sendet
  `dev_addr & 0xFE` (= 7-Bit-Adresse, Write-Bit), pollt `I2C1CON`/`I2C1STAT`, mit 200-Zyklen-Timeout.
- `FUN_rom_01f5fe` (220 B) = I2C-Read-Variante. `FUN_rom_02061a` = I2C-Setup (`FUN_rom_007cde(0x200)`,
  Puffer-Init). `FUN_rom_00117a` = I2C-ISR-/Status-Helfer.
- I2C-**ISR**: IVT-Slot 0x34 (MI2C1, Master-I2C-Interrupt) — bestätigt belegt (`10-structure.md`).

## I2C-Geräteadressen (gefunden)
Als Immediates in W0 vor der I2C-Write-Funktion / Adress-Helfer:
- **0xA2 (7-Bit 0x51)** — 3× direkt in `FUN_rom_01f3a6` → **bestätigtes I2C-Gerät**. Kandidat: Codec oder
  Takt-/Peripherie-IC an 0x51.
- Weitere even-Byte-Kandidaten (0x80–0xAE, schwächeres Signal): 0x98/0x9A (7-Bit 0x4C/0x4D) — **plausibel
  CS2000-CP-Takt-Multiplier** (CS2000 7-Bit ab 0x4E, konfigurierbar) —, 0x8E/0x90, 0xA4/0xA6/0xA8/0xAE.
  Diese sind noch nicht je einzeln bis zu einem I2C-Start verifiziert.

## ⚠️ Hardware-gated (NICHT raten)
- **Welches IC an welcher Adresse** (CS2000 vs. Codec vs. anderes), die **genauen Register-Adressen + Werte** und
  die **Schreib-Reihenfolge/Timing** der Codec-/Takt-Init sind ohne Gerät/IC-Datenblätter **nicht sicher
  bestimmbar**. Die Routinen sind lokalisiert, aber die konkrete Sequenz ist ein I2C-Capture-/Board-Job.
- **AD83586 Class-D-Amp:** typischerweise Einschalt-/Mute-/Schutz über **GPIO** (Mute-, Fault-, Standby-Pins) +
  evtl. ADC (Übertemperatur/Strom). Im Code gibt es reichlich GPIO-(LAT/TRIS)- und Timer-Sequenzen, aber die
  **AD83586-spezifische Einschalt-/Schutz-Sequenz ist statisch nicht eindeutig isolierbar** und ohne Gerät nicht
  verifizierbar. → In der Ersatz-FW `audio.c` als `TODO(HW)`-Hooks.

## Für die Ersatz-FW nutzbar (nicht hardware-gated)
- I2C1-Master-Treiber (Start/Addr/Write/Read/Stop, Timeout) ist voll nachbaubar (Logik klar).
- Die SHARC braucht **keinen Image-Download** (`32-sharc-boot.md`) — Audio-Bring-up reduziert sich auf
  I2C-Takt/Codec-Init + Amp-GPIO-Sequenz + DSP-Enable, alles als umgrenzte `TODO(HW)` kapselbar.

---
## Welle 3 — I2C-Transport bestätigt, CS2000 teilweise
**Bestätigt + implementiert (`src/i2c.c`):** die I2C1-Steuerbit-Nutzung des Stock-Codes stimmt 1:1 mit dem
Treiber überein — I2C1CON (0x0206): bit0 SEN (Start), bit2 RSEN (Restart), bit3 PEN (Stop), bit4 ACKEN,
bit5 ACKDT. Die I2C-Transaktion `rom:01f3a6(dev_addr, …)` sendet `dev_addr & 0xFE` (Write) + Daten.
**Bestätigtes Gerät: 7-Bit 0x51 (0xA2)** — direkt als Immediate adressiert (Datei 0x3eedc, 0x3ef20), wahrscheinl. Codec.
**TODO(HW)/teilweise:** I2C1BRG wird vom Stock aus einer Config übergeben (kein Inline-Immediate) → exakte
Bus-Geschwindigkeit (100/400 kHz) unbestätigt; 100 kHz-Standard implementiert. **CS2000-Takt-Multiplier**:
dessen Geräteadresse (Kandidat 0x4C/0x4D) wird variabel/tabellengesteuert adressiert, nicht als Immediate —
die **konkrete CS2000-Register-Sequenz ist statisch nicht eindeutig extrahierbar** und bleibt `TODO(HW)`
(I2C-Capture nötig). Der I2C-Transport darunter ist vollständig und korrekt.

---
## Welle 3–5 Deep-Dive (Agent A): Geräte-Adressen + Sequenzen (opcode-verifiziert)
Zweiter, tieferer Angriff auf die Geräte-Sequenzen. Ergebnis: die **Geräte-Adressen und die
Register-Struktur sind voll extrahierbar**, die **Werte sind großteils laufzeit-/zustandsgesteuert**
(keine feste Flash-{reg,val}-Tabelle) — ehrlich mit Capture-Spec markiert.

### Bestätigte I2C-Audio-Geräte (opcode-geprüfte `mov.b #addr,W0`, Datei 0x3d9xx)
| 7-bit | 8-bit (W) | Rolle | Evidenz |
|---|---|---|---|
| **0x30** | 0x60 | Amp Kanal A | 13 Writes über Wrapper rom:01f68a |
| **0x31** | 0x62 | Amp Kanal B | 15 Writes über Wrapper rom:01f68a |
| **0x51** | 0xA2 | Codec | direkt über rom:01f3a6 (Datei 0x3eedc/0x3ef20) |

→ **Korrektur** zur Vorannahme (CS2000 0x4c/0x4d): diese Adressen sind **nicht** bestätigt. Die realen,
opcode-verifizierten Audio-Geräte sind 0x30/0x31 (Amp) und 0x51 (Codec). Ein separates CS2000 (0x4e/0x4f)
taucht in den I2C-Write-Pfaden **nicht** auf → entweder nicht I2C-adressiert, in 0x30/0x31/0x51 enthalten,
oder nicht vorhanden. **Capture-Spec:** I2C-Scan aller 7-bit-Adressen beim Einschalten, um CS2000 zu finden.

### Write-Primitive (bestätigt, dekompiliert rom:01f68a)
`write(dev, reg, val)` = I2C `[dev<<1][reg][val]` + Delay ~100 (func_0x028e16(100)). In `i2c.c`/`amp.c` umgesetzt.

### Amp (0x30/0x31) — Register-Map + Fixwerte (bestätigt), implementiert in `amp.c`
- reg 0x02 = Power/Mode-Control (Werte 0x02/0x04/0x08, **zustandsabhängig gestuft** — Reihenfolge je Pfad).
- reg 0x03 = Config (**Wert aus PSV-Tabelle @ data 0xef1e**; Tabelle statisch nicht pinbar, s. u.).
- reg 0x04/0x05/0x06 = 3 Level/Gain-Register; **Mute = 0xFF**, dann **Gain 0x1E (A) / 0x18 (B)** — EXTRAHIERT.
→ `amp_init()` setzt Mute + die Fix-Gains; reg 0x02-Enable-Reihenfolge + reg 0x03 bleiben Capture-Spec.

### Codec (0x51) — Register-Block, Werte runtime
- Bestätigt: zusammenhängender Register-Block **0x14..0x24** wird geladen (Filter/EQ/State), Abschluss
  reg 0x24 = 0x01, dann 0x24 = 0x02 (Bank/Commit). **Register-Adressen fix bekannt.**
- Die **Werte** kommen aus Laufzeit-Variablen/Puffern (Dekompile: `val=[W14+off]`), **keine feste Flash-Tabelle**.

### Flash-Tabellen-Versuch (ernsthaft, ergebnislos)
Der reg-0x03-Wert liest `mov.b [0x#ef1e + idx], W2`. 0xef1e liegt im PSV-Fenster (>0x8000). Mit dem einzigen
statisch gefundenen PSVPAG=1 mappt 0xef1e → Programm-Wort 0x778f (Datei 0x1de3c) — das liegt **im Code-
Bereich**, nicht in einer Datentabelle. D. h. der PSVPAG zum Zugriffszeitpunkt ist nicht der Startwert
(XC16 managed-PSV) und **statisch nicht eindeutig** → die Tabelle ist nicht zuverlässig dekodierbar.

### Capture-Spec (statt raten)
1. **Codec 0x51:** I2C-Logic-Analyzer an SDA/SCL, beim Einschalten die Schreibfolge an 0x51 (reg 0x14..0x24)
   mitschneiden → liefert die exakten Codec-Werte.
2. **Amp 0x30/0x31:** gleiche Capture → reg-0x02-Einschaltreihenfolge + reg-0x03-Config-Bytes je Kanal.
3. **CS2000:** I2C-Adress-Scan beim Boot (ist überhaupt ein Takt-Multiplier am Bus?).

### Status
**Voll extrahiert+implementiert:** Geräte-Adressen (0x30/0x31/0x51), Write-Primitive, Amp-Register-Map +
Fix-Gains (`amp.c`), Codec-Register-Block-Struktur. `build.sh` grün. **Capture-gated (nicht geraten):** die
runtime-/zustandsabhängigen Werte (Codec-Koeffizienten, Amp reg0x02-Order + reg0x03), CS2000-Existenz.
