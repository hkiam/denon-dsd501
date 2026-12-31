# Nachbau und Original vergleichen

Verhält sich der Nachbau wie Denons Firmware? Fünf Tests prüfen das, jeder findet andere Fehler. Alle laufen am Rechner, keiner
braucht das Gerät.

| Test | Frage | Ergebnis |
|---|---|---|
| Einzeltest | Rechnet jede Funktion für sich gleich? | 300 von 300 gleich, 95 % der Befehle durchlaufen |
| Integrationstest | Stimmen die Übergaben zwischen Funktionen? | 290 von 290 gleich |
| Gezielter Test | Verarbeiten Empfänger und XML-Auswerter auch kaputte Daten gleich? | 5 Funktionen, je 5000 Eingaben gleich |
| Doppellauf | Verhält sich das ganze Gerät gleich, auch im Zeitverhalten? | 846 von 848 Läufen gleich, 2 [geklärt](#die-zwei-ungleichen-läufe) |
| Kopplung | Versteht Denons Modul-Software den Nachbau? | 3 Abläufe ohne ungeklärte Abweichung |

„Gleich“ heißt: samt den [Fehlern des Originals](fehler.md).

## Aufrufen

| Befehl | Test | Dauer |
|---|---|---|
| `tools/build.sh test [-n N] [funktion …]` | Einzeltest | einige Minuten |
| `tools/build.sh deep [-n N] [funktion …]` | Integrationstest | einige Minuten |
| `tools/build.sh gezielt [-n N] [funktion …]` | gezielter Test | 1 Minute |
| `tools/build.sh lauf [-s N] [-v] [szenario …]` | Doppellauf | 20 Minuten |
| `tools/kopplung/kopplung.py --modul ORDNER grund menues dienste` | Kopplung, siehe [unten](#kopplung) | 15 Minuten |

Dazu kommen Werkzeuge, die die Tests selbst verbessern oder prüfen:

| Befehl | Zweck |
|---|---|
| `tools/build.sh suche [-m MIN]` | neue Abläufe für den Doppellauf suchen |
| `tools/decomp/luecken.py original/501app_conv_div0002.bin build/work/raw.dis config/symbols.csv` | nicht durchlaufenen Code auflisten, samt der Bedingung davor |
| `tools/build.sh laufprobe -n 250 --nach` | absichtlich Fehler einbauen, zählen, wie viele der Doppellauf findet, und die übersehenen den anderen Tests vorlegen (40 Minuten) |

## Einzel-, Integrations- und gezielter Test

Beide Fassungen laufen mit gleichem Startzustand in einem PIC24-Emulator (`emu.py`). Verglichen werden Registerzugriffe, Aufrufe,
Speicher und Rückgabewert. Im Einzeltest sind Unterfunktionen ersetzt, im Integrationstest laufen sie mit. Der gezielte Test baut
sinnvolle und beschädigte Pakete und XML-Texte, auf die zufällige Eingaben nicht kämen. Der Emulator selbst ist gegen Microchips
`sim30` geprüft (`simtest.py`).

## Doppellauf

Beide Firmwares starten ab Reset in einem taktgenauen Modell des Geräts (`geraet.c`) mit Modul, DSP, Verstärker, Touch, Uhr, Flash,
Anzeige, Fernbedienung, Update-Server und echten Interrupts. Verglichen werden alle Ausgaben und nach jedem Schritt der gesamte
Variablenspeicher und die Einstellregister.

**Fehler oder nur Takt?** Der Nachbau braucht für manches etwas mehr oder weniger Takte. Weicht ein Lauf ab, läuft deshalb das Original
noch einmal mit leicht verändertem Tempo oder um Millisekunden verschobenen Eingaben. Zeigt es dabei dasselbe Verhalten, gilt die
Abweichung als Taktfrage und wird so ausgewiesen; das betrifft 52 Läufe. Stürzen beide auf dieselbe Art ab, zählt das als gleich.

**Woher die Abläufe kommen:**

| Datei | Inhalt |
|---|---|
| `szenarien.py` | von Hand geschrieben: Start, Tasten, Menüs, Standby, Update, Störungen |
| `funde.json` | von `suche.py` gefunden. Die Suche bedient das simulierte Gerät zufällig weiter und behält, was neuen Code erreicht |
| `eingriffe.json`, `eingriff_h_…` | setzen zusätzlich Variablen, in beiden Fassungen gleich, um sonst unerreichbaren Code zu durchlaufen |

**Update:** Der Nachbau empfängt Denons komplettes Abbild (604 Pakete) byte-genau, setzt den Boot-Merker und springt in den Bootloader.
Geprüft sind auch falsche Prüfsummen, abgeschnittene, doppelte und verlorene Pakete sowie Absagen des Servers.

### Die zwei ungleichen Läufe

Beide hängen vom Augenblick ab, nicht von der Logik:

- `eingriff_044`: Das Echo getippter Zeichen kommt aus einem Interrupt und fällt mitten in andere Konsolentexte.
- `fund_222`: Der Lauf endet je nach Millisekunde vor oder nach dem Sprung in den Bootloader. Bei je 60 Zeitverschiebungen kommt in beiden
  Fassungen beides vor, der häufigere Fall im Original 49-mal, im Nachbau 52-mal.

### Welcher Code nicht erreicht wird

Gezählt sind die 48 176 Befehle, zu denen überhaupt ein Weg führt, also ohne 45 Funktionen, die niemand aufruft.

| | durchlaufen |
|---|---|
| Doppellauf mit echten Eingaben | 94,9 % |
| dazu gesetzte Variablen | 96,7 % |
| dazu der Einzeltest | 99,7 % |

Mit echten Eingaben ist damit praktisch Schluss: 46 000 weitere Zufallsversuche fanden fast nichts Neues. Der Rest ist meist schon im
Original tot:

| Teil | Warum unerreichbar |
|---|---|
| Schlafmodus: `enter_sleep_mode()`, `set_device_on()` | sein Zähler läuft nur, wenn der Schlafmodus schon aktiv ist |
| Prüfseite in `button_push()`, Quellen 80 und 81 | `g8_372b` setzt nur `menu_audyssey_test()`, das niemand aufruft |
| Tastencodes 9D und 6C (JBConnect) | liefert nur `button_ext_hold()`, das niemand aufruft |
| `usb_autoplay_start()`, Zeitgrenze für Update-Pakete | der Zähler wird nie aufgezogen |
| Ersatzzeichen in `reg_write()`, `cne_write()` u. a. | alle Aufrufer übergeben feste Werte ohne 27 und FF |
| einzelne Sprünge in Fallunterscheidungen | Rest des Compilers für Werte, die es nicht gibt |

## Kopplung

Im Doppellauf spielt unser eigenes Skript das Modul. Ein Missverständnis im Protokoll fiele dort nicht auf. Die Kopplung ersetzt das
Skript durch **Denons echte Modul-Firmware**, die in Renode läuft ([emu/](../../emu/README.md)). Der simulierte PIC hängt über SPI,
Request- und Reset-Leitung daran, einmal mit dem Original und einmal mit dem Nachbau.

| Ablauf | Inhalt |
|---|---|
| `grund` | Start, Tasten, Quellen, Fernbedienung, Standby |
| `menues` | alle Menüpunkte öffnen, blättern, auswählen |
| `dienste` | Konsole, AUX-Stecker, Neustart des Moduls |

Nötig sind ein vorheriger `tools/build.sh`, das Docker-Image `renode-denon:1.17.0` ([bauen](../../denon/EMULATOR.md)) und in
`ORDNER` ein NAND-Auszug eines Geräts. **Er enthält Gerätedaten.** Er und alle Protokolle gehören nicht ins
Repo; `emu/run/` ist deshalb von Git ausgenommen.

Was die Modul-Software dabei von sich aus sendet, steht in [register.md](register.md#was-die-echte-modul-software-sendet).

## Finden die Tests überhaupt Fehler?

Gemessen mit absichtlich eingebauten Fehlern:

| Test | gefunden | Werkzeug |
|---|---|---|
| Einzeltest | 95 % von 823 | `gegenprobe.py` |
| Gezielter Test | 1553 von 1686; der Rest ändert nach Durchsicht nichts | `gezielt.py --probe` |
| Doppellauf | 171 von 250; 13 liegen in nicht erreichtem Code | `laufprobe.py` |

**Was ist mit den 66 Fehlern, die der Doppellauf übersieht?** Die meisten wirken nur bei bestimmten Texten, Werten oder Störungen, die
in den vier Abläufen je Fehler nicht vorkamen. Alle 66 wurden nachgeprüft:

| | Anzahl |
|---|---|
| findet der Einzeltest | 55 |
| finden weitere Abläufe des Doppellaufs | 2 |
| ändern nichts, zum Beispiel das Löschen eines Felds, das schon leer ist | 5 |
| findet kein Test; die Stelle stimmt laut Codevergleich mit dem Original überein | 4 |

Der Einzeltest lief dabei gründlicher als üblich (1500 statt 200 Läufe, dreifache Suchzeit); der unveränderte Nachbau bestand
dieselben Einstellungen ohne Fehlalarm. Die letzten vier betreffen eine Wartegrenze bei gestörtem I2C-Bus, ein ungültiges Zeichen in
der Uhrzeit und zwei Wörter beim Löschen von Textpuffern. Der Doppellauf ergänzt den Einzeltest also, ersetzt ihn aber nicht.

> **Vorsicht beim Lockern der Vergleichsregeln.** Eine zu großzügige Regel ließ zeitweise fast alles durch, auch eine falsche
> Registernummer, und meldete trotzdem „alles gleich“. Aufgefallen ist das nur durch `laufprobe`. Nach jeder Änderung an `job()` oder
> `vergleiche()` in `doppellauf.py` neu messen.

## Was die Tests nicht zeigen

- **Das echte Gerät.** DSP, Verstärker, Touch und Uhr sind nach Datenblatt und PIC-Code nachgebildet. Was wir dort falsch verstanden
  haben, fällt nicht auf. Elektrische Eigenschaften fehlen ganz.
- **Folgen des anderen Takts.** Der Nachbau braucht für manche Funktionen mehr oder weniger Takte als das Original. Im Simulator
  erklärt das die [zwei ungleichen Läufe](#die-zwei-ungleichen-läufe); an echten Bausteinen und im Dauerbetrieb ist es nicht erprobt.
- **Eine unabhängige Sicht.** Nachbau, Simulator und Tests sind gemeinsam entstanden. Ein Denkfehler kann deshalb in allen dreien
  stecken. Unabhängig sind nur Denons PIC-Code und Denons Modul-Firmware in der Kopplung.
- **Den Bootloader.** Sein Inhalt ist unbekannt; die Tests enden mit dem Sprung hinein.
- **In der Kopplung:** Internet, WLAN, iPod, AirPlay und die Tasten NetLink und WPS, die am Modul hängen. Das Update schickt weiterhin
  unser eigener Server.
