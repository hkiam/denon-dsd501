> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 21 — RemoteRegister-Engine: belegte Register-Map + DRC-Tabelle (autoritativ)

Vertieft `20-spi-link.md` und **korrigiert dessen Runde-2-Verdikt**. Grundlage: Ghidra-Decompiler
(`tools/work/out_dec/decompiled.c`) + Opcode-verifizierte Immediate-Extraktion aus `out_full/listing.txt`.

## ⚠️ Methodik-Korrektur (Ursache des Runde-2-Fehlers)
Ghidras PIC24-Decompiler/-Listing zeigt **`MOV.B #lit8, Wnd` ohne das `#`** — also als `mov.b 0xNN,Wd`, optisch
nicht von einem Daten-Load `mov.b [0xNN],Wd` unterscheidbar. In Runde 2 wurden deshalb (a) nur `MOV #lit16`
gezählt und (b) `mov.b 0x48,W0` als Daten-Load statt als Immediate `#0x48` gelesen. **Beide Register-Nummern und
DRC-Codes sind in Wahrheit 8-Bit-Immediates.** Verifiziert am Opcode: `MOV.B #lit8,Wnd` hat **High-Byte 0xB3**
(`lit = (word>>4)&0xff`, `Wd = word&0xf`). Alle hier genannten Werte sind so opcode-geprüft.
→ **Das Runde-2-„MISMATCH"-Verdikt war falsch.** Richtigstellung unten.

## Frame-Format (autoritativ, aus `FUN_rom_0110c2` dekompiliert)
Schreib-Funktion **`reg_write(reg, val, flag)` @ `rom:0110c2`** (604 B, 47 Caller); Varianten `rom:0160c2`,
`rom:011392`. Ablauf:
```
_DAT_ram_02dc &= 0xFFEF        ; CS/Strobe setzen (Bit 4 in Port/Latch 0x02dc löschen)
spi_send(0xFF); spi_send(0x00) ; Frame-Start
emit(reg)                      ; Register-Nummer, byte-gestuffed
emit(val)                      ; Wert, byte-gestuffed  (ggf. mehrere Bytes)
```
mit `spi_send = func_0x028f0e` (SPI1BUF schreiben) + `func_0x028f24` (warten).
**Byte-Stuffing (bestätigt):** `0x27` → `0x27 0x27`; `0xFF` → `0x27 0x01`. D. h. **0xFF = Frame-Delimiter,
0x27 = Escape**. SPI1-Master (SPI1BUF `_DAT_ram_0248`), konsistent mit `20-…`.
Mehrbyte-Register (z. B. Volume, Version-String) laufen über den Bit-Serializer **`rom:020b7e`** (schiebt
Bytes bitweise, liest `_DAT_ram_0248` zurück = Antwort/Read).

## Register-Map (opcode-verifizierte Immediates)
**Ausgehende Schreib-Register** (Reg-Nr. als `#imm` in W0 direkt vor `reg_write`):

| Reg | #Writes | Bedeutung (Modul-Seite) | Belegte Werte |
|----:|--------:|---|---|
| **0x48** | **103** | **DRC-Kommando** | komplette DRC-Tabelle (s. u.) |
| 0x49 | 1 | DRCNumberOfLines (an 0x48) | — |
| 0xE2 | 5 | Enable/AirTunes-Steuerung | — |
| 0x28 | 15 | (Status/Flag) | 0x21,0x23,0x24 |
| 0x30 | 4 | — | 0x33,0x34,0x35 |
| 0x50 | 2 | — | 0x3d |
| 0x52 | 3 | — | 0x1,0x2 |
| 0x53 | 3 | — | 0x1,0x2 |
| 0xCE | 8 | — | 0x20,0x22 |

**Eingehende/dispatchte Register** (Reg-Nr. als `#imm` in Vergleich `sub.b Wn,#imm`): breiter RemoteRegister-
Namensraum **0x01…0xF0**. Darunter belegt und zur Modul-Seite passend:
`0x25` (Version, 7×), `0x32` (Net, 9×), `0x40` (Volume, 4×), `0x45` (Config, 1×), `0x58` (DeviceName, 3×).
*Caveat:* die Dispatch-Extraktion kann Register-Nummern-Fälle nicht perfekt von allgemeinen Byte-Vergleichen
trennen; die genannten decken sich aber mit der erwarteten Semantik und erscheinen im Empfangs-Pfad.

