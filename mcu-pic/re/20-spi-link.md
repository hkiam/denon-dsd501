> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 20 — SPI-RemoteRegister-Master-Seite (Cross-Check zum Modul-Port)

> **⚠️ WICHTIG — teilweise überholt durch `21-descriptor-engine.md`.** Die unten stehenden Runde-2-
> MATCH/MISMATCH-Verdikte (DRC schwach, „9289", Registernummern) waren **falsch**: Ghidra zeigt
> `MOV.B #lit8` ohne `#`, weshalb Register-Nummern/DRC-Codes als Daten-Loads statt als Immediates gelesen
> wurden. **Autoritative, opcode-verifizierte Ergebnisse stehen in `21-descriptor-engine.md`.** Dieses
> Dokument bleibt für die Transport-/Struktur-Befunde (SPI1, Primitive, Engine-Lokalisierung) gültig.

Ziel: die Modul-Link-Seite im PIC lokalisieren und gegen unsere geborgten B&W-Annahmen prüfen.
Grundlage: `tools/work/out_map/spi1_detail.txt`, `out_callers/caller_context.txt`, `out_full/{listing,imm}.txt`.

## Transport: SPI1 (Hardware), PIC = Master — bestätigt
- **SPI1** ist der aktive Bus. `SPI1BUF` (**0x0248**) wird **189×** referenziert; `SPI1STAT 0x0240`,
  `SPI1CON1 0x0242`, `SPI1CON2 0x0244` werden konfiguriert. **SPI2** ist praktisch ungenutzt (0x0268: 0 Refs).
- **Byte-Primitive `spi_xfer_byte` @ `rom:023182`** (44 B, 46 Caller) — vollduplex ein Byte:
  ```
  lnk #2; mov.b W0,[W14]; ze [W14],W0
  call 0x028f0e        ; SPI1BUF schreiben (TX)
  call 0x028f24        ; auf Transfer-Complete warten (SPIRBF poll)
  mov.w 0x0248,W0; ze W0,W0; return   ; RX-Byte zurück
  ```
  → `0x028f0e` = „SPI1BUF write", `0x028f24` = „SPI wait". Das ist die unterste Link-Schicht.

## Register-/Frame-Schicht (RemoteRegister)
- **`rom:020b7e`** (576 B, **68 Caller**) und **`rom:020abc`** (212 B, 37 Caller): **bit-serielle Frame-Engine**.
  Sie schieben ein mehrbyte-Register-Frame bitweise heraus (`sl/asr … #0x1`, Schleife gegen `#0x7` = 7 Bits/Byte,
  dann `call 0x028f0e/0x028f24; mov 0x0248,W0`). Nicht ein nacktes „reg,value"-API, sondern ein
  **tabellengetriebener** Mechanismus.
- **`rom:020b7e` bekommt einen Struct-Zeiger** (W0). Aufrufer rechnen `Basis 0xb1c4 + index·0x24` (36-Byte-
  Deskriptoren) oder laden feste Zeiger (`#0x15a2`, `#0x3879`). D. h.: es gibt ein **Array von 36-Byte-Register-
  Deskriptoren im RAM @ 0xb1c4**, indexiert über die Variable @ `0x37fa`. Die Register-**Nummer** ist ein **Feld
  in diesem Deskriptor**, nicht ein Immediate am Call.
- **Wrapper `rom:0110c2`/`rom:011392`** (je 47 Caller): laden Argumente aus festen Daten-Adressen, z. B.
  `clr.b W2; mov.b 0x25,W1; mov.b 0x48,W0; rcall 0x0110c2` (und `…0x26/0x27/0x28,W1`). W0 stammt immer aus
  Adresse **0x48**, W1 aus **0x25/0x26/0x27/0x28** — das sieht nach einem **Register-Schattenabbild** (lokale
  Kopie der Remote-Register, byte-indiziert) aus.

## MATCH / MISMATCH gegen unsere Annahmen

### Register-Nummern 0x11 / 0x25 / 0x40 / 0x45 / 0x47 / 0x48 / 0xE2 / 0xE3
**Teilweise PLAUSIBEL, nicht hart bestätigt.** Alle acht Werte kommen im Code als Byte-Operanden vor
(0x40 16×, 0x25 10×, 0x45 5×, 0x11 4×, 0x48/0xE2/0xE3 1–2×). Aber: sie erscheinen als **Daten-Adressen /
Struct-Felder**, nicht als klar als „Registernummer-Immediate" markierte Konstanten. Weil die Engine
tabellengetrieben ist, lässt sich die 1:1-Zuordnung „Registernummer ↔ Funktion" in diesem Durchlauf **nicht
sauber verifizieren** — sie steckt in der Deskriptor-Init-Tabelle (noch zu rekonstruieren). **Verdikt: kein
Widerspruch zur B&W-Annahme, aber auch kein Beweis.** Nächster Schritt: Deskriptor-Struct @ 0xb1c4 + dessen
Init-Daten zurückbauen → dann fallen Registernummern + Feldbedeutungen heraus.

### DRC-Codes 0xB0 Next / 0xB1 Prev / 0xB3 PlayPause / 0xDF Play / 0xDE Pause / 0xE1 Release / 0xE2 Enable
**MISMATCH-Verdacht / UNBESTÄTIGT.** Als Immediates kommen diese Werte nur **0–2× je** vor (0xB0:1, 0xB1:2,
0xB3:2, 0xDF:1, 0xDE:0, 0xE1:0, 0xE2:1). Das ist **zu schwach**, um die geborgte B&W-DRC-Tabelle zu bestätigen;
`0xDE` und `0xE1` fehlen als Immediate ganz. Entweder sind die DRC-Codes (a) in einer Tabelle gespeichert
(nicht als Immediate), (b) anders kodiert als bei B&W, oder (c) die Richtung stimmt nicht (der **PIC empfängt**
Tastendrücke eher vom Touch/IR und **sendet** sie als DRC an reg 0x48 — die Sende-Stelle ist `mov.b 0x48,W0;
rcall 0x0110c2`, aber der DRC-Wert kommt dort aus RAM, nicht als 0xB0-Immediate). **Für den Modul-Port heißt
das: die B&W-DRC-Werte NICHT ungeprüft übernehmen.** Sie müssen über den Deskriptor/Schatten-RAM verifiziert
werden, bevor der Port sich darauf verlässt.

### Version-Image-Prüfung reg 0x25 gegen „9289" (Zeichen 13..16)
**NICHT bestätigt — „9289" ist NICHT im Image** (weder als String noch als Zeichen-Immediate-Vergleich
0x39/0x32/0x38/0x39 auffindbar). Der frühe Startup bei 0x5100 macht zwar deutlich String-Vergleiche
(`mov #imm,W1; mov #str,W0; call <cmp>; cp0; bra nz`), aber ein fester „9289"-Vergleich ließ sich nicht
nachweisen. **Verdikt: die konkrete „9289"-Annahme ist vermutlich eine B&W-Übernahme, die hier nicht gilt.**
Reg 0x25 wird zwar benutzt (10× als Byte-Adresse/-Feld), aber der Inhalt der Versionsprüfung ist offen.

