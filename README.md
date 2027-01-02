# Denon Cocoon DSD-501 — neue Firmware

*New open firmware that revives the Denon Cocoon DSD-501 after its app and cloud services were shut down.
AirPlay, internet radio, Bluetooth (with a USB stick) and a web UI, without the vanished app. The speaker's own keys start
Bluetooth pairing and Wi-Fi setup (WPS). Everyday use needs no opening or soldering;
only the one-time initial flash needs the module's serial console. (Details in German below.)*

<p align="center">
  <img src="images/webui-desktop.png" width="520"
    alt="Die Weboberfläche des Projekts am Rechner: Lautsprecher mit Lautstärke, Wiedergabe, Sendern und Quellen">
  &nbsp;&nbsp;
  <img src="images/webui-phone.png" width="188"
    alt="Dieselbe Weboberfläche im Handyformat">
</p>

<!-- Ideal wäre hier ein selbst aufgenommenes Foto des Geräts: images/denon-cocoon.jpg, siehe images/README.md.
     Kein Produkt-/Pressefoto aus dem Netz verwenden (Urheberrecht). -->

> **Status:** Läuft auf dem echten Gerät und ist dort bestätigt — Start, AirPlay mit Ton, Internetradio (rund
> 7 h am Stück gehört), Bluetooth mit echtem USB-Stick, Koppeln per Taste, Lautstärke, Quellentaste, Display, SSH und
> Weboberfläche. Das OS ist seit dem 2026-12-29
> **dauerhaft in den NAND geflasht** (App-Partition, eingespielt über die serielle Konsole via BL2-TFTP) und startet
> von dort als Rescue-System, das im RAM läuft. Auch **System-Updates über das Netz mit Rückfall** sind seither am
> echten Gerät bestätigt (ein fehlerhaftes Update fällt automatisch auf die vorige Version zurück). **Neu** ist das
> WLAN per WPS-Taste, ebenfalls am Gerät bestätigt. Einzelheiten unten und in [`denon/README.md`](denon/README.md).

## Worum es geht

Der **Denon Cocoon DSD-501** (2013) war ein AirPlay-Lautsprecher, der ohne die Denon-App und deren
Cloud-Dienste eingerichtet und bedient wurde. Diese Dienste sind abgeschaltet, die App aus den Stores
verschwunden. Ohne sie fehlen dem Gerät zentrale Funktionen — einrichten, Quellen, Internetradio — und es
wäre heute nicht viel mehr als ein teurer **Briefbeschwerer**.

Dieses Projekt ersetzt die Firmware des Netzwerkmoduls durch eine eigene und **weckt das Gerät wieder auf**:
AirPlay, Internetradio, Bluetooth (USB-Stick) und eine Weboberfläche zum Einrichten und Bedienen — alles ohne
die verschwundene App. Im Alltag **ohne das Gerät zu öffnen und ohne zu löten**; nur der einmalige Erstflash braucht
die serielle Modul-Konsole.

## Was es kann (Stand heute)

- **AirPlay** von iPhone, iPad und Mac: Wiedergabe, Lautstärke in beide Richtungen, Titel und Interpret im
  Display (auch mit Umlauten). **Am Gerät mit Ton bestätigt.**
- **Internetradio** (MP3, AAC, AAC+; HTTP/HTTPS): suchen, hören, als Preset auf die Quellentaste legen (Plätze
  1–3). Suche über radio-browser.info. **Quellentaste, Ton, Display und rund 7 h Dauerbetrieb am Gerät bestätigt.**
- **Bluetooth** über einen USB-Stick (TP-Link UB500 / Realtek RTL8761BU) in der USB-Buchse: Der Cocoon wird zum
  Bluetooth-Lautsprecher. Gekoppelt wird mit der **NetLink-Taste** oder in der Weboberfläche; das Handy bleibt auch nach dem
  Ausschalten gekoppelt. **Koppeln, Ton (rund 55 min am Stück, ein kurzer Aussetzer) und Titel im Display am Gerät
  bestätigt.** *Offen: Lautstärke und Tasten vom Handy, Wiederverbinden, Standby.*
