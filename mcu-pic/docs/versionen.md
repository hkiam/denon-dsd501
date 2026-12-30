# Die Original-Versionen V508 und V510

Denons Update-Server liefert zwei Fassungen der PIC-Firmware, unterschieden nur durch eine „division“. Der Nachbau folgt **V510**.

| | V508 | V510 |
|---|---|---|
| Datei | `501app_conv_div0001.bin` | `501app_conv_div0002.bin` |
| Startmeldung auf UART1 | `V508 DSD500` | `V510 DSD500` |
| SHA-1 | `face433932b45ce10608896cbadb99774cbfdbbf` | `a9ca94aac3a0dcc81e6e0c2f9acc33c5df3e5f92` |

Welche im Gerät steckt, zeigt die Startmeldung oder ein ICSP-Auszug (`tools/check_dump.py`). Der PIC schreibt seine Nummer auch
in die Einstellung `SystemHost/HostVersion` des Moduls.

## Was Denon geändert hat

| Stelle | V508 | V510 |
|---|---|---|
| DLNA will übernehmen, AirPlay oder iPod ist aktiv | abgelehnt | im Standby trotzdem erlaubt |
| DLNA im Standby | weckt nur, wenn die Quelle weder AirPlay noch iPod ist | weckt immer |
| AirPlay im Standby | erst Quelle wechseln, dann aufwecken | erst aufwecken, dann wechseln |
| iPod im Standby | weckt nicht | weckt |
| Einschlafen bei AirPlay | Quelle bleibt | wechselt auf iPod und gibt die Übernahme ab |
| Einschlafen bei DLNA | Quelle bleibt, 1 s später Stopp | zusätzlich Wechsel auf iPod |
| Streamtyp AirPlay gemeldet (Register 51 = 2A) | – | löst zweimal „Play“ aus (V23 in [fehler.md](fehler.md)) |
| Testausgabe `123/r/n` auf der Konsole | vorhanden | entfernt |

Alles andere ist gleich: die übrigen der 346 Funktionen, RAM-Adressen, Texte, Verstärker- und DSP-Tabellen, Config-Words.
Verglichen wurde Befehl für Befehl. Die Programmadressen haben sich verschoben, Texte und Tabellen ab E60C liegen um 8 Bytes tiefer.

Verschiedene Hardware steckt *(wahrscheinlich)* nicht dahinter. Region und Farbe erkennt die Firmware beim Start selbst an RB3 bis
RB5, in beiden Fassungen gleich. Alle Änderungen sehen nach Fehlerbehebungen aus.
