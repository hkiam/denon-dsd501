# Denon-Port: wie das Modul mit dem Stock-PIC spricht

Stand: 2026-12-28. Diese Fassung ersetzt die frühere vollständig. Jene übertrug das Verhalten des Zeppelin-MCU auf den
Denon und war in wesentlichen Punkten falsch (Liste am Ende).

Quelle ist die Disassembly der PIC-Firmware `501app` (`data/denon-fw/`). Adressen in eckigen Klammern sind
Programmzähler darin. Umgesetzt in `zd1-upstream/module/os/apps/denon-linkd`. Am Gerät gesehen (2026-12-28): Start,
AirPlay-Sitzung, Ton, Lautstärke. Abgeglichen mit `mcu-pic/docs` am 2026-12-28.

**PIC-Version:** Das Update enthält V508 (`div0001`) und V510 (`div0002`). Auf dem Gerät läuft sehr wahrscheinlich
**V510**: In der gesicherten Konfiguration steht `SystemHost/HostVersion` = 510, und diesen Wert schreibt der PIC selbst,
sobald er von seiner eigenen Version abweicht [CnE-Schritt 12]. Die Adressen hier gelten für V508.

## 1. Transport
- Der PIC ist SPI-Master. Rahmen `FF 00 reg …`, Stuffing `27 → 27 27` und `FF → 27 01`.
- Das Modul hebt die Request-Leitung. Der PIC holt dann alles über **Register 0x00** ab, solange sie aktiv ist
  [0x1101a, 0x111f0]. Einzelne Register liest er dafür nicht.
- Der Empfänger [0x11bb8] überspringt 0xFF nur **vor** einem Rahmen. Läuft der Sendepuffer des Moduls mitten in der
  Antwort leer, landet das Leerbyte als Datenbyte in der Nachricht. Antworten müssen deshalb lückenlos kommen.
- Nach etwa 65000 Bytes ohne Rahmen meldet der PIC „SPI Timeout".
- Tempo, aus dem Code berechnet: Der PIC läuft mit dem internen Oszillator ohne PLL, Fcy = 4 MHz (CONFIG2 0x789F; dazu
  passt U1BRG = 8 für 115200 Baud). SPI1CON1 0x027F ergibt 4 MHz Bittakt; die Empfangsschleife braucht etwa 48 Zyklen,
  also rund **12 µs je Byte**. Nach dem Aus- und Einschalten des Moduls steht 0x0264: rund 9 kHz, etwa **0,9 ms je Byte**.
  4 MHz liegen über den 2 MHz, die das Moduldatenblatt empfiehlt; die Original-Firmware läuft am selben PIC genauso.
- Das Modul muss die Request-Leitung **aktiv auf Low** treiben, wie es die Original-App tut. Ob die Platine einen
  Pull-down hat, ist unbekannt. Bis zum 2026-12-28 ließ unser Treiber die Leitung nur los (mit Pull-up).

## 2. Start
1. Der PIC setzt das Modul zurück und wartet dann **ohne Zeitgrenze**, bis die Request-Leitung erst Low und danach High
   ist [0xfed2]. Erst danach lädt er einen Zähler mit 1000 [0x13020]; ein Tick dauert 5 ms (Timer 3/4) [0x23c0a], das
   sind 5 s. Läuft er ohne ready ab, während die Leitung High ist: „PowerOnForSureTimer up" [0x11e88], das Modul wird
   **einmal** aus- und eingeschaltet. Unsere 8 s Startzeit lösen das nicht aus, weil die Leitung so lange Low bleibt.
2. Das Modul meldet auf 0x11 `21 00` = ready.
3. Der PIC schreibt `0x49 = 00 01` und stellt dann **30 Konfigurationsabfragen** auf 0x45. Die Antworten sind reine
   Werte und werden nur **nach der Reihenfolge** zugeordnet.