- **WLAN per WPS-Taste:** Taste am Lautsprecher drücken, WPS am Router starten, fertig; kein Kennwort eintippen, kein
  LAN-Kabel. **Am Gerät bestätigt: 9 s bis zum gespeicherten WLAN, nach 14 s hatte er seine Adresse;
  Anzeige im Display, Abbrechen und der Wechsel vom LAN-Kabel aufs WLAN.**
- **Weboberfläche** unter `http://GERÄT/` zum Einrichten (WLAN, Name, Passwort) und Bedienen; dazu **SSH** für
  Wartung. Ohne Lautsprecher ansehen: `cargo run -p denon-web --example demo`.
- **Updates über das Netz** mit automatischem Rückfall auf die vorige Version, falls eine neue nicht startet.
  **Einspielen und Rückfall am Gerät bestätigt.**
- **Datenpartition**: Einstellungen, WLAN, Kopplungen und SSH-Schlüssel überstehen Neustart und Flashen.

Was noch offen ist oder fehlt (u. a. Spotify Connect, einige Befehle nur im Emulator geprüft), steht ehrlich in
[`denon/README.md`](denon/README.md).

## Im Alltag

**Zum ersten Mal ins WLAN**, wenn die neue Firmware auf dem Gerät ist:

| Weg | So geht es |
|---|---|
| **WPS-Taste** | WPS am Lautsprecher kurz drücken, innerhalb von 2 Minuten WPS am Router starten. Der Lautsprecher merkt sich das WLAN. |
| **LAN-Kabel** | Lautsprecher an den Router stecken, `http://GERÄT/` öffnen, WLAN auswählen, Kabel abziehen. Geht immer, auch wenn der Router kein WPS hat. |

WPS braucht ein WLAN mit WPA2, und am Router muss es eingeschaltet sein; mit reinem WPA3 gibt es kein WPS. Das
Standardpasswort der Weboberfläche ist `denon`. Es ist öffentlich bekannt, also gleich ändern (Einstellungen, Sicherheit).

**Handy per Bluetooth koppeln:**
1. USB-Stick einstecken. Nach dem Einschalten ist er nach rund 45 Sekunden bereit.
2. **NetLink-Taste** kurz drücken. Koppeln ist jetzt 3 Minuten lang möglich, das Display zeigt „Bluetooth Pairing“.
3. Am Handy in den Bluetooth-Einstellungen den Lautsprecher auswählen. Einen Code braucht es nicht.

Ein zweites Handy lässt sich genauso koppeln, die Musik des ersten läuft dabei weiter *(bisher nur im Simulator geprüft)*.
Solange AirPlay, Spotify oder Snapcast spielen und im Standby ist Bluetooth nicht erreichbar.

**Tasten am Lautsprecher mit neuer Aufgabe:**

| Taste | Wirkung |
|---|---|
| **NetLink** kurz | Bluetooth koppeln, 3 Minuten lang |
| **WPS** kurz | WLAN per WPS einrichten, 2 Minuten lang; noch einmal drücken bricht ab |
| **Quelle** | wechselt auch auf die Radiosender 1 bis 3 |

## Wie es funktioniert

Der DSD-501 hat zwei Rechner: das **Netzwerkmodul** (BridgeCo/SMSC CX870-3B mit DM870-SoC, ARM926EJ-S — dieselbe
Familie wie im B&W Zeppelin Air) und einen **PIC24-Mikrocontroller**, der DSP, Endstufe, Display und Tasten führt.

