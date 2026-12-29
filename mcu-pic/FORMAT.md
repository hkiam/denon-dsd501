# `501app_conv_*.bin` — Format des Denon-PIC-FW-Downloads

Von `firmware.denon.jp` (Basic-Auth `000300080000:nhtzdmxZ`), pro „division" (0001/0002) eine Datei; beide sind
**zwei Versionen** derselben Firmware: `div0001` = V508, `div0002` = V510 (Unterschiede: `CHANGELOG.md`). Warum der Server je „division“
eine andere Version ausliefert, ist offen.

## Befund (2026-12-28, bestätigt)
**Rohes PIC24-Programmspeicher-Image**, ein 24-Bit-Instruktionswort je **4 Datei-Bytes**, little-endian, mit dem
**4. Byte als PIC24-„Phantom-Byte" (immer 0x00)**.

- Dateigröße je 309248 B = **77312 Worte** → Programm-Adressen `0x05000 … 0x2ABFE` (PIC24: Worte an *geraden*
  Adressen, ein Wort alle 2 Adressen).
- **0 Phantom-Byte-Anomalien** über beide Dateien → Format verifiziert (jedes 4. Byte ist 0x00).
- `word[0] = 0x045100` → **GOTO 0x5100** (Opcode-High-Byte `0x04`) = Einsprung der Anwendung bei `0x5000`.
- IVT-Slots (ab Wort 2) sind alle identisch (`0x048f46` bei div0001, `0x048f9e` bei div0002) → **Default-Trap-Handler**,
  klassisches PIC24-IVT-Muster (nicht genutzte Vektoren zeigen auf einen Default-ISR).

## Strings
Direkte `strings` finden nichts (Phantom-Byte unterbricht ASCII). Nach **Entfernen jedes 4. Bytes** (`drop_every_4th`)
lesbar: Config/CnE-Namespace (`Networking/DrvCfg/WlanCfg/ActiveProfile`, `.../CountryCode`, `.../antenna`,
`Networking/IpCfg/FactoryDefault`), UI-Menü (AirPlay/Internet Radio/WPS(PIN)/Max Volume Level/Friendly Name: Cocoon 1),
Download-Auth, `firminfo.php`-URLs. Protokoll-Konstanten (DRC/Register) stehen im **Code**, nicht als Strings.

## Dekodierte Ausgaben (via `tools/pic24_unconv.py`)
- `*.prog3.bin` — 24-Bit-Worte **3-Byte-gepackt** (Phantom entfernt): kompaktes Programm-Image (231936 B).
- `*.prog4.bin` — Worte **4-Byte** (Phantom behalten): für Loader/Disassembler, die das erwarten (= Original-Layout).
- `*.ihex` — Intel-HEX, Wort-Index·2 als Adresse, **ab Adresse 0 statt 0x5000**: nicht zum Flashen geeignet. Dafür `build/dsd501.hex`.

## Korrektur
- Das Image beginnt bei Programmadresse **`0x5000`** (davor liegt der Bootloader) und reicht bis `0x2ABFE`; die
  letzten drei Worte **sind** die Config-Words. Frühere Fassungen gingen von Ladeadresse 0 aus.

## Offen
- Bedeutung der „division“ beim Download. Hardwarevarianten sind es wahrscheinlich nicht, s. `docs/07-offene-punkte.md`, 7.4.
