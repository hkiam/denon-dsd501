> **Überholt in Teilen.** Diese Notiz nimmt Ladeadresse 0 an; Funktionszuordnungen und Folgerungen daraus sind falsch.
> Maßgeblich ist [70-verifizierte-fakten.md](70-verifizierte-fakten.md).
> Untersucht wurde `div0001` (V508); Adressen gelten nicht für V510, die heutige Vorlage.

# 30 — Audio-/DSP-/Amp-Bring-up (kritischer Machbarkeits-Blocker)

Frage: Wie groß ist der Rückbau von DSP-Image-Download (ADSP-2148x/SHARC), Codec-/Takt-Init (CS2000 o. Ä.)
und Amp-Einschalt-/Schutz-Sequenz (AD83586)? Grundlage: Code/Daten-Klassifikation des Roh-Images,
`tools/work/out_map/{functions_map,i2c1_detail}.txt`.

## Befund 1 — KEIN großes DSP-Firmware-Image im PIC-Flash (wichtig, entlastend)
Die Code/Daten-Analyse über das gesamte Image (2 KWort-Blöcke, Anteil hochbyte==0 und ASCII-druckbar) zeigt:
- Großer Nicht-Code-Bereich nur bei **Datei 0x6000–0x16000** — und der ist **mehrsprachige UI-Strings +
  16-Bit-Tabellen** (druckbar, hochbyte==0), **kein hochentropisches Binär-Blob**.
- Der Rest (0x16000–0x4A000) ist **durchgehend PIC-Code**.
- Das Image füllt den Flash fast ganz: **77 312 von ~85 000 Wörtern** (PIC24FJ256GA106 = 256 KB Flash).
  Es ist **physisch kein Platz** für ein mehr-KB-SHARC-Image.

→ **Der PIC lädt mit sehr hoher Wahrscheinlichkeit KEIN SHARC-DSP-Programm aus seinem eigenen Flash.**
Der gefürchtetste Blocker — ein undokumentiertes, aus *dieser* FW zurückzubauendes DSP-Image — ist in der
PIC-FW **nicht vorhanden**. Konsequenzen (eine davon trifft zu, zu klären):
  1. Die SHARC bootet **selbständig** aus eigenem Boot-Speicher (SPI-Flash/EEPROM/ROM am DSP). Dann muss eine
     Ersatz-PIC-FW das DSP-Image **gar nicht** kennen — nur die Steuer-/Freigabe-Handshakes. **Best case.**
  2. Das DSP-Image liegt in einem **separaten SPI-Flash auf dem Board**, und der PIC streamt es nur durch
     (Pass-through). Dann brauchen wir das Image nicht zu erzeugen, müssen aber den Streaming-Pfad nachbauen.
  3. Es gibt gar keinen klassischen DSP-Boot-Download (fester DSP-Code). **Auch gut.**
  Keine dieser Varianten verlangt, ein DSP-Binär aus der PIC-FW zu rekonstruieren.

## Befund 2 — I2C1 aktiv (Codec-/Takt-/Amp-Kandidat)
- **I2C1** wird genutzt: `I2C1CON 0x0206` referenziert (~15×), eigene I2C-Primitive-/Handler-Funktionen
  (`rom:02061a` 48 B/11 Caller = Byte-Primitive; `rom:01f3a6`, `rom:01f5fe`, `rom:00117a`).
- Eine reale ISR (IVT-Slot 0x34 → `0x048a66`) sitzt wahrscheinlich auf dem I2C1-Master-Vektor.
- I2C ist der klassische Bus für **CS2000-CP** (Takt-Generator) und Codec-Konfiguration. Die konkreten
  **I2C-Geräteadressen** (z. B. CS2000 0x9C/0x9E) ließen sich in diesem Lauf noch nicht eindeutig herausziehen
  (die I2C-Funktionen arbeiten über RAM-Strukturen, Adresse als Variable) — **offener, aber machbarer** Punkt.

## Befund 3 — Amp AD83586 / Einschalt-Schutz
- Kein eindeutiger Treffer in diesem Lauf. AD83586 wird typ. über I2C oder GPIO-Sequenz + Mute/Protect-Pins
  bedient. Kandidaten: die GPIO-/Timer-getriebenen Sequenz-Funktionen (viele Timer-berührende Funktionen,
  s. `functions_map.txt`) und die I2C-Handler. **Noch nicht lokalisiert.**

## Ehrliche Komplexitäts-Einschätzung
- **DSP-Image-Download: wahrscheinlich KEIN Blocker** (kein Image im PIC-Flash). Das verschiebt die Audio-
  Machbarkeit deutlich nach „realistischer" — vorbehaltlich der Klärung, wie die SHARC tatsächlich bootet
  (Board-Analyse / DSP-Boot-Pins / evtl. separater SPI-Flash).
- **Verbleibende Audio-Arbeit (mittel, aber umgrenzt):**
  - Codec-/Takt-Init über I2C (CS2000 + Codec-Register) — Register-Sequenz aus den I2C-Handlern rückbaubar.
  - Amp-Einschalt-/Mute-/Schutz-Sequenz (AD83586) — GPIO/I2C-Sequenz, lokalisierbar.
  - I2S-/Takt-Routing am PIC (Pin-Config, PPS `RPINR/RPOR`).
- Das ist **Register-Sequenz-RE** (Schreibreihenfolgen + Werte), nicht das Zurückbauen eines DSP-Compilats —
  aufwendig, aber **grundsätzlich leistbar** aus genau dieser FW.

**Netto:** Der als „nicht rekonstruierbar" befürchtete DSP-Bring-up ist nach aktueller Evidenz **kein
undokumentiertes Firmware-Blob**, sondern eine (umgrenzte) Folge von Codec/Takt/Amp-Register-Sequenzen über
I2C/GPIO. Das ist der Dreh- und Angelpunkt für das Machbarkeits-Verdikt (`99-…`).