Das Projekt ersetzt **nur die Firmware des Netzwerkmoduls** durch ein kleines Linux-Userspace in Rust. Der **PIC
behält seine Original-Firmware** und läuft unverändert weiter — das neue Modul spricht dafür genau die Sprache,
die der PIC-Code vorgibt. Das hält den Eingriff klein und reversibel: Die Original-Firmware lässt sich jederzeit
wieder einspielen.

Drei Stellen, an denen das nicht von selbst ging:
- **USB-Buchse:** Der Treiber im alten Linux-Kernel (2.6.24) kommt mit Bluetooth-Sticks nicht zurecht. Ein eigener
  Treiber für den MUSB-Controller ([`module/musb`](module/musb/)) übernimmt die Buchse, ohne den Kernel zu tauschen.
- **NetLink- und WPS-Taste:** Sie hängen am Netzwerkmodul, nicht am PIC. Das neue System liest sie direkt und meldet WPS
  dem PIC so, wie es die Original-Firmware tat; damit bleibt dessen WPS-Seite im Display nutzbar.
- **WLAN-Stack:** Er meldet dem System jetzt, welche Router WPS anbieten. Außerdem verbindet er sich nicht mehr von selbst
  mit offenen WLANs in der Nähe, wenn keines eingerichtet ist ([`module/wifi`](module/wifi/README.md)).
- **LAN-Kabel abziehen:** Der alte Kernel schickt weiter alles an den leeren Anschluss. Das System gibt dessen Adresse
  deshalb auf, sobald das WLAN steht.

Mehr dazu: [`DENON-PORT.md`](DENON-PORT.md) (Überblick der Änderungen), [`firmware/`](firmware/) (Vorgehen,
Hardware-Bringup, Dialekt-Entwurf, Belege) und [`docs/`](docs/) (Technik des Moduls, Protokoll, Recovery).

## Bauen und ausprobieren

- **Emulator (ohne Gerät):** beide Boards laufen in Renode. Siehe [`denon/EMULATOR.md`](denon/EMULATOR.md).
- **Image bauen:** [`denon/BUILD.md`](denon/BUILD.md) (nix in Docker).
- **Entwickeln ohne Flashen:** `denon/tools/dev.py` tauscht einzelne Programme im laufenden RAM-System über SSH
  aus; ein Neustart stellt den geflashten Stand wieder her. Siehe [`denon/README.md`](denon/README.md).
- **Host-Tests:** `cargo test -p denon-linkd -p zd1-link -p zd1-spi`.

### Images untersuchen und bauen

`tools/zeppelin image` ist **ein Einstiegspunkt für alle Image-Formate** des Moduls: es erkennt das Format am Magic und
bietet `detect` / `info` / `check` / `extract` / `create`. Kernformate (`.bcd`, NAND, ECC, CnE, Resources) laufen über die
vorhandenen Werkzeuge; selbst implementiert sind das Netz-Update-Paket `dsd501-update.bin`, die **komplette
Web-Update-Datei** (`.fw`-Container, das was der Web-Updater lädt), das `host`/PIC-Image und die Denon-PIC-App. `image
list` zeigt alle Formate und Verben.

```sh
python3 tools/zeppelin image detect  datei.bin                 # welches Format ist das?
python3 tools/zeppelin image info    dsd501-update.bin         # Kopf/Felder (automatisch erkannt)
python3 tools/zeppelin image check   denon-dsd501-stock.bcd    # Prüfsummen/Längen prüfen (Exit 0 = ok)
python3 tools/zeppelin image extract  denon-dsd501-stock.bcd out/   # Sektionen entpacken
python3 tools/zeppelin image info    501app_conv.bin           # Original-Denon-PIC-Firmware (V508/V510, CONFIG)

# die komplette Web-Update-Datei (.fw) zerlegen und byte-identisch wieder bauen:
python3 tools/zeppelin image info    firmware.fw               # Version, .bcd-/MCU-Länge, CRC
python3 tools/zeppelin image extract firmware.fw out/          # -> out/image.bcd + out/mcu.bin
python3 tools/zeppelin image create container \
    --bcd out/image.bcd --mcu out/mcu.bin --release 2.04.35 -o neu.fw

# ein Netz-Update-Paket bauen (baut byte-identisch zum Build-Ausgang):
python3 tools/zeppelin image create update \
    --system system.cpio.gz --version "$(git rev-parse --short HEAD)" \
    --kernel blobs/nokia-hd1/kernel.bin -o dsd501-update.bin
```

