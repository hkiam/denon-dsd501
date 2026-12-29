# Dokumentation der PIC-Firmware des Denon DSD-501

Beschrieben ist der Stand des Branches **`mcu-pic-decomp`** (300 Funktionen in C, Rest als Original-Assembler).
Der C-Code bildet das Original **V510** (`501app_conv_div0002`) nach. Die ältere V508 (`div0001`) liegt ebenfalls im Dump; Unterschiede
stehen im [Changelog](../CHANGELOG.md). Die Aussagen gelten daher in der Regel für beide; geprüft
ist diese Gleichheit im Emulator, **nicht am Gerät**.

## Lesereihenfolge

1. [01-ueberblick.md](01-ueberblick.md): Bausteine, Speicher, Takt, Module
2. [02-modul-schnittstelle.md](02-modul-schnittstelle.md): SPI-Verbindung zum CX870-Modul: Elektrik, Frames, Abläufe
3. [03-modul-register.md](03-modul-register.md): alle Register und Kommandos in beiden Richtungen
4. [04-weitere-schnittstellen.md](04-weitere-schnittstellen.md): DSP, Verstärker, Touch, RTC, OLED, Flash, IR, UARTs, GPIO
5. [05-ablaeufe.md](05-ablaeufe.md): Start, Standby, Quellen, Lautstärke, Menüs, Update, Schutz, Zeitgeber
6. [06-entwicklerhandbuch.md](06-entwicklerhandbuch.md): Bauen, Testen, Regeln, Flashen
7. [07-offene-punkte.md](07-offene-punkte.md): Offenes, Widersprüche, verdächtige Stellen
8. [08-verbesserungen.md](08-verbesserungen.md): Todo-Liste späterer Verbesserungen, nichts davon umgesetzt
9. [09-bootloader-sichern.md](09-bootloader-sichern.md): **vor dem ersten Flashen lesen**

Wer die Gegenseite (Modul) implementiert, braucht 02 und 03. Wer die PIC-Firmware ändert, beginnt mit 01 und 06.

## Konventionen

- Belege stehen als `datei.c: funktion()`. Zeilennummern fehlen absichtlich, weil sie sich ändern.
- Ohne Zusatz ist eine Aussage **aus dem Code belegt**. *(wahrscheinlich)* heißt: aus Texten oder Zusammenhang
  geschlossen. *(offen)* heißt: nicht bekannt.
- Registernummern und Bytes sind hexadezimal. „RD4 low“ meint den Pegel am PIC.
- `g8_3812` ist eine Variable ohne belegte Bedeutung (8 Bit an Adresse 0x3812).
- Zeiten sind aus Fcy = 4 MHz gerechnet, nicht gemessen.
- Bei Widersprüchen zu `re/00` bis `re/60` und `re/99` gelten diese Dokumentation und `re/70`.
