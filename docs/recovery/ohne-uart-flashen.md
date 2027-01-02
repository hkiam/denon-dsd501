# DSD-501: Firmware ohne Öffnen aufs Gerät bringen (über das Netz)

**Ziel:** die eigene Firmware auf einen **unveränderten** DSD-501 spielen — ohne das Gerät zu öffnen, ohne zu
löten, ohne UART. Nur mit Netzwerkkabel, Terminal und Browser. UART wird damit zum reinen **Notfall- und
Recovery-Weg** ([`dsd501-flashen.md`](dsd501-flashen.md)).

> **Status: in Erprobung — noch nicht auf echtem Gerät abgeschlossen.** Der gesamte Ablauf ist im Emulator (Renode)
> bis an dessen Grenzen belegt, und jedes Einzelstück (Netzwerk-Shell, Bootloader-Trigger, Web-Updater,
> Container-Format) ist nachgebaut und geprüft. **Offen** ist der erste vollständige Durchlauf auf echter Hardware und
> der Vollbrand des geräteeigenen 2012er-Bootloaders (belegt sind dort Parsing und CRC-Freigabe; der komplette Brand
> ist bislang nur auf einem älteren Test-Bootloader byte-genau belegt — siehe [Technischer Hintergrund](#technischer-hintergrund-und-belege)).
> Geh die Schritte nur durch, wenn dir der Rückweg (Schritt 0, Regel 1) klar ist.

**Gilt für:** DSD-501 mit Original-Firmware und Original-PIC. **Nicht** für ZD1/ZD1L-Geräte und nicht für Geräte, auf
denen bereits unsere Firmware läuft.

---

## So funktioniert es (in einem Satz je Tür)

Das Gerät hat ab Werk drei „Türen“ ins Netzwerk, die hier nacheinander genutzt werden:

```mermaid
flowchart LR
    K["① Tastenkombi am Gerät<br/>NetLink + WPS, 7×"] --> S["② Netzwerk-Shell<br/>(sds, TCP-Port 10000,<br/>ohne Passwort)"]
    S -->|"6 Zeilen Text:<br/>Mailbox + Watchdog"| B["③ Bootloader BL2<br/>Web-Updater (Port 80,<br/>ohne Passwort)"]
    B -->|"Datei hochladen"| F["unsere Firmware läuft"]
    B -.->|"recovery.fw hochladen"| R["Original-Firmware<br/>(Recovery)"]
```

1. **Eine Tastenkombination** schaltet die ab Werk vorhandene Fernwartungs-Shell frei (Netzwerk-Port 10000).
2. **In der Shell** genügen sechs Zeilen, um das Gerät so neu zu starten, dass es danach im **Bootloader (BL2)** steht
   statt in der normalen Firmware.
3. **Der Bootloader** hat einen Web-Updater (Port 80, ohne Passwort): im Browser eine Datei hochladen, das Gerät
   schreibt sie selbst und startet mit unserer Firmware neu.

**Der Bootloader selbst wird dabei nie angefasst.** Kein Denon-Update enthält einen BL2-Teil; BL2 bleibt der
werksseitige, und über ihn ist das Gerät fast immer wiederherzustellen
([`boot-chain.md`](../module/boot-chain.md)).

---

## Teil 1 — Die Anleitung

### Das brauchst du

- [ ] DSD-501 mit Original-Firmware (Gerät, das noch nie geöffnet wurde)
- [ ] **Ethernet-Kabel** + freier LAN-Port am Router — wichtig: der Bootloader kann **nur kabelgebunden**, kein WLAN
- [ ] Computer im selben Netz (Mac/Linux/Windows) mit Terminal
- [ ] Zugang zum Router, um die IP-Adresse des Geräts zu finden
- [ ] Zwei Dateien auf dem Computer: `update.fw` (zum Installieren) und `recovery.fw` (als Rückweg) — siehe Schritt 0
- [ ] ca. 30 Minuten Zeit; das Schreiben selbst dauert wenige Minuten

### Sicherheitsregeln (vorher lesen!)

1. **`recovery.fw` bleibt bis zum allerletzten Schritt auf dem Computer.** Sie ist der Rückweg: Solange BL2 intakt ist
   — und dieses Verfahren fasst BL2 nie an — lässt sich das Gerät damit jederzeit auf Original-Firmware zurücksetzen.
2. **Während des Hochladens/Schreibens nie ausschalten.** Stromabwurf mitten im Brennen ist der einzige echte Bruch.
3. **Die sechs Trigger-Befehle (Schritt 4) erst eingeben, wenn `update.fw` und `recovery.fw` bereitliegen.**
4. **Nichts an `BLDb` oder `persparam wr` ändern.** Das sind dauerhafte Einstellungen; `BLDb` zwänge das Gerät bei
   jedem Start in den Bootloader, und der Rückweg davon ist ungeklärt.
5. **Bei Unsicherheit: anhalten.** Das Gerät darf lange im Bootloader stehen, solange Strom und Ethernet dranbleiben.

### Schritt 0 — Die zwei Firmware-Dateien vorbereiten (einmalig)

- **`update.fw`** — unsere Firmware im Denon-Container-Format: unser `.bcd` + der PIC-Anteil einer originalen
  Denon-Update-Datei.
- **`recovery.fw`** — die originale Denon-Update-Datei **unverändert** (setzt Original-Firmware + Original-PIC zurück).

Die originale Denon-Datei lädt man einmalig vom Denon-Server. Daraus wird `recovery.fw` (unverändert) und `update.fw`
(unser `.bcd` eingesetzt, Längen und Prüfsumme neu berechnet). Das genaue Baurezept steht in
[`vendor-update-format.md`](../module/vendor-update-format.md) und [`stock-reflash.md`](../module/stock-reflash.md).
Hast du die zwei Dateien bereits, überspringe diesen Schritt.

### Schritt 1 — Gerät vernetzen und IP finden

1. Ethernet-Kabel Gerät ↔ Router, Gerät einschalten, **ca. 2 Minuten warten**, bis es fertig gestartet ist.
2. IP-Adresse in der Clients-/DHCP-Liste des Routers suchen (Name etwa „Denon“, „DM870“, „BridgeCo“). **Aufschreiben.**

Gerät nicht im Router? → [Fehlerbehebung](#wenn-etwas-nicht-klappt), Zeile 1.

### Schritt 2 — Fernwartungs-Shell aktivieren (Port 10000)

1. Im Terminal verbinden:

   ```
   nc <GERÄTE-IP> 10000
   ```

   (Windows ohne `nc`: PuTTY → Connection type „Raw“ → Port 10000 → Open.)
2. **Einmal Enter drücken.**
   - Erscheint `sds://>` → **perfekt, weiter mit Schritt 3.**
   - Verbindung kommt zustande, bricht aber ab oder zeigt nichts → die Shell ist offen, aber nicht aktiviert. Dann die
     **Tastenkombi**:

     > **Halte „NetLink“ und „WPS“ gleichzeitig** (ca. 1–2 Sekunden) und **lass wieder los**. **Insgesamt 7-mal**,
     > jedes Mal kurz loslassen.
     >
     > Das Gerät muss eingeschaltet sein, nicht im Standby und nicht im WLAN-Sharing. Nach dem 7. Mal **leuchtet die
     > oberste Displayzeile auf** — das ist die Bestätigung.

     Danach erneut verbinden (`nc <IP> 10000`, Enter) → `sds://>` sollte erscheinen.
   - Immer noch keine Shell? Gerät kurz in Standby und wieder an (damit die Einstellung gespeichert wird), Kombi und
     Verbindung wiederholen.
   - **„Connection refused“** → ein anderes Tor ist verschlossen; diese Anleitung kann das nicht lösen →
     [Fehlerbehebung](#wenn-etwas-nicht-klappt), Zeile 2.

### Schritt 3 — Kurzer Check in der Shell

Nacheinander eingeben (jeweils Enter; beides sind **Lesebefehle, sie schreiben nichts**):

```
fburn listFlashAddr
netcfg
```

- `fburn listFlashAddr` muss zwei Zeilen mit Adressbereichen zeigen (z. B. `0  0x00000000  0x07ffffff`).
- `netcfg` zeigt die Netz-Einstellungen — die bekannte IP muss dastehen.

### Schritt 4 — Gerät in den Bootloader bringen (BL2)

**Voraussetzung: `update.fw` und `recovery.fw` liegen am Computer (Regel 3).**

In der Shell (`sds://>`) diese **sechs Zeilen nacheinander** (nach jeder Zeile Enter und warten, bis `sds://>` wieder
erscheint):

```
wr 0xB1005000 0xDEADBEEF
wr 0xB1005004 0
wr 0xB1005008 0x21524110
wr 0xFFFF0204 0x80000001
wr 0xFFFF0220 80000
wr 0xFFFF0200 0x80000001
```

Die ersten drei Zeilen schreiben ein Startermuster in den Speicher (die „Mailbox“), die letzten drei starten den
internen Watchdog mit einer Restzeit von 1 Millisekunde. **Nach der 6. Zeile startet das Gerät neu**, die Verbindung
bricht ab — das ist gewollt. **Ca. 30 Sekunden warten.**

> **Nicht am Stromstecker ziehen.** Ein Power-Cycle löscht die Mailbox; der Neustart muss ein Warm-Reset sein.

### Schritt 5 — Bootloader-Modus prüfen

Im Browser genau diese Adresse öffnen:

```
http://<GERÄTE-IP>/1000/bl_firmware_update.asp
```

- Es erscheint eine Upload-Maske (Feld „appFirmware“) → der Bootloader läuft, weiter mit Schritt 6.
- Keine Seite? IP im Router neu prüfen (der Bootloader holt sich eine DHCP-Adresse, meist dieselbe). Immer noch nichts
  → [Fehlerbehebung](#wenn-etwas-nicht-klappt), Zeile 3.
- Alternativer Test im Terminal: `200` heißt „Bootloader antwortet“.

  ```
  curl -s -o /dev/null -w "%{http_code}\n" http://<GERÄTE-IP>/1000/bl_firmware_update.asp
  ```

### Schritt 6 — Firmware hochladen

- **Empfohlen — über die Browser-Maske aus Schritt 5:** `update.fw` auswählen und absenden. Der Browser erledigt
  Hochladen, Bestätigung und Brennen selbst und zeigt den Fortschritt.
- **Ohne Browser (Terminal):**

  ```
  curl -F "appFirmware=@update.fw;type=application/octet-stream" \
       -F "appFirmware=Upload" \
       http://<GERÄTE-IP>/goform/formPostHandler
  ```

  Danach der Bestätigungsseite einmal folgen (die Adresse steht in der Antwort als „Location“):

  ```
  curl "http://<GERÄTE-IP>/1000/firmware_update/bl_confirm_download.asp"
  ```

- **Jetzt schreibt das Gerät. Nicht ausschalten!** Der Vorgang dauert wenige Minuten, die Anzeige darf dabei dunkel
  bleiben. **Die Benutzereinstellungen werden dabei zurückgesetzt** — das ist normal. Am Ende startet das Gerät neu.

### Schritt 7 — Prüfen, ob es geklappt hat

- 2–3 Minuten warten. Unsere Firmware sollte laufen: Das Gerät ist am Netz erreichbar (eventuell neue IP) und unsere
  Dienste antworten (je nach Build z. B. SSH).
- **Erst jetzt** darfst du `recovery.fw` archivieren oder löschen.
- Kommt nichts zurück? → [Fehlerbehebung](#wenn-etwas-nicht-klappt), Zeile 5 (Recovery).

### Wenn etwas nicht klappt

| # | Symptom | Wahrscheinliche Ursache | Was tun |
|---|---------|------------------------|---------|
| 1 | Gerät taucht im Router nicht auf | Netz/Kabel/DHCP | Kabel prüfen, Gerät neu starten, Router-Seite neu laden; notfalls statische IP |
| 2 | Port 10000: „Connection refused“ | Port-Tor (`TelnetShellEnable`) verschlossen | Diese Anleitung kann das nicht lösen. Letzte Linie: UART ([`dsd501-flashen.md`](dsd501-flashen.md)) |
| 3 | Nach Schritt 4: Bootloader-Seite antwortet nicht | Trigger hat nicht gegriffen | Gerät stromlos machen, 1 min warten, Schritte 2 + 4 wiederholen; dauerhaft → UART |
| 4 | Upload abgelehnt (`bl_bcd_error.asp`) | Container fehlerhaft / falsche Datei | Datei prüfen (Größe, Aufbau → `vendor-update-format.md`), erneut hochladen. Das Gerät wartet, es brickt nicht |
| 5 | Gerät bootet nach Upload nicht / altes Verhalten | neuer Teil unvollständig/falsch | **Recovery:** Schritt 4 wiederholen → `recovery.fw` hochladen (Schritt 6) → Gerät ist wieder original |
| 6 | Alles ok, aber unsere Dienste fehlen | Build unvollständig | Build prüfen (App/CnE/Ressourcen); ggf. Recovery und neu flashen |

**Recovery-Kurzfassung:** Solange das Gerät Strom und Kabel hat und BL2 intakt ist — und dieses Verfahren fasst BL2 nie
an — gilt immer: Trigger (Schritt 4) → `recovery.fw` hochladen (Schritt 6) → Original-Firmware.

---

## Technischer Hintergrund und Belege

Belegmarken: **[RE]** statische Analyse, **[EMU]** Renode-Emulator, **[HW]** echtes Gerät (meist Zeppelin/ZD1L aus
der gemeinsamen Plattformfamilie). Die hier genannten Dateien liegen im Repository.

### Boot-Kette und BL2 als Ziel
- BL1 (Block 0, verschlüsselt) startet die App; BL2 liegt als eigene, **nicht kryptografisch geschützte** Partition
  und überlebt jedes Update — **kein Update trägt einen BL2-Teil** ([`boot-chain.md`](../module/boot-chain.md)).
- BL2-Trigger: Mailbox `0xB1005000 = {0xDEADBEEF, mode, 0x21524110}` → BL1 „copies and clears“ und startet BL2; ein
  **Power-Cycle löscht die Mailbox**, deshalb Warm-Reset per Watchdog ([`boot-chain.md`](../module/boot-chain.md)). Die
  Original-App selbst schreibt dieselbe Mailbox, armt Timer 0 als Watchdog und resetet — derselbe Mechanismus wie hier.

### Mailbox- und Timer-Register
- Timer 0–2 bei `0xFFFF0200`: cfg set/clr `+0x200`/`+0x204`, Threshold `+0x220+4n`, **80 MHz**, **Bit 31 an Timer 0 =
  Reset bei Ablauf** ([`memory-map.md`](../module/memory-map.md)). Threshold `80000` ⇒ 1 ms. Der Linux-`reboot` nutzt
  dasselbe Register (Threshold 8 000 000 = 100 ms).

### Netzwerk-Shell (Port 10000)
- Werks-CnE hat `TelnetShellEnable = 1` (Port-Tor) — im Emulator unabhängig an zwei Einheiten bestätigt; die
  unauthentifizierte `sds://>`-Shell bietet `fburn`, `filetransfer`, `get`/`set`, `wr`/`rd`
  ([`front-panel-service.md`](../module/front-panel-service.md)).
- **Roh-NAND-Schreiben per `fburn` über telnet ist blockiert** (die „Are you sure?“-Bestätigung erreicht den Socket
  nicht) — deshalb der Umweg über den Bootloader-Web-Updater statt `fburn` direkt.

### Tastenkombi (PIC-Seite)
- **NetLink + WPS** gleichzeitig = Keycode `0x60`; beim 7. Halten schreibt der PIC `CommunicationSettings/Shell =
  TELNET`. Die oberste Displayzeile leuchtet als Bestätigung. Ein Hold = eine Episode (dazwischen loslassen), gesperrt
  in Standby/WLAN-Sharing. Rückweg: `set CommunicationSettings/Shell UART1` + Reboot
  ([`front-panel-service.md`](../module/front-panel-service.md), `mcu-pic/src/buttons.c`).

### Container-Format und Web-Updater
- Der Web-Updater (GoAhead, Port 80, ohne Passwort): `POST /goform/formPostHandler`, multipart mit zwei Feldern
  `appFirmware` (Datei + Textteil `Upload`), danach Bestätigungsseite ([`boot-chain.md`](../module/boot-chain.md)).
- Container = `.bcd` + PIC/MCU-Teil, abgesichert nur durch **CRC32 über bcd+MCU, ohne Signatur**; Blowfish optional,
  `EncryptionMandatory = 0` ⇒ Klartext wird angenommen; HWID wird gegen PersParam geprüft
  ([`vendor-update-format.md`](../module/vendor-update-format.md)).
- **Geräte-Bootloader (2012er) vs. Test-Bootloader (2010er):** Der DSD-501 hat den späteren 2012er-BL2, der den
  **Container verlangt** und eine nackte `.bcd` ablehnt. Auf ihm sind Parsing und CRC-Freigabe unseres Builds belegt;
  der **vollständige Brand bis 100 % ist auf ihm noch offen** und bislang nur auf dem älteren 2010er-Test-BL2
  byte-genau zur Referenz belegt. Deshalb `update.fw` immer in Container-Form, nie als nackte `.bcd`.

### Offene Punkte (echtgerätebezogen)
1. Erreichbarkeit von Port 10000/80 auf echtem Original-Gerät (trivial prüfbar mit `nc` bzw. Browser).
2. Reaktion des echten BL1 auf den Trigger (gleiche App-Familie wie Zeppelin [HW], aber am DSD-501 unbelegt).
3. `Shell = TELNET` live vs. erst nach Reboot (Power-Cycle-Fallback deckt beides ab).
4. Vollbrand des 2012er-BL2; exakte Container-Kopffelder; Versions-Gating des 2012er-BL2.

**Diese Anleitung ist erst vollständig belegt, wenn ein echter DSD-501 sie einmal durchlaufen hat.** Bis dahin bleibt
UART der abgesicherte Weg und zugleich das Netz der Recovery.