Die **komplette Web-Update-Datei** ist ein 32-Byte-Kopf + `.bcd` (das Modul-Image) + MCU/PIC-Teil + Zeilenumbruch; das
Layout ist an einer echten `.fw` byte-für-byte verifiziert (`extract`→`create` liefert dieselbe Datei). Auch die
**originale Denon-PIC-Firmware** (`501app_conv` von firmware2.denon.jp) kennt das Tool: `info`/`check` (V508/V510,
CONFIG-Register), `extract` nach Intel-HEX für ICSP und `create` aus Intel-HEX (byte-identisch nachgebaut, dasselbe
Format wie `mcu-pic/tools/mkconv.py`). Nur das **verschlüsselte** `host`-Image ist mangels Sample aus dem
Reverse-Engineering rekonstruiert (`[RECONSTRUCTED]`); Einzelheiten in
[`docs/module/vendor-update-format.md`](docs/module/vendor-update-format.md).

### Hinweis zu den Hersteller-Blobs

Dieses Repo ist **für die Veröffentlichung vorbereitet**. Der **Quellcode** baut; ein **vollständiges Image**
braucht zusätzlich Hersteller-Binaries, die hier **nicht enthalten** sind: Nokias HD-1-Linux (Kernel, Treiber,
WLAN-Firmware), B&Ws DM870-Preloader und Werks-CnE sowie der **gerätespezifische Denon-Stage-1**. **Woher** sie
stammen — teils aus dem **eigenen** Gerät, teils von archive.org bzw. B&Ws Recovery-Zip — steht in
[`blobs/README.md`](blobs/README.md) und [`denon/blobs/README.md`](denon/blobs/README.md); erst mit ihnen baut
das vollständige Image. (Die Realtek-Bluetooth-Firmware unter `blobs/realtek/` ist frei verteilbar und liegt bei.)

## Aufs Gerät bringen (flashen)

Das Grundsystem wird **einmalig** in die App-Partition des Moduls geflasht — über die **serielle Konsole** des Moduls
und das **TFTP-Menü von BL2** (nicht über den Web-Updater, der nimmt unsere `.bcd` nicht an). Danach laufen Benutzung
und spätere System-Updates **über das Netz**, ganz ohne Konsole.

> **Der einmalige Erstflash braucht Zugang zur UART-Modul-Konsole** (3,3 V TTL, 115200) — dafür muss das Gerät geöffnet
> werden. Das „ohne Öffnen, ohne Löten" weiter oben gilt für die **Benutzung** und die **Netz-Updates danach**.

<p align="center">
  <a href="images/uart-konsole.jpg"><img src="images/uart-konsole.jpg" width="760"
    alt="Hauptplatine des DSD-501 von unten: Lötstellen für GND, TXD und RXD an der Stiftleiste und Anschluss am USB-Wandler"></a>
</p>

| Kabel im Bild | Signal am Gerät | an den USB-TTL-Wandler |
|---|---|---|
| Schwarz | GND | GND |
| Braun | TXD (kommt vom Board) | RXD |
| Weiß | RXD (geht ins Board) | TXD |