## DRC-Tabelle an reg 0x48 (autoritativ, 103 Sites, alle Immediate)
| DRC | #×  | B&W-Semantik | | DRC | #× | B&W-Semantik |
|----:|----:|---|---|----:|----:|---|
| 0xB0 | 2 | **Next** ✓ | | 0xDF | 8 | **Play** ✓ |
| 0xB1 | 2 | **Prev** ✓ | | 0xDE | 1 | **Pause** ✓ |
| 0xB2 | 9 | (Stop?) | | 0xDC | 1 | (Stop?) |
| 0xB3 | 9 | **PlayPause** ✓ | | 0xDA | 1 | (?) |
| 0x97–0x9F | je 1–3 | Quellen-/Input-Gruppe | | 0xE1 | 1 | **Release** ✓ |
| 0xC0–0xC4 | je 1–2 | weitere DRC-Gruppe | | 0xE2 | 1 | **Enable** ✓ |
| 0x25–0x29,0x1E,0x01,0x04,0xBA,0xFA | div. | Denon-spezifische Sub-Kommandos | | | | |

→ **MATCH bestätigt:** die komplette geborgte B&W-DRC-Kernmenge (Next/Prev/PlayPause/Play/Pause/Release/Enable)
wird vom PIC **tatsächlich emittiert**, dazu Denon-eigene Codes. **0xDE und 0xE1 sind real vorhanden** (Hinweis
des Koordinators verifiziert: `MOV.B #0xDE,W1`@word 0x11348 und `MOV.B #0xE1,W1`@word 0x7b16, jeweils gefolgt von
`MOV.B #0x48,W0` → `reg_write`).

## Beantwortung der 4 Kern-Fragen
1. **Register-Map:** belegt (s. o.). Register-Nummern sind **Immediates im Code**, nicht primär aus einer
   Deskriptor-Tabelle. (Die PSV-Const-Tabelle @ data `0xb1c4`, PSVPAG=1 → Programmwort 0x58e2, existiert und
   speist den **Read-/Poll-Pfad** `rom:020b7e`; die autoritativen Nummern kommen aber aus Write/Dispatch-Immediates.)
2. **DRC-Codes:** autoritativ belegt, **B&W-Kernmenge MATCH** + Denon-Extras (Tabelle oben). reg 0x48 = DRC.
3. **Version (0x25):** reg 0x25 wird empfangen/dispatcht (7×) und geparst, aber **kein hartes „9289"-Gate**
   nachweisbar (weder String noch Zeichen-Vergleich). → **Ein Boot-Stub muss „9289" voraussichtlich NICHT melden**,
   um ein Boot-Gate zu passieren. (Vorbehalt: Versions-String wird gelesen/gespeichert; ob er irgendwo weich
   geprüft wird, ist nicht abschließend ausgeschlossen.)
4. **Volume (0x40):** **Empfangs-Register** (Modul → PIC, Dispatch 4×). Der Wert kommt als Mehrbyte-Register über
   den Bit-Serializer `rom:020b7e`; der PIC zeigt ihn an. Ein einfaches „dB×10 als ein Immediate-Byte"-Frame auf
   der **Sende**-Seite existiert nicht — Volume ist primär eingehend. Exakte dB-/Stufen-Kodierung des empfangenen
   Werts: nicht vollständig aufgelöst (steckt im Anzeige-Pfad, mittel-aufwendig).

## Was offen bleibt (ehrlich)
- Exakte Bedeutung einiger Write-Register (0x28/0x30/0xCE/0x50/0x52/0x53) und der DRC-Nebengruppen
  (0x97–0x9F, 0xC0–0xC4) — Semantik nicht final.
- Dispatch-Register-Liste enthält evtl. einige Nicht-Register-Vergleiche (Heuristik).
- Volume-Wert-Kodierung und ob reg 0x25 weich geprüft wird.
- Evidenz-Adressen sind Ghidra-interne bzw. Datei-Offsets aus `out_full/listing.txt` (reproduzierbar, `00-…`).