### Volume-Frame reg 0x40
**Plausibel.** 0x40 ist der häufigste der fraglichen Werte (16× als Byte-Operand). Konsistent mit „Volume wird
oft geschrieben". Exakte Frame-Struktur: offen (steckt in der Deskriptor-Engine).

## Fazit für den Modul-Port
Die **Transport- und Frame-Schicht ist lokalisiert und charakterisiert** (SPI1, `spi_xfer_byte` @ 0x23182,
Frame-Engine @ 0x20b7e, Schatten-RAM). Das ist bereits wertvoll: es bestätigt **SPI1-Master, 7-Bit/Byte-
Serialisierung, Register-Schatten-Modell**. Die **konkreten Protokoll-Konstanten (DRC-Codes, Registernummern-
Zuordnung, Versionsstring) sind in diesem Lauf NICHT verifiziert** und widersprechen teils den geborgten
B&W-Annahmen (DRC schwach, „9289" fehlt). **Empfehlung:** vor Verlass auf die B&W-Tabelle die Deskriptor-
Struktur @ RAM 0xb1c4 + ihre Programm-Init-Tabelle rekonstruieren (gezielter nächster RE-Schritt).

---
## Welle 2 — SPI1-Hardware-Konfig (extrahiert, implementiert in `src/spi_link.c`)
Stock-SPI1-Init co-lokalisiert mit dem Modul-Link-TX-Helfer (Datei 0x47dd8):
```
SPI1STAT.SPIEN=0; SPI1STAT=0
SPI1CON1 = 0x1F           ; PPRE=11 (1:1), SPRE=111 (1:1)
  | bit5 MSTEN | bit6 CKP | bit9 SMP ; bit8 CKE=0, bit10 MODE16=0  => CON1=0x027F
SPI1CON2 = 0
IEC0/IFS0 bit10 (SPI1) = 0  ; SPI1-Interrupt AUS -> Polling
SPI1STAT.SPIEN=1
```
→ **SPI-Mode 2** (CKP=1, CKE=0), Master, 8-Bit, Sample-at-End (SMP=1), 1:1-Prescale, **Polling**.
Eine zweite SPI1-Init (Datei 0x23678) nutzt `CON1=0x0264` (langsam, 64:1·7:1 ≈ 35 kHz, gleicher Mode) —
vermutlich eine separate/temporäre SPI1-Phase; der Modul-Link nutzt die co-lokalisierte 0x027F-Variante.
**Pins (aus Welle 1 / re/50):** SDI1=RP22, SDO1=RP23, SCK1=RP24, CS/Strobe=RD4 (aktiv low),
**Attention/Request-Line INT1=RP11** (Modul → PIC). Der Empfangs-Poll in `spi_link_poll()` prüft `INT1IF`,
liest das Frame und ent-stufft es. *TODO(HW): die genaue Anzahl Wert-Bytes je Register im Antwort-Frame
braucht das reale Modul zur Bestätigung.*
