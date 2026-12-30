# Sichern und Flashen

> **Am Gerät hat das noch niemand gemacht.** Der Nachbau ist nur im Simulator geprüft. Der PIC steuert Netzteil, Verstärker und
> Schutzabschaltung; eine fehlerhafte Firmware kann Hardware beschädigen.

## Zuerst den Bootloader sichern

Der Bootloader (0000–4FFF) steht in keiner Update-Datei. Ist er weg, bekommt man ihn nicht wieder.

| Weg | Bootloader |
|---|---|
| normales Denon-Update | bleibt erhalten |
| ICSP, nur Seiten ab 5000 löschen und schreiben | bleibt erhalten |
| ICSP mit „Erase All“, oft die Voreinstellung vor dem Programmieren | **verloren** |

**Anschluss.** Pins am 64-Pin-Gehäuse: MCLR 7, PGEC1 15, PGED1 16, VSS 9, 25, 41. Laut Service-Manual der DSD-500 (Schaltplan
S. 41, Pinliste S. 61, [ManualsLib](https://www.manualslib.com/manual/2860846/Denon-Dsd-500.html)) führen diese Leitungen zum
Stecker CON6 „D Debug Port“, zusammen mit UART1, VMCU und GND. Ob der Stecker auch auf der DSD-501 sitzt, ist *(offen)*. Vor dem
Anschließen nachmessen.

1. Lautsprecher abklemmen. Im offenen Gerät kann Netzspannung liegen.
2. Versorgung am PIC messen, höchstens 3,6 V. Der Programmer darf nicht zusätzlich speisen.
3. PICkit oder Snap, Baustein PIC24FJ256GA106, nur **Read**. Zweimal lesen, zwei Dateien speichern.
4. Prüfen:
   ```
   tools/check_dump.py auszug1.hex auszug2.hex bootloader.hex
   ```
   Das Werkzeug vergleicht beide Auszüge, erkennt Leseschutz und leere Bausteine und nennt die installierte Version.
5. Das externe SPI-Flash ebenfalls auslesen (4 MB). Darin liegen Schrift und Schutzcodes.

Kommt beim Lesen nur 0 zurück, ist der Leseschutz aktiv: **nichts löschen**.

## Eigene Firmware einspielen

1. `tools/build.sh` erzeugt `build/dsd501.hex` mit Config-Words, aber ohne Bootloader. Nur diese Datei verwenden.
2. Im Programmer ausschließlich die Seiten ab 5000 löschen und schreiben, nie „Chip Erase“.
3. UART1 mitlesen. Der PIC startet nach dem Programmieren einmal von selbst neu.

`build/dsd501_conv.bin` hat das Format eines Denon-Updates. Dieser Weg ist unerprobt: Was der Bootloader prüft und was bei einem
Stromausfall während des Kopierens passiert, ist unbekannt.

## Wenn der Bootloader doch weg ist

`tools/notfall_image.py` baut aus dem Original ein Abbild, das ohne Bootloader startet. Updates über das Netz gehen dann nicht
mehr, nur noch über ICSP. Auch das ist unerprobt.