4. Fehlt eine Antwort länger als 9 s: „CNE timeout, reset SMSC module". Diese Überwachung beginnt erst mit ready
   [0x13f80].

Ein weiteres ready an den laufenden PIC löst dieselbe Neuinitialisierung aus (DSP, Endstufen, 30 Abfragen). Die
DSP-Routine wartet dabei ohne Zeitgrenze auf PORTE.7; am 2026-12-28 blieb der PIC vermutlich dort hängen.

Eine Versionsprüfung („9289" auf 0x25) gibt es nicht. Der PIC fragt 0x25 aber für sein Update-Menü ab und zeigt 13 Zeichen
davon an.

Direkte Abfragen des PIC außerhalb von Register 0x00: 0x25 (Version), 0x26 (Bootloader), 0x33 (MAC), 0x37 (DHCP), 0x38 (IP),
0x3E und 0x3F (DNS), 0x32. Er nimmt dabei den ersten Rahmen, der kommt, ohne das Register zu prüfen.

## 3. Register
| Reg | Richtung | Inhalt |
|---|---|---|
| 0x00 | PIC liest | nächste Nachricht des Moduls |
| 0x11 | Modul → PIC | `21 00` ready |
| 0x28 | PIC → Modul | `21 20` Bootloader (BL2), `24 20` Neustart steht bevor, `24 21` Werkseinstellungen, `23 20` Modul-Update (unbenutzt) |
| 0x32 / 0x37 / 0x38 | Modul → PIC | Netz (Art, Weg) / DHCP / IP |
| 0x40 | beide | Sitzung `03 01 01 CODE`, Lautstärke `03 03 01 ATT` |
| 0x45 | beide | Konfiguration (CnE) lesen und schreiben |
| 0x47 | Modul → PIC | Wiedergabestatus; gesucht wird nur `id="play">` und dann `play`, `pause` oder `empty` [0x12124] |
| 0x48 | PIC → Modul | Tasten: B0 weiter, B1 zurück, B2 Stopp, B3 Start/Pause, FA Wiedergabe, 9D JBConnect. DF beim Wechsel zu AirPlay und DE beim Verlassen kommen vom PIC selbst, nicht von einer Taste |
| 0x49 | PIC → Modul | `00 01`: ready gesehen |
| 0x51 | Modul → PIC | Art des Stroms, `2A 00` = AirPlay. **V510 schickt darauf von sich aus B3 und FA** (siehe unten) |
| 0xCE | PIC → Modul | `20 ZONE` Zeitzone (Codetabelle: `mcu-pic/docs/register.md`), `22 00` Uhrzeit anfordern; nach dem Start, täglich und aus dem Uhrmenü |
| 0xCF | Modul → PIC | zehn Dezimalziffern Sekunden; genutzt wird nur die Tageszeit [0xfa7a]. Der PIC rechnet **keine** Zeitzone ein, das Modul liefert die Zeit der Zone aus 0xCE **ohne** Sommerzeit. Die Sommerzeitstunde addiert der PIC in der Anzeige [oled_show_clock] |
| 0xE2 | beide | `00 00`: gleich wird abgeschaltet, das Modul antwortet mit b0 = 1 |
| 0xF0 | beide | Kanal der Denon-App. Modul → PIC `LEN+2 00 1E TEXT` = Titel, `1F` = Interpret (UTF-8, höchstens drei Byte je Zeichen); Quittung `03 00 51 1E`. PIC → Modul: Zustandsmeldungen, unbenutzt [handle_remote_command 0x011344] |
| 0xF1 | PIC → Modul | `14 cc` Ländercode |

0x5E, 0x69 und 0x6C laufen vom Modul zum PIC. Der PIC richtet darüber **kein** WLAN ein. Auf 0xE3 meldet die
Original-App Start (`02 00`) und Ende (`03 00`); der PIC wertet beides nicht aus, wir senden es nicht.

### Tasten, die niemand gedrückt hat
Bei 0x51 = `2A` ruft V510 zweimal hintereinander `key_enter()` auf [V510: 0x1410c, 0x14110]; V508 tut das nicht. Auf der
Startseite schreibt der PIC dadurch 0x48 B3 und dann FA. Ungefiltert bekäme der Sender Pause und Wiedergabe, und eine
wartende Kopplung wäre ohne Tastendruck freigegeben. `denon-linkd` verwirft deshalb nach jedem `2A` bis zu zwei dieser
Codes, höchstens eine Sekunde lang. Tasten zählen außerdem nur, solange AirPlay die Quelle ist: B3 und FA schickt der PIC
auch für den iPod im Dock.

### AirPlay-Sitzung (0x40)
| Code | Von | Bedeutung |
|---|---|---|
| 0 | Modul | Darf AirPlay den Lautsprecher haben? |
| 1 / 2 | PIC | nein / ja |
| 3 | Modul | dann umschalten (weckt den Lautsprecher) |
| 4 | PIC | umgeschaltet |
| 5 | PIC | andere Quelle oder Standby |
| 6 | Modul | beendet; der PIC wertet das bei AirPlay nicht aus |

Ohne diese Folge wechselt der Lautsprecher nie auf das Modul, es bliebe also still. Lautstärke nimmt der PIC nur an,
wenn seine Quelle AirPlay ist und 0x51 = `2A 00` gemeldet wurde. ATT ist -8 · dB des Senders (0 bis 240), 255 stumm.
Stellt jemand die Lautstärke am Lautsprecher, schreibt der PIC sie in derselben Form an das Modul [0x247a4, 0x248ea]
und nimmt danach 200 Ticks lang keine vom Modul an.

Bestätigt durch einen Lauf der Original-App im Emulator (2026-12-28, `zd1-upstream/denon/tools/stock_play.py`): die
Folge 0, 3 und die Lautstärkewerte. 0x51 war dabei nicht zu sehen; es ist nur statisch belegt.

## 4. Umsetzung in `denon-linkd`
- Alle Empfänger (AirPlay, Snapcast, Spotify) erscheinen dem PIC gegenüber als AirPlay.
- Antwortet der PIC auf die Sitzungsfrage nicht, spielt das Modul nach vier Versuchen trotzdem.
- Konfigurationswerte liegen in `/data/zd1/denon-cne`.
- Pairing: 30 s Zeit, Bestätigung mit Start/Pause oder Wiedergabe am Gerät. Welche Taste welchen Code sendet, ist am
  Gerät zu prüfen.
- Gegen Lücken: voller Vorlauf im Sendepuffer, Echtzeitpriorität und möglichst kurze Nachrichten.

## 5. Hinweise für die eigene PIC-Firmware (`mcu-pic/`)
- Nachrichten über Register 0x00 abholen, solange die Request-Leitung aktiv ist.
- Die 30 Abfragen und ihre Reihenfolge stehen in `denon-linkd/src/cne.rs` (`BOOT`).
- Sitzungsfolge auf 0x40, `0x49 = 00 01` nach ready und die 0xE2-Quittung sind für das Modul Pflicht.
- Zeichenketten liegen im Image mit zwei Bytes je Wort; Datenadresse = Programmzähler + 0x5000.

## 6. Was früher hier stand und falsch war
- Uhrzeit in UTC, „die Zeitzone hat der PIC selbst“; „der PIC liest 0x25 nie“
- Versionsprüfung „9289" auf 0x25
- Wiedergabestatus auf 0x46 im `<rx>`-Schema
- Audio-Freigabe über DF/DE/E1/E2 mit Quittungen auf 0xE3
- WLAN-Einrichtung durch den PIC über 0x5E/0x66/0x6B/0x6C
- „0x40 ist kein Lautstärkeregister": es trägt Sitzung **und** Lautstärke
- „Emulator-Boot validiert die Kette": Modell und Modul teilten dieselben falschen Annahmen
