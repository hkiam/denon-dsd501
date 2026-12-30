# SPI-Protokoll zwischen PIC und Modul

So reden PIC und Netzwerkmodul miteinander, gelesen aus dem PIC-Code (`link.c`, `link_ctrl.c`). Was die einzelnen Register
bedeuten, steht in [register.md](register.md). Wer nur eine Gegenstelle bauen will, findet am Ende den
[Mindestumfang](#mindestumfang-einer-gegenstelle).

## Leitungen

| Signal | PIC | Richtung | Bedeutung |
|---|---|---|---|
| CS | RD4 | PIC → Modul | low = ausgewählt |
| Request | RD5 | Modul → PIC | **high = Modul hat Daten**, low = Ruhe |
| SCK | RP24 | PIC → Modul | Takt, PIC ist Master |
| SDO | RP23 | PIC → Modul | Daten |
| SDI | RP22 | Modul → PIC | Daten |
| Modul-Reset | RF0 | PIC → Modul | low = Reset; low auch beim Abschalten |
| Modul-Versorgung | RE0 | PIC → Schaltung | *(wahrscheinlich)* Versorgung, wird vor RF0 eingeschaltet |
| Update-Daten | RP21 (UART2 RX) | Modul → PIC | nur beim Firmware-Update, siehe [hardware.md](hardware.md#uart2-update-daten) |

SPI1 (`timers.c: spi1_init_fast()`): SPI1CON1 = 0x027F, also Master, 8 Bit, höchstes Bit zuerst, CKP = 1, CKE = 0,
SMP = 1, Teiler 1:1. SCK = 4 MHz.

- CKP = 1: Takt ruht auf high.
- CKE = 0: Daten wechseln beim Übergang von Ruhe zu aktiv (fallende Flanke) und gelten bei der steigenden Flanke.
- Das ist **SPI-Modus 3** (CPOL = 1, CPHA = 1).

**Langsamer Takt:** Nach `link.c: module_power_cycle()` ist SPI1CON1 = 0x0264, Teiler 64 · 7, also rund **8,9 kHz**.
Kein Code stellt danach auf 4 MHz zurück, außer dem nächsten `system_boot()`. Die Gegenstelle muss beide Takte können.

**Request muss aktiv getrieben werden.** `link_wait_req_low_high()` wartet ohne Zeitgrenze auf erst low, dann high.
Ob die Platine einen Pull-down hat, ist *(offen)*.

## Frames

Jeder Frame des PIC beginnt mit `FF` und einem Typbyte. CS bleibt über den ganzen Frame low und geht danach high.

| Typ | PIC → Modul | Modul → PIC |
|---|---|---|
| 00 | Register schreiben: `FF 00 reg v1 v2` | – |
| 01 | Register anfordern: `FF 01 reg 00 00` | Kurzantwort: `01 reg v1 v2` |
| 02 | Block schreiben: `FF 02 reg len_lo len_hi daten…` | – |
| 03 | Block anfordern: `FF 03 reg 00 00` | Block: `03 reg len_lo len_hi daten…` |

Es gibt **keine Prüfsumme, keine Sequenznummer und keine Quittung** auf Frame-Ebene.

### Stuffing

| Nutzbyte | gesendet |
|---|---|
| `27` | `27 27` |
| `FF` | `27 01` |

Startbyte und Typ werden nie ersetzt. Längen zählen die Nutzbytes **vor** der Ersetzung.
Der PIC wendet die Regel nicht überall an:

| Funktion | ersetzt | **nicht** ersetzt |
|---|---|---|
| `reg_write()` | reg, v1, v2 | – |
| `reg_read_req()`, `block_read_req()` | reg | die zwei Nullbytes |
| `reg_write_block()` | reg, len_lo, Daten | len_hi (immer 00) |
| `link_send_long()` | reg, beide Längenbytes, Daten | – |
| `cne_command()` | len_lo, Schlüssel, Wert | reg (45), len_hi, Kennung, Schlüssellänge |
| `cne_write(40)` | reg, Wert | Länge, Kennung |
| `cne_write(58)` | reg | **Länge und Name** |
| `cne_write(6C)`, `cne_write(68)` | reg | Rest (feste Werte ohne 27/FF) |
| `source.c: module_command()` | – | alles (feste Werte ohne 27/FF) |

Ein Empfänger, der die Regel ab dem Registerbyte überall anwendet, liest alle vorkommenden Frames richtig. Einzige
Ausnahme wäre `cne_write(58)` mit `27` (Apostroph) oder `FF` im Namen; diese Funktion ruft im C-Code aber nur
`set_device_name()` auf, die selbst keinen Aufrufer hat.

### Beispiele

| Aktion | Bytes |
|---|---|
| Nächster Titel (DRC B0) | `FF 00 48 B0 00` |
| DRC-Kommando 27 | `FF 00 48 27 27 00` |
| Modul neu starten | `FF 00 28 24 20` |
| Anstehende Meldung abholen | `FF 01 00 00 00` |
| Version anfordern | `FF 03 25 00 00` |
| Quittung für Kommando 20 | `FF 02 F0 04 00 03 00 51 20` |
| CnE lesen: `cneDeron/Contrast` | `FF 02 45 13 00 52 11 63 6E 65 44 65 72 6F 6E 2F 43 6F 6E 74 72 61 73 74` |
| CnE schreiben: derselbe Schlüssel = „112“ | `FF 02 45 16 00 57 11 63 6E 65 44 65 72 6F 6E 2F 43 6F 6E 74 72 61 73 74 31 31 32` |
| Lautstärke an AirPlay (Wert 78) | `FF 02 40 04 00 03 03 01 78` |
| Antwort: Modul bereit | `01 11 21 00` |
| Antwort: DHCP-Adresse, v2 = 32 | `01 32 32 32` |
| Antwort: CnE-Wert „112“ | `03 45 03 00 31 31 32` |
| Fernkommando „lauter“ | `03 F0 03 00 02 00 20` |

Im letzten Beispiel steht im Block eine zweite Länge (`02 00`), siehe [Register F0](register.md#register-f0-zustand-und-fernsteuerung).

### CnE-Zugriff (Register 45)

`FF 02 45 len_lo len_hi op keylen schlüssel [wert]`, op = `52` („R“) lesen oder `57` („W“) schreiben,
len = keylen + Länge des Werts + 2. Text ohne Nullbyte am Ende.

`cne_command()` rechnet die Länge fehlerhaft: len_hi = Länge / **265** statt / 256, len_lo = Rest. Bis Länge 255 ist das
folgenlos. Zwischen 256 und 264 passt der Wert nicht in ein Byte.

## Empfang

`link_receive()`:

1. CS low. Der PIC sendet `FF` und liest, bis etwas anderes als `FF` kommt.
2. `01`: reg, v1 und v2 lesen, je mit Rückersetzung.
3. `03`: reg, len_lo, len_hi lesen, dann len Nutzbytes nach `rx_data` (RAM 0x194E), je mit Rückersetzung.
4. Jeder andere Wert wird verworfen, die Suche geht weiter.
5. CS high, danach `link_dispatch()`.

**Folgen für die Gegenstelle**

- Solange nichts zu senden ist, `FF` ausgeben. Vor dem Frame sind beliebig viele Füllbytes erlaubt.
- Innerhalb eines Frames kein Füll-`FF` einschieben. Der PIC hält es für Nutzdaten.
- Ein Byte dauert bei 4 MHz 2 µs, danach folgen meist 40 bis 90 µs Pause. Einen Handshake dazwischen gibt es nicht: Das
  nächste Byte muss rechtzeitig im Schieberegister stehen.
- Die vom PIC beim Lesen gesendeten `FF` sind kein Frame-Anfang.
- Der Puffer wird **nicht auf Länge geprüft**. Welche Länge sicher ist, hängt vom Register ab: Direkt hinter
  0x194E liegen weitere Variablen, `g_link_flags` bereits an 0x1A76. Mehr als **296 Nutzbytes** (0x1A76 − 0x194E)
  überschreiben den Zustand des Links. Größere Antworten sind auf Blöcke aufzuteilen.

### Zeitgrenzen

| Grenze | Wert | Wirkung |
|---|---|---|
| Warten auf Frame-Anfang | 65 000 Bytes (0xFDE8), im Simulator rund 4,6 s | Ausgabe „SPI Timeout…“, Empfang abgebrochen |
| Bereitmeldung nach dem Start | 1000 Ticks = 5 s (`g16_3844`) | war das Modul nie bereit, einmal `module_power_cycle()` |
| Erneute Anfrage | `g_link_timer` > 199 = 1 s | hängende Anfrage wird zurückgesetzt |
| Sperre nach „bereit“ | `g_link_timer` > 600 = 3 s | so lange holt `link_req_poll()` **nichts** ab |
| Innerhalb eines Frames | keine | der PIC taktet einfach weiter |

Bei 8,9 kHz dauern 65 000 Bytes rund 58 s.

## Normalbetrieb

```mermaid
sequenceDiagram
  participant M as CX870-Modul
  participant P as PIC
  M->>P: Request (RD5) high
  P->>M: FF 01 00 00 00 (CS low, dann high)
  Note over P: CS erneut low, sendet FF
  M-->>P: FF … FF, dann 01 reg v1 v2 oder 03 reg len daten
  Note over P: CS high, link_dispatch()
  M->>P: Request low, wenn nichts mehr ansteht
```

`link.c: link_req_poll()` läuft in jeder Runde der Hauptschleife und in `system_poll()`. Bei Request = high fragt sie
Register **00** an, das heißt „nächste anstehende Meldung“. Das Modul bestimmt selbst, was es liefert.
Pro Aufruf wird ein Frame verarbeitet. Bleibt Request high, folgt beim nächsten Aufruf die nächste Anfrage.

Daneben fragt der PIC gezielt an (`link_request_and_dispatch()`), unabhängig von Request. Er wertet danach den **ersten**
Frame aus, der kommt, und prüft nicht, ob das Register passt. Die Antwort sollte deshalb vor anderen Meldungen kommen.

Zustandsbits in `g_link_flags`: 01 Tastendruck in Arbeit, 02 erste Abfrage nach dem Einschalten, 04 Link freigegeben,
08 Anfrage läuft, 10 Empfang läuft, 80 Sperrzeit.

## Start des Moduls

`system.c: system_boot()`:

```mermaid
sequenceDiagram
  participant P as PIC
  participant M as CX870-Modul
  P->>M: module_reset(): RC13 high, 15 ms, RE0 und RF0 high, rund 0,75 s, RC13 low
  Note over P: link_wait_req_low_high(), ohne Zeitgrenze
  M->>P: Request low
  M->>P: Request high
  Note over P: Hauptschleife, Frist 5 s
  P->>M: FF 03 25 00 00 (Version, einmalig)
  M-->>P: Block 25
  P->>M: FF 01 00 00 00
  M-->>P: 01 11 21 00 (bereit)
  P->>M: FF 00 49 00 01
  Note over P: DSP und Verstärker einrichten
  P->>M: 30 CnE-Leseanforderungen direkt hintereinander
  Note over P: 3 s Sperre
  loop 30-mal, Reihenfolge fest
    P->>M: FF 01 00 00 00
    M-->>P: Block 45 mit dem nächsten Wert
  end
  P->>M: Rundum-Meldung aller Zustände über F0
```

Regeln für die Gegenstelle:

- Die 30 Antworten auf Register 45 müssen **in der Reihenfolge der Anfragen** kommen. Der PIC ordnet sie nur über den
  Zähler `g_cne_step` zu, die Antwort enthält keinen Schlüssel. Auch fehlende Werte brauchen eine Antwort.
- Das Modul muss 30 Anfragen puffern können, bevor es die erste beantwortet.
- Kommt der Zähler nicht voran, sendet der PIC nach rund 10 s `FF 00 28 24 20` („CnE timeout“, `stock_main()`) und
  durchläuft `link_wait_module_boot()`.
- Meldet das Modul `11 23` statt `11 21`, ist es im Bootloader 2; der PIC geht in den Update-Zustand (`g8_0a68` = 1).

### Neustart im Betrieb: `link_ctrl.c: link_wait_module_boot()`

| Schritt | wartet auf | höchstens |
|---|---|---|
| 1 | Request high | 80 · 0,36 ms ≈ 30 ms |
| 2 | Request low | 16 384 · 0,36 ms ≈ 6 s |
| 3 | Request high | 8 192 · 3,6 ms ≈ 29 s |

Nach Ablauf geht es ohne Fehlermeldung weiter. Die Konsole zeigt vier Zeilen `1/4 SPI_REQ_IO=` bis `4/4 …`.

### Aus- und Einschalten: `link.c: module_power_cycle()`

RF0 low, SPI aus, rund 0,6 s warten, SPI mit 8,9 kHz neu, Pins neu, rund 0,6 s warten, RE0 und RF0 high,
rund 0,75 s warten. Ausgelöst durch die 5-s-Frist oder den Konsolenbefehl `reset`.

## Mindestumfang einer Gegenstelle

Damit die Firmware bis zur Startseite kommt, muss das Modul:

1. nach RF0 = high Request low und dann high treiben,
2. auf `FF 03 25` einen Block 25 und auf `FF 01 00` eine Meldung liefern,
3. `01 11 21 00` melden, spätestens 5 s nach Ende von `system_boot()`,
4. die 30 CnE-Anfragen in Reihenfolge mit je einem Block 45 beantworten,
5. den Netzzustand mit Register 32 melden,
6. bei `FF 00 E2 00 00` mit `01 E2 01 00` das Abschalten freigeben (sonst schaltet der PIC nach 3 s selbst ab).
