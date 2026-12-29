> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 40 — Power / UI / IR (Control-Kette, Wellen 6–8, extrahiert)

Grundlage: voller Linear-Sweep `tools/work/out_full/listing.txt` (71 287 Instruktionen, regenerierbar
via `tools/ghidra/run_headless.sh … FullDisasm.java`). SFR-Operanden sind Daten-Adressen aus dem
PIC24FJ256GA106-Layout. Datei-Offsets = linke Spalte der `listing.txt` (= Datei-Byte-Offset, verlässlich).

## Peripherie-Inventar (verifiziert über direkte SFR-Operanden)
| Funktion | Befund | Beleg |
|---|---|---|
| **Modul-Link** | SPI1 Master, `SPI1BUF` 190×, CS=RD4 | `0x0248` |
| **Config-Flash** | **2. Gerät am SPI1-Bus**, CS=**RF2**, JEDEC-ID 0x9F/0x90 | `0x046330`, `0x046378` |
| **Audio I2C** | I2C1 (Codec/CS2000, Agent A) | `I2C1CON 0x0206` 16× |
| **I2C2** | HW-I2C2 aktiv (Gerät unbestimmt) | `0x0216` init `0x002264` |
| **Debug-UART** | UART1 TX-lastig (Konsole) | TX `0x03f704`; RX nur Init-Flush |
| **Panel-Link** | **UART2 framed packets** (IR/Keys), RX-ISR | `0x040ec0`, U2RXIF IFS1<14> |
| **Panel-Bus** | **Bit-Bang seriell** RF3/RD1/RD2/RD3 (Display/Touch) | `0x0410a8`, `0x041134` |
| **Taster** | Poll auf PORTD-Eingängen (z. B. RD5) | `0x015dc4` (`and #0x20`) |
| **Scheduler** | T1–T5 + Deskriptor-Engine-ISRs | `0x028b34`, `0x028bc0` |

**Wichtige Negativ-Befunde (gegen frühere Annahmen):**
- **Input Capture (IC1..IC5): 0 Operand-Referenzen.** IR läuft definitiv NICHT über Input Capture.
- **Change Notification (CNEN 0x0060/0x0062): praktisch 0** (nur 1× `bset 0x0068`). Touch/Keys laufen
  NICHT über CN-Matrix (die früheren „88×" waren — wie die IR-„15/10×" — Grep-Fehltreffer auf 6-stellige
  Code-Adressen).
- **SPI2: 0 Referenzen.** Das Display hängt NICHT an SPI2.

---

## Welle 6 — Power / Standby (VOLL EXTRAHIERT → `src/power.c`)
Die Standby-(Power-down-)Sequenz ist eine zusammenhängende, in sich geschlossene Funktion
(`listing.txt` 0x026c88 … 0x026cf4, endet `ulnk/return`) und wird **1:1** in `power_down_seq()` repliziert:

```
0x026c88  LATB7 = 0            ; Amp-Mute/Disable zuerst
0x026c8c  delay 0xFDE8 (×2)    ; Settle (~65000)
0x026cc0  LATG8 = 0 ┐
0x026cc4  LATF1 = 0 │
0x026cc8  LATE0 = 0 ├ Enable-Rails fallen
0x026ccc  LATE4 = 0 │
0x026cd0  LATF0 = 0 │
0x026cd4  LATE2 = 0 ┘
0x026cd8  LATB13 = 1           ; Hold/Mute-Leitungen setzen
0x026cdc  LATE6  = 1
0x026ce0  LATB11 = 0 ┐
0x026ce4  LATG9  = 0 │ Rest-Control-Leitungen klären
0x026ce8  LATB7  = 0 │
0x026cec  LATB14 = 0 ┘
0x026cf0  TRISB14 = 1          ; RB14 tri-state
0x026cf4  SPI1STAT.SPIEN = 0   ; Modul-Link in Standby abschalten
```
Davor (im selben Pfad, 0x026c54/0x026c68): Codec-Shutdown via I2C-Schreiben an Gerät `0x56`
(W1=0xbb) — gehört zu Agent As `audio.c`, in `power.c` nur als `audio_mute(1)` gekapselt.

**Power-up (Kern extrahiert, Rest invers):** `0x029e00 LATE0=1; 0x029e04 LATE4=1; 0x029e08 delay 0xEA60
(60000)` → danach Codec-Init (I2C `0x02472c`). Die übrigen Rails werden im Stock über den großen UI-
Dispatcher je Zustand gesetzt, nicht als ein Block — `power_up_seq()` setzt sie invers zur Standby-
Sequenz; die **genaue Inter-Rail-Reihenfolge/-Timing beim Einschalten ist `TODO(HW)`**.

**Pin-Rollen `TODO(HW)`:** Welche der Rails (RE0/RE4/RE2/RF0/RF1/RG8) konkret Amp- vs. DSP- vs. Analog-
Versorgung ist, ist aus Flash nicht trennbar (am Gerät messen). Die **Pins und die Reihenfolge** sind
aber hart extrahiert.

## Welle 7 — IR / Keys (Mechanismus geklärt → `src/ir.c`, Rest `TODO(HW)`)
Korrektur bestätigt: **kein RC6-GPIO-Decoder im PIC** (0× IC, ~0× CN, kein GPIO-Carrier-Sampling-Loop).
Strukturierte lokale Events kommen als **Frames über UART2**:
- RX-ISR `0x040ec0`: löscht U2RXIF (`bclr IFS1<14>` @0x040ecc), liest `U2RXREG 0x0236` (@0x040ee0),
  legt Bytes in Ring-Puffer `@0x27ba` ab, Index `@0x27b8`, **Frame-Länge 6** (`sub #0x6` @0x040f20),
  baut 16-Bit-Code `hi<<8|lo` aus zwei Puffer-Bytes (@0x040f48). PPS: U2RX=RP21, U2TX=RP26 (re/50).
- `ir.c` repliziert die Frame-Assemblierung (`ir_feed_byte`). **`TODO(HW)`:** die Zuordnung 16-Bit-Code →
  Taste und die UART2-Baudrate (U2BRG wird vom Caller gesetzt, nicht als isolierbare Konstante im Flash)
  — am realen Link mit gedrückten Fernbedienungstasten aufnehmen.
- Roh-Taster zusätzlich per PORTD-Poll (RD5 `and #0x20`, entprellt, `0x015dc4`).

## Welle 8 — OLED / Touch (Transport extrahiert → `src/oled.c`, Protokoll `TODO(HW)`)
Siehe eigenes Dokument **`re/60-oled.md`**. Kurz: Display **nicht** an SPI2/SPI-Flash, sondern an einem
**MSB-first bit-bang-Bus** RF3(CS)/RD1/RD2/RD3(in); Pin-Init `0x0410a8`, 8-Bit-Shift `0x041134`, CS-Rahmen
`0x0410d0`. Viel UI wird zusätzlich vom **Modul** gerendert (RemoteRegister-Writes, z. B. `reg 0x53`
@0x019798 via `reg_write 0x0110c2`). Controller-Kommandosatz, Takt-/Daten-Zuordnung und Touch-Protokoll
sind `TODO(HW)`.

## Fazit Control-Kette
- **Welle 6 Power:** Standby-Sequenz voll extrahiert + implementiert; Pin-Rollen/Power-up-Timing `TODO(HW)`.
- **Welle 7 IR:** Mechanismus (UART2-Frames) extrahiert + Frame-Assembler implementiert; Code-Map `TODO(HW)`.
- **Welle 8 OLED/Touch:** Transport (Bit-Bang-Pins + Shift) extrahiert + implementiert; Protokoll `TODO(HW)`.
