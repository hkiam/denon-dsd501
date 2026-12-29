# Ideenspeicher (Stand 2026-12-29)

Nichts davon ist begonnen. Der Nutzer hat am 2026-12-29 entschieden, es vorerst beim jetzigen Umfang zu lassen; bauen
erst auf ausdrücklichen Wunsch.

## Funktionen, nach geschätztem Nutzen
1. **Radiowecker:** startet einen gemerkten Sender und wird langsam lauter. Antwortet er nicht: nächster Sender, zuletzt ein
   gespeicherter Weckton. Ohne Cloud und Handy, auch bei Internetausfall. Zu klären: Uhrzeit nach Stromausfall.
2. **Klangpaket:** gleiche Lautstärke für alle Sender, Nachtmodus gegen laute Spitzen, Equalizer. Wirkt nur auf Quellen des
   Moduls, nicht auf AUX. Vorher die Rechenlast messen (Radio allein: 24–37 % CPU).
3. **Durchsagen / Home Assistant:** Musik kurz anhalten, Durchsage spielen, weiterspielen. Offen, ob der Nutzer Home Assistant hat.
4. **Kleine Extras:** Liste der zuletzt gespielten Titel; Gastmodus (nur Sender und Lautstärke, mit Obergrenze).

Leitgedanke: „Der Lautsprecher, dem keine Cloud den Stecker zieht."

## Geparkt: eigene PIC-Firmware (2026-12-29)
Der Nachbau in `mcu-pic/` bleibt liegen und dient als Nachschlagewerk. Alles, was heute läuft, läuft mit dem Original-PIC.
- **Wieder aufgreifen, wenn** der PIC am Gerät hängen bleibt, etwa wenn das Modul nach einem Netz-Update neu startet.
- **Brächte dann:** Zeitgrenzen beim Warten auf DSP und Modul (V9, V10 in `mcu-pic/docs/08-verbesserungen.md`). Außerdem
  möglich: Strom an der USB-Buchse auch auf der Quelle AirPlay und im Standby (Bluetooth), frei belegte Tasten, Uhr im Standby, eigene Anzeigen.
- **Vorher nötig:** Programmiergerät am ICSP-Anschluss, Bootloader und ganzen Baustein sichern
  (`mcu-pic/docs/09-bootloader-sichern.md`). Dann nur kleine Änderungen, sonst nah am Original.
- **Risiko:** Der PIC steuert Netzteil, Verstärker und Schutzabschaltung; der Nachbau ist nur im Emulator geprüft.

## Verworfen
- Sprachassistent: wohl kein Mikrofon, Prozessor zu schwach.
- Radio weit zurückspulen: freier RAM reicht für ein bis zwei Minuten.
- Werbung überspringen: das Vorbild (Adblock Radio) ist archiviert.
- Sendspin: Rust-Umsetzung noch unfertig; mehrere Räume gehen über Snapcast.