Dieselbe Konsole ist auch der **Notzugang**, wenn das Gerät nicht mehr ins Netz kommt. Worauf beim Anschließen zu
achten ist: [UART-Konsole anschließen](docs/recovery/dsd501-flashen.md#uart-konsole-anschließen).

**Du brauchst:**
- einen **UART-Adapter (3,3 V TTL)** an der Modul-Konsole, Terminal 115200 8N1; das Gerät am **LAN**;
- das gebaute **`denon_os.bcd`** ([`denon/BUILD.md`](denon/BUILD.md)) — **nur diese Datei** flashen (nicht `os.bcd` /
  `os-debug.bcd` / `os-zd1l.bcd`, die tragen die Zeppelin-Konfiguration);
- einen gesicherten **Rückweg**: deine Original-`.bcd` und ein NAND-Backup. **Ohne Rückweg nicht flashen.**

**Kurzablauf** — alle Prüfungen, Gefahren-Tasten und der Weg zurück stehen ausführlich in
**[`docs/recovery/dsd501-flashen.md`](docs/recovery/dsd501-flashen.md)**:
1. Neu starten, im Boot-Fenster wiederholt `0x02` senden → **BL1-Menü** → `4` (Start BL2) → **BL2-Menü**; die IP steht
   auf der Konsole.
2. In BL2 `e` (Download Image Only, TFTP), auf `eErrorCode 0` warten, dann vom Rechner:
   `python3 denon/tools/tftp_put.py <IP> denon_os.bcd`.
3. Auf **„download with TFTP was successful"** warten → `5` (nur bei „Application: CRC ok") → `4` (starten).

⚠️ **Nie** BL1-Menü `6` oder BL2-Menü `6/7/8/9/a/f` wählen, und **den Strom während des Flashens nicht trennen.** Geht
etwas schief, bringt dich das BL1-Menü (`0x02` → `4`) zurück ins BL2-Menü — zum erneuten Einspielen oder um deine
Original-`.bcd` zurückzuschreiben.

### In Erprobung: ohne Öffnen, ohne Löten, ohne UART (über das Netz)

Der Erstflash oben braucht einmal die Modul-Konsole. Das **Ziel** ist ein Weg **ganz ohne Öffnen**: die eigene Firmware
über das vorhandene Netzwerk auf einen **unveränderten** Denon spielen, so wie der Hersteller seine Updates vorsah.
Sobald dieser Weg am echten Gerät belegt ist, wird er der **Hauptweg** — und UART nur noch der **Notfall- und
Recovery-Zugang**.

Der vollständige Ablauf ist inzwischen als **Schritt-für-Schritt-Anleitung** ausgearbeitet:
**[`docs/recovery/ohne-uart-flashen.md`](docs/recovery/ohne-uart-flashen.md)**. Er nutzt drei ab Werk vorhandene
„Türen“ nacheinander:

1. Eine **Tastenkombi** (NetLink + WPS, 7×) schaltet die ab Werk vorhandene **Netzwerk-Shell** frei (TCP-Port 10000,
   ohne Passwort).
2. In der Shell bringen **sechs Zeilen** (Mailbox + Watchdog) das Gerät in den **Bootloader BL2**.
3. Dessen **Web-Updater** (Port 80, ohne Passwort) nimmt die Firmware-Datei an und brennt sie selbst.

Der **Bootloader wird dabei nie angefasst** — kein Denon-Update enthält einen BL2-Teil. Deshalb bleibt das Gerät über
denselben Web-Updater mit der Original-Datei jederzeit wiederherstellbar.

**Stand: weitgehend verstanden, nachgebaut und im Emulator belegt — der erste vollständige Durchlauf auf echtem Gerät
steht noch aus.** Das Hersteller-Update ist ein `.fw`-Container aus Modul-`.bcd` + PIC-Teil, abgesichert nur mit CRC32,
**ohne Signatur** — eigene Images sind also einspielbar; der Container lässt sich **byte-identisch** zu einer echten
`.fw` bauen, und der NAND-Einbau ist **byte-genau gegen einen echten BL2-Brand** geprüft. Die **Netzwerk-Shell** ist
im Emulator unauthentifiziert erreichbar, der **Mailbox-Trigger** in den Bootloader wirkt, und die **PIC-Übertragung**
ist in beiden Hälften rekonstruiert. **Offen** bleibt die letzte Meile am echten Gerät: dass der geräteeigene
2012er-Bootloader unseren Container bis 100 % brennt (belegt sind dort Parsing und CRC-Freigabe; der Vollbrand ist
bislang nur auf einem älteren Test-Bootloader byte-genau belegt), und der Gegencheck der offenen Netzwerk-Ports.

