# 9. Bootloader sichern

## 9.1 Geht er beim Update verloren?

| Weg | Bootloader (0x0000–0x4FFF) |
|---|---|
| Normales Denon-Update | **bleibt erhalten**; die Update-Datei enthält ihn gar nicht |
| ICSP, nur Seiten ab 0x5000 löschen und schreiben | bleibt erhalten |
| ICSP mit „Erase All“/Chip Erase, bei vielen Programmen die **Voreinstellung vor dem Programmieren** | **verloren** |

Belege:
- Das PIC-Update besteht aus 604 Paketen zu 512 Bytes (`console.c: dsp_update()`), zusammen 309 248 Bytes. Das ist genau die
  Größe von `501app_conv_div0002.bin`, und die beginnt bei 0x5000.
- Die Anwendung schreibt das Update nur ins **externe** Flash, setzt den Merker 0x50FE und springt nach 0x0200. Das interne
  Flash programmiert also erst der Bootloader. Selbst schreibt die Anwendung nur die Boot-Merker (`bootflag.c`).
- Der PIC löscht in Seiten zu 512 Befehlen, also 0x400 Adressen (Datenblatt DS39905E, S. 57). 0x5000 ist eine Seitengrenze.

*(offen)* Was der Bootloader an einer Datei prüft und was bei Stromausfall während des Kopierens passiert. Deshalb nie eine
eigene Firmware über den Update-Weg einspielen, bevor eine Sicherung vorliegt.

**Er ist nicht gegen Überschreiben geschützt:** CONFIG3 = FFFF im Update-Image heißt, kein Segmentschutz. Fehlerhafter eigener
Code mit Flash-Zugriff könnte ihn beschädigen.

## 9.2 Auslesen über ICSP (empfohlen)

Lesen verändert nichts. Pins am 64-Pin-Gehäuse (DS39905E, S. 18 und 22):

| Signal | Pin | | Signal | Pin |
|---|---|---|---|---|
| MCLR | 7 | | VSS | 9, 25, 41 |
| PGEC1 / PGED1 | 15 / 16 | | ENVREG | 57 |
| PGEC2 / PGED2 | 17 / 18 | | VCAP | 56 |
| PGEC3 / PGED3 | 11 / 12 | | | |

Die Platine benutzt **Paar 1**. Das Service-Manual der DSD-500 (Ver. 1, S. 61) nennt Pin 7 `ICSPVPP-MCU`, Pin 15 `ICSPCLK` und Pin 16 `ICSPDAT`.
Die drei Netze führen laut Schaltplan auf S. 41 zum Stecker **CON6 „D Debug Port“**, dort liegen auch UART1, VMCU und GND. Damit ist
möglicherweise kein Löten nötig. *(offen)* Die Pinbelegung von CON6 war aus der Online-Fassung nicht sicher lesbar, und ob die DSD-501 denselben
Stecker hat, ist nicht belegt. Vor dem Anschließen am Schaltplan ablesen und am Gerät durchmessen.
Quelle: https://www.manualslib.com/manual/2860846/Denon-Dsd-500.html

1. Lautsprecher abklemmen. Im offenen Gerät kann Netzspannung zugänglich sein: nur mit entsprechender Sachkunde arbeiten.
2. Versorgung am PIC messen. Der Baustein verträgt höchstens **3,6 V**. Den Programmer nicht zusätzlich speisen lassen, wenn das
   Gerät selbst versorgt ist.
3. PICkit oder Snap anschließen, Baustein **PIC24FJ256GA106** wählen. Im Programm nur **Read** benutzen, nie „Program“ oder „Erase“.
4. Zweimal lesen, zwei HEX-Dateien speichern.
5. Prüfen und Bootloader herausziehen:
   ```
   tools/check_dump.py auszug1.hex auszug2.hex bootloader.hex
   ```
   Das Werkzeug vergleicht beide Auszüge, erkennt Leseschutz und leere Bausteine und sagt, welche Original-Fassung installiert ist.
   Stimmt der Anwendungsteil mit `div0001` (V508) oder `div0002` (V510) überein, ist der Auszug mit hoher Sicherheit richtig.
6. Alle drei Dateien an zwei Orten ablegen.

**Zusätzlich sichern: das externe SPI-Flash.** Darin liegen Schriften und Schutzcodes; die Firmware enthält sie nicht vollständig.
Auslesen mit Testklammer und Flash-Programmer bei stromlosem Gerät, Größe laut Adressen mindestens 4 MB.

## 9.3 Wenn der Leseschutz aktiv ist

Das Update-Image enthält CONFIG1 = 3F7F, darin GCP = 1, also **kein** Leseschutz. Ob der Baustein so eingestellt ist, zeigt erst
das Auslesen. Kommt nur 0 zurück: **nichts löschen.** Dann bleibt der Weg über Software: GCP sperrt nur Zugriffe von außen, im
laufenden Betrieb wirkt es nicht (DS39905E, S. 253). Eine Firmware mit einem Ausgabebefehl könnte 0x0000–0x4FFF über UART1
senden. `flash_read_word()` kann das bereits. Die Originalfirmware hat aber keinen solchen Befehl, und die erweiterte Fassung müsste
über den ungesicherten Update-Weg ins Gerät. Deshalb nur zweite Wahl.

## 9.4 Falls er doch verloren geht

Das Gerät ist dann *(wahrscheinlich)* nicht endgültig unbrauchbar. `tools/notfall_image.py` erzeugt aus dem Original V510 ein vollständiges Abbild ohne
Bootloader: Reset und Interruptvektoren zeigen direkt in die Sprungtabelle der Anwendung. Alle sieben benutzten Interrupts sind
eindeutig zugeordnet, weil jede Routine ihr Flag selbst löscht.

- **Es fehlt dann:** das Einspielen von PIC-Updates am Gerät. Neue Fassungen gehen nur noch über ICSP.
- *(offen)* Ob der Bootloader beim Einschalten Hardware vorbereitet, auf die sich die Anwendung verlässt. Im Code der Anwendung
  spricht nichts dafür.
- **Am Gerät nicht erprobt.** Es ist ein Notbehelf und kein Ersatz für die Sicherung.

## 9.5 Reihenfolge

1. PIC zweimal auslesen, prüfen, ablegen.
2. Externes Flash auslesen.
3. Erst danach eigene Firmware einspielen, bevorzugt über ICSP und nur die Seiten ab 0x5000.
