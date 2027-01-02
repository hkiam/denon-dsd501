# DSD-501 — Grundsystem flashen (serielle Konsole + BL2-TFTP)

Diese Anleitung spielt das **Grundsystem** (`denon_os.bcd`) in die **App-Partition** des Moduls ein. Das brauchst du
nur selten: beim **ersten** Aufspielen des Ports und wenn sich **Kernel oder Grundsystem** ändern. Laufende
System-Updates gehen danach **ohne** serielle Konsole über das Netz (siehe „Danach" unten).

Der Weg führt über das **BL2-Menü** per **TFTP**. Der Web-Updater funktioniert für unsere Images **nicht** (warum, steht
unten). BL1 und BL2 selbst werden dabei nicht angefasst.

> **Dies ist der abgesicherte Weg und zugleich das Recovery-Netz.** In Erprobung ist ein Weg **ganz ohne Öffnen und
> ohne UART** über das Netz: [`ohne-uart-flashen.md`](ohne-uart-flashen.md). Sobald er am echten Gerät belegt ist, wird
> er der Hauptweg; die serielle Konsole bleibt dann für den Notfall.

> Jeder Flash geht nur mit dem Einverständnis des Gerätebesitzers. Die App-Partition ist **kein** geschützter Bereich
> (BL1/BL2/PIC-Bootloader bleiben unberührt) — ein Fehlschlag ist über das BL1-Menü reparierbar.

## Voraussetzungen
- **UART-Adapter, 3,3 V TTL**, an der Modul-Konsole, Terminal **115200 8N1**. (Kein Löten an SPI/Ton nötig; nur die
  Konsole, siehe [UART-Konsole anschließen](#uart-konsole-anschließen).)
- Das Modul am **LAN** (BL2 holt sich per DHCP eine Adresse, die auf der Konsole erscheint).
- Gebautes **`denon_os.bcd`** (siehe `denon/BUILD.md`). **Nur diese Datei** flashen — nicht `os.bcd` / `os-debug.bcd` /
  `os-zd1l.bcd` (die tragen den Preloader und die Konfiguration des B&W Zeppelin).
- **Rückweg gesichert:** eine Sicherung der Original-Firmware als `.bcd` (`denon-dsd501-stock.bcd`) sowie ein NAND-Backup
  mindestens der Partitionen App, BL2, CnE, PersParam. Ohne Rückweg **nicht** flashen.

## UART-Konsole anschließen
Die Konsole liegt auf der vielpoligen Stiftleiste der Hauptplatine. Sie ist der Weg für den Erstflash und der
Notzugang, wenn das Gerät nicht mehr ins Netz kommt. `[HW]`

![Hauptplatine von unten mit den drei Lötstellen und dem USB-TTL-Wandler](../../images/uart-konsole.jpg)

| Kabel im Bild | Signal am Gerät | Richtung | an den USB-TTL-Wandler |
|---|---|---|---|
| Schwarz | GND | | GND |
| Braun | TXD | kommt vom Board | RXD |
| Weiß | RXD | geht ins Board | TXD |

1. Gerät vom Strom trennen, Unterboden abnehmen. Man blickt auf die Lötseite der Hauptplatine.
2. Die Aufdrucke `I2C_BCO_MCLK` und `NRESET_MOD` an der Stiftleiste suchen. Alle drei Lötstellen liegen in der Spalte
   auf der Seite von `I2C_BCO_MCLK`: **GND** in der Reihe von `NRESET_MOD`, direkt neben dem Stift von `I2C_BCO_MCLK`;
   dann, von `I2C_BCO_MCLK` weg, **TXD** und **RXD**.
3. Kabel anlöten und auf Brücken zu den Nachbarstiften prüfen. Die Kabelfarben sind frei wählbar, es zählt die Position.
4. Den Wandler auf **3,3 V** stellen (im Bild der gelbe Jumper zwischen `VCC` und `3V3`). Keine 5-V-Pegel, kein RS-232.
5. GND an GND, TXD und RXD **gekreuzt** anschließen. `5V`, `VCC` und `3V3` nicht mit dem Gerät verbinden; es läuft am
   eigenen Netzteil.
6. Terminal mit 115200 8N1 öffnen, dann das Gerät einschalten. Bleibt die Anzeige leer, sind meist TXD und RXD vertauscht.

## Gefahren — diese Tasten NIE drücken
- **BL1-Menü:** nicht `6` (Erase Flash, Bereich ungetraced).
- **BL2-Menü:** nicht `6` (Image ungültig), `7` (CnE Werksdefault), `8` (MAC0), `9` (GUID), `a` (TVID), `f` (Bootloader
  per TFTP ersetzen).
- **Den Strom während des Flashens nicht trennen.**

## 0. Rettungsweg zuerst bestätigen (schreibt nichts)
1. Terminal 115200 öffnen, Gerät neu starten (Netzstecker oder `sys reboot`).
2. Sobald **„FLB running"** erscheint: im ~2-Sekunden-Fenster wiederholt **`0x02`** senden (ohne Enter), bis das
   **BL1-Menü** aufgeht:
   ```
   Bootloader Level 1  Menu (Jul 23 2010, …):
    1) Download Bootloader Level 2
    2) Show Meta Info
    3) Reset
    4) Start Bootloader Level 2
    5) Start Application
    6) Erase Flash
   ```
3. **`5`** (Start Application) → das Gerät fährt normal hoch. Damit ist der Rettungsweg bestätigt, **bevor** du etwas
   riskierst.

## 1. Ins BL2-Menü
1. Neu starten, wieder **`0x02`** → BL1-Menü.
2. **`4`** (Start Bootloader Level 2). Nach ~13 s kommt das BL2-Menü:
   ```
   Bootloader Level 2 Menu  (Mar 30 2012, …):
    4) Start Image
    5) Print Image Info
    …
    e) Download Image Only (TFTP)     ← unser Weg
    f) Download Bootloader (TFTP)      ← MEIDEN
   ```
3. Die **IP** notieren, die BL2 auf der Konsole zeigt (`… IP address: <IP>`).

## 2. Flashen (der eigentliche Schreibschritt)
1. In BL2 **`e`** (Download Image Only, TFTP) senden. **Warten**, bis die Konsole
   `open handle(…)` **und danach** `FirmwareUpdate::setError() eErrorCode 0` zeigt, dann **noch 2 s**.
   Wer zu früh sendet, bekommt **„Wrong BCD version" (Fehler 667)** — BL2 lehnt ab und schreibt nichts.
2. Vom Rechner das Image per TFTP schicken:
   ```
   python3 denon/tools/tftp_put.py <IP> denon_os.bcd
   ```
   (~30 s.) Dabei loggt BL2 für unser unverschlüsseltes Image:
   `Its a BCO Image` · `encryption mode = 0` · `setDecryptionError Data not encrypted`.
   **Das ist harmlos** — BL2 brennt trotzdem (Begründung unten).
3. Die Konsole muss **„download with TFTP was successful"** melden. (Die CRC allein beweist nichts: Nach einer Ablehnung
   läge das alte Image noch da, dessen CRC ist auch in Ordnung.)
4. **`5`** (Print Image Info) senden: nur weiter, wenn **„Application: CRC ok"** erscheint.
5. **`4`** (Start Image) senden.

## 3. Prüfen
Nach dem Start über die Konsole bzw. per SSH:
- Boot-Banner zeigt die neue Version: `zd1 module OS <version> …`.
- `zd1.image=` in `/proc/cmdline` entspricht dem Wert aus `payload.bin` des Baus.
- `zd1-slot plan` liefert Werte (Grundsysteme ohne den Slot-Mechanismus kennen das Subkommando nicht).
- PIC meldet sich (`/run/denon-pic-ready`), Dienste laufen, `/data` ist unverändert.

## 4. Zurück auf die Original-Firmware
Genau derselbe Ablauf, aber mit deiner gesicherten `denon-dsd501-stock.bcd` statt `denon_os.bcd`. Geht ein Flash schief,
bringt dich das **BL1-Menü** (`0x02` → `4` → BL2) jederzeit zurück ins BL2-Menü, um neu einzuspielen.

## Warum nicht der „normale" Web-Updater?
Der Reflex ist, das Image „normal" über den Web-Updater einzuspielen und dafür ein „gültiges" (verschlüsseltes) File zu
bauen. Das hilft hier **nicht**:

- **Blowfish ist nicht der Blocker.** Die `.bcd`-Verschlüsselung ist **optional und aus** (`EncryptionMandatory=0`), und
  der Key ist ohnehin bekannt (BridgeCos Platzhalter `FEDCBA9876543210`, IV `12345678`). BL2 nimmt unser **unverschlüsseltes**
  Image über TFTP direkt an — Verschlüsseln würde den Flash-Weg nicht ändern.
- **Der Web-Updater erwartet ein Denon-Wrapper-Format:** einen 28-Byte-Kopf (Typ, `.bcd`-Länge, **Länge eines
  PIC-Teils**, CRC32) **plus einen PIC-Firmware-Teil**. Ohne PIC-Teil läuft seine Verarbeitung in eine Endlosschleife;
  **mit** PIC-Teil würde er **den PIC flashen**.
- Dieser Port **behält den Stock-PIC** bewusst. Den PIC zu beschreiben ist der riskanteste und schwerst reparierbare
  Eingriff und hier unnötig. Ein Wrapper-File zu bauen wäre viel Reverse-Engineering, das den PIC in **jedes** Update
  zöge — ohne Gewinn.

Deshalb ist der **TFTP-Weg (`e`)** der richtige für die App-Partition. Die technischen Einzelheiten zum Container, zum
Section-Parser und zum PIC-Update (`DM850IMG` vs. `DM850BL` → Bootloader bleibt erhalten) stehen in
`docs/module/vendor-update-format.md`.

## Danach: Updates ohne serielle Konsole
Sobald ein Grundsystem mit Slot-Mechanismus läuft, kommen neue **System**-Versionen über das Netz, ganz ohne UART:
Weboberfläche → System → Update mit `dsd501-update.bin`, oder `denon/tools/dev.py <IP> update <DATEI>`. Sie landen in
einem freien Slot, starten einmal zur Probe und fallen bei Problemen von selbst auf die vorige Version zurück
(`denon/README.md`, „Updates über das Netz"). **Nur Kernel und Grundsystem** brauchen weiterhin den seriellen Weg oben.
