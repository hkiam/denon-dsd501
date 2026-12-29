> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 50 — Startup / Clock / PPS-Pin-Mapping (Welle 1, extrahiert)

Vollständig aus der Stock-FW extrahiert (nicht geraten). Evidenz = Datei-Offsets im Stock-conv-Image
(`tools/work/out_full/listing.txt`). Implementiert in `src/startup.c` + `src/config.c`.

## Clock / Oszillator (Datei 0x5dd0, 0x5ec8)
```
0x5dd0:  if (OSCTUN == 0) OSCTUN = 0x0A;   // FRC-Trim  (0x0748)
0x5ec8:  CLKDIV = 0;                        // kein CPU-Divide -> Fcy = 16 MHz (0x0744)
0x5ed4:  AD1PCFG = 0xFFFF;                  // alle AD-Pins digital (0x032c)
```
→ **Taktquelle ist die interne FRC + PLL** (OSCTUN-Trim beweist FRC; CLKDIV=0 → Fcy≈16 MHz).
Das bestätigt `FNOSC=FRCPLL` in `config.c`. *Der rohe CONFIG2-Fuse-Wert liegt außerhalb des Dumps
(FORMAT.md), aber die Quelle ist durch die Init eindeutig belegt.*

## PPS-Pin-Mapping (Datei 0x5dfc; Unlock/Lock 0x5fdc/0x5fb8)
Unlock-Sequenz (Standard PIC24): `OSCCONL = 0x46; = 0x57; IOLOCK(bit6)=0`. Danach:

| Richtung | Register | Feld | Wert | → Signal / Pin |
|---|---|---|---|---|
| IN  | RPINR20 (0x6a8) | SDI1R | 0x16=22 | **SPI1 SDI ← RP22** (Modul-Link) |
| OUT | RPOR11 (0x6d7)  | RP23R | 7=SDO1  | **SPI1 SDO → RP23** (Modul-Link) |
| OUT | RPOR12 (0x6d8)  | RP24R | 8=SCK1OUT | **SPI1 SCK → RP24** (Modul-Link) |
| IN  | RPINR0 (0x681)  | INT1R | 0x0b=11 | **INT1 ← RP11** (Modul-Attention/Request-Line) |
| IN  | RPINR18 (0x6a4) | U1RXR | 0x1d=29 | UART1 RX ← RP29 |
| OUT | RPOR7 (0x6ce)   | RP14R | 3=U1TX  | UART1 TX → RP14 |
| IN  | RPINR19 (0x6a6) | U2RXR | 0x15=21 | UART2 RX ← RP21 |
| OUT | RPOR13 (0x6da)  | RP26R | 5=U2TX  | UART2 TX → RP26 |

→ **Modul-SPI-Link-Pins aufgelöst** (vorher „HW-gated"): SDI1=RP22, SDO1=RP23, SCK1=RP24, plus die
**Attention-Line INT1=RP11** (wichtig für Welle 2: der Modul-Poll-Trigger).

## Chip-Select / Strobe des Modul-Links
`reg_write` (rom:0110c2) macht `LATD &= ~0x10` → **CS/Strobe = RD4, aktiv low** (0x02dc = LATD, bit 4).
In `src/spi_link.c` als `LATDbits.LATD4` implementiert.

## Port-Richtungen / Pegel (Datei 0x5ecc..0x5fac)
Vollständige TRIS/LAT-Sequenz 1:1 nach `src/startup.c:port_init()` übernommen (bset TRIS = Eingang,
bclr = Ausgang; LAT = Pegel). Auszug der gesetzten Ausgänge mit Initialpegel: LATE6=1, LATF1=1, LATC13=1,
LATE0=1, LATE4=1, LATF0=0, LATG8=1, LATE2=1, LATB13=1, LATD10=1, LATB7=0, LATD9=0. Eingänge u. a.:
RB3/4/5/6/8/12, RD5/6/7/11, RE3/7, RF6. (Die genaue Funktion einzelner GPIO — Taster/LED/Mute — wird in
späteren Wellen zugeordnet.)

## Status Welle 1
**Vollständig extrahiert + implementiert + baut.** Kein Rest-TODO(HW) in diesem Subsystem außer dem rohen
CONFIG-Fuse-Wort (physisch nicht im Dump; Oszillator-Quelle aber eindeutig belegt).
