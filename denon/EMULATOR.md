# Der Denon im Emulator

```bash
docker build -t renode-denon:1.17.0 denon/docker      # einmalig
python3 denon/tools/emu_boot.py emu/img/denon-new payload.bin --seconds 24 --play-at 15 --byte-ns 8000
```

Ein Lauf dauert rund eine Minute. `emu/run/denon/` enthält danach `console.log` (Modul) und `pic.log` (PIC-Modell). Die
letzte Zeile des PIC-Protokolls ist PASS oder FAIL und bestimmt den Exit-Status.

## Was das PIC-Modell prüft (`emu/renode/cr870/DenonPic.cs`)
- Es wartet nach dem Einschalten, bis die Request-Leitung Low und dann High war.
- Es holt Nachrichten nur über Register 0x00 und nur, solange die Request-Leitung aktiv ist.
- 0xFF innerhalb einer Antwort zählt wie beim echten PIC als Datenbyte, eine Lücke ist also ein FAIL.
- Nach ready folgen 30 Konfigurationsabfragen. Fehlt danach 9 s lang eine Antwort, ist das ein FAIL (der echte PIC setzt
  das Modul zurück).
- AirPlay-Sitzung samt Quellenwechsel, Tasten, Verlassen der Quelle, Schreiben und Lesen der Konfiguration, Ausschalten.

Danach prüft `emu_boot.py` die Register des Tonausgangs, die ein Testton gesetzt hat: I2S, MCLK 256 fs.

## Ergebnis (2026-12-28, Stand mit aktiv getriebener Request-Leitung)
| Payload | Zeit je Byte | Request-Leitung | PIC-Modell | Tonausgang |
|---|---|---|---|---|
| `payload.bin` | 12 µs | ohne Pull-down | PASS | I2S, 256 fs |
| `payload.bin` | 12 µs | mit Pull-down (`--pull-down`) | PASS | I2S, 256 fs |
| `payload.bin` | 900 µs | ohne Pull-down | PASS | I2S, 256 fs |
| `payload_dev.bin` | 4 µs | ohne Pull-down | PASS | I2S, 256 fs |

12 µs und 900 µs sind die beiden Geschwindigkeiten aus dem PIC-Code (`../../firmware/stock-dialect-port-design.md` §1),
4 µs ist die Reserve. Voreinstellung sind 12 µs ohne Pull-down, weil über die Platine des Denon nichts bekannt ist.

ready kommt 8,1 s (`payload.bin`) bzw. 4,7 s (`payload_dev.bin`) nach dem Start von Stage 2. Der PIC wartet darauf ohne
Zeitgrenze: erst auf Low, dann auf High [0xfed2]. Das Image davor ließ die Leitung in Ruhe nur los. Ohne Pull-down
bleibt es in diesem Modell hängen (FAIL), mit Pull-down besteht es. Die Original-App treibt die Leitung ebenfalls selbst
und kommt ohne Pull-down durch.

## Die Original-Firmware als Gegenprobe
```bash
python3 denon/tools/stock_play.py      # rund eine Minute; braucht ../backup/firmware
```
Startet die App des Geräts gegen dasselbe PIC-Modell und lässt einen AirPlay-Sender spielen. `pic.log` zeigt jede
Nachricht des Originals. Was dabei herauskam, steht in `README.md`. Das Laufverzeichnis enthält Daten des Geräts
(WLAN, MAC) und liegt deshalb immer in `emu/run`, das git ignoriert.

## Grenzen
Nicht nachgebildet sind WLAN, DSP, Endstufe und Lücken unter Last (WLAN, mehrere Dienste). Was der PIC auf unsere Nachrichten hin
tut, stammt aus seinem Code, nicht aus einem Lauf seiner Firmware.

Frühere Fassungen dieser Seite meldeten einen „vollen Boot-Durchlauf". Das war ein Zirkelschluss: Modell und Modul
beruhten beide auf Annahmen vom Zeppelin (Versionsprüfung 9289, DRC-Quittungen auf 0xE3, Audio-Freigabe über 0xDF/0xE1),
die der PIC des Denon nicht kennt.