Belege und Technik je Baustein: [`docs/recovery/ohne-uart-flashen.md`](docs/recovery/ohne-uart-flashen.md) (Anleitung +
Hintergrund), [`docs/module/front-panel-service.md`](docs/module/front-panel-service.md) (Netzwerk-Shell),
[`docs/module/stock-reflash.md`](docs/module/stock-reflash.md) (Gesamtbild),
[`docs/module/pic-update.md`](docs/module/pic-update.md) (PIC-Kommunikation) und
[`docs/module/vendor-update-format.md`](docs/module/vendor-update-format.md) (Container-Format).

## Die eigene PIC-Firmware (`mcu-pic/`) — derzeit nicht benötigt

Unter [`mcu-pic/`](mcu-pic/) liegt die **PIC24-Firmware als lesbarer C-Code**, nachgebaut aus Denons Version V510. In Einzeltests
und im Simulator des ganzen Geräts verhält sie sich wie das Original; auf einem echten Gerät lief sie noch nie. Das Projekt
braucht sie derzeit nicht, denn der Original-PIC bleibt im Gerät. Sie dient als Nachschlagewerk für das Protokoll zwischen PIC und
Modul und als Grundlage, falls der PIC einmal mehr können soll. Flashen geht nur über ICSP und erst nach einer Sicherung des
Bootloaders ([`flashen.md`](mcu-pic/docs/flashen.md)). Denons Original-Firmware ist nicht enthalten.

## Struktur

| Verzeichnis | Inhalt |
|---|---|
| `module/` | Firmware des Netzwerkmoduls: Linux-Userspace (Rust, `module/os/apps/*`), Boot-Stub, Codecs, WLAN |
| `denon/` | Denon-Spezifisches: Bau, Emulator, Werkzeuge, Stand (`denon/README.md`) |
| `firmware/` | Vorgehen und Erkenntnisse: Machbarkeit, Hardware-Bringup, PIC-Dialekt, Weboberfläche, Radio |
| `docs/` | Technik: Modul, Protokoll, Hardware, Recovery, Entscheidungen |
| `mcu-pic/` | Eigener PIC24-Firmware-Nachbau (derzeit ungenutzt, siehe oben) |
| `protocol/`, `emu/`, `nix/` | Gemeinsame Basis aus dem Ursprungsprojekt (s. u.): Protokoll, Emulator, Bau |
| `blobs/` | Platz für Hersteller-Binaries (nicht enthalten, s. o.) + mitgelieferte Realtek-BT-Firmware |

## Ursprung und Lizenz

Dieses Projekt begann als Abwandlung von **[zd1](https://github.com/pawlowskialex/zd1)** von Alex Pawlowski — der
neuen Firmware für den B&W Zeppelin Air, der dieselbe Modul-SoC-Familie nutzt. zd1 lieferte die Grundidee und die
gemeinsame Basis (Modul-Userspace, Protokoll, Emulator). Der Denon-Teil ist von Grund auf an dieses Gerät und
seinen PIC-Dialekt angepasst. **Dank an zd1 als Ursprung dieser Idee.**

Der Code steht unter der **MIT-Lizenz** (siehe [`LICENSE`](LICENSE)). Fremdbestandteile und ihre Lizenzen sind in
[`NOTICE.md`](NOTICE.md) aufgeführt; nicht enthaltene Hersteller-Binaries siehe oben.

Nicht verbunden mit Denon, Bowers & Wilkins oder Apple.
