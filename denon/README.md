# Denon DSD-501 — Stand des Ports

## Fertig und geprüft
- `denon-linkd` spricht die aus der PIC-Firmware (501app) gelesene Sprache: ready, 30 Konfigurationsabfragen,
  AirPlay-Sitzung, Lautstärke in beide Richtungen, Tasten, Uhrzeit, Netzstatus, Ausschalten. Host-Tests: 20.
- Image baut (`os-image-denon`); beide Payloads bestehen im Emulator.
- `mkbcd_denon.py --selftest` baut die Stock-`.bcd` des Geräts byteidentisch nach.

### Gegenprobe mit der Original-Firmware (`tools/stock_play.py`)
Die Original-App läuft im Emulator gegen dasselbe PIC-Modell wie unser System. Damit ist die Lesart des PIC-Codes nicht
mehr nur mit sich selbst geprüft. Bestätigt sind:
- ready und die 30 Antworten in unserer Reihenfolge; die Werkswerte waren die von `denon-linkd` (bis auf den
  Gerätenamen; seit dem Abgleich mit der PIC-Doku sind Sprache, Land, Zeitzone und „eingerichtet“ auf Deutschland gestellt)
- die AirPlay-Sitzung auf 0x40: 0, dann 3
- die Lautstärke `03 03 01 ATT` mit ATT = -8 · dB, stumm = 255
- der Rückweg: Die App startet auch so, wie BL2 sie nach dem Einspielen der Stock-`.bcd` hinterlässt

Nicht zu sehen war 0x51, weil im Emulator aus der Original-App kein Ton kommt. In ihrem Code gibt es dafür genau eine
Sendestelle (Typ + 0x20). Das Original fragt außerdem vor jeder Lautstärke erneut (Code 0), sendet am Ende Code 6 und
begleitet Start und Ende mit 0xE3; der PIC wertet das bei AirPlay nicht aus, wir lassen es weg.

### Was am Denon anders ist als am Zeppelin
| | Denon | Zeppelin | Beleg |
|---|---|---|---|
| Ton zum DSP (AV-Port 2) | I2S, MCLK 256 fs | linksbündig, MCLK 512 fs | CnE, Register der Original-App, Moduldatenblatt |
| WLAN-Antenne | beide (`diversity=0`) | zweiter Anschluss (`2`) | CnE `WlanCfg/antenna` 22 statt 10 |
| Request-Leitung (GPIO 6) in Ruhe | aktiv Low | Pull-down der Platine | Original-App treibt beide Pegel; PIC wartet auf Low [0xfed2] |
| GPIO 8, 10, 11 | losgelassen | vom Nokia-Kernel getrieben | Original-App treibt sie nie |

Den Ton stellt `module/os/assemble.py` (`denon_av`) im Nokia-Modul `av-device.ko` um. `emu_boot.py` prüft das bei jedem
Lauf. Bis zum 2026-12-28 gebaute Images hatten das Zeppelin-Format: Sie hätten den Ton verzerrt ausgegeben.

### Weitere Gegenproben im Emulator (Stock)
Zwei lötfreie Wege aufs unveränderte Gerät, im selben Stock-Emulator geprüft (Details und Belege:
[`../docs/module/front-panel-service.md`](../docs/module/front-panel-service.md),
[`../docs/module/pic-update.md`](../docs/module/pic-update.md)):
- **Netzwerk-Shell** (`tools/telnet_probe_emu.py`): mit der Werks-CnE (`TelnetShellEnable=1`) öffnet die Stock-App eine
  **unauthentifizierte `sds://>`-Shell auf TCP 10000** mit `fburn`/`fu`/`filetransfer`/`get`/`set` — `[EMU]`. Der Port
  ist durch `TelnetShellEnable` freigegeben, nicht durch die PIC-Tastenkombi. Offen nur der Gegencheck am Gerät
  (`nc GERÄT 10000`).
- **PIC-Firmware-Update** (`tools/pic_flash_emu.py`): der 0x9F/UART-Transfer läuft end-to-end über echte Renode-UART/SPI,
  byte-genau zum Offline-Modell (`emu/tools/pic_update_sim.py`).

## Entwickeln ohne Flashen (`tools/dev.py`)
Unser OS läuft vollständig im RAM. Einzelne Programme lassen sich deshalb im laufenden Betrieb austauschen; ein Neustart
stellt den geflashten Stand wieder her. Bauen dauert rund 45 s, Laden wenige Sekunden:

    denon/tools/dev.py IP build
    denon/tools/dev.py IP push airplay    # auch: spotify, snapcast, web, bluetooth, radio, linkd
    denon/tools/dev.py IP undo airplay

`dev.py` arbeitet über SSH. Was einen Neustart
überstehen soll, kommt als Update auf das Gerät (nächster Abschnitt), gesammelt, nicht für jeden Schritt.

## Updates über das Netz
Das über die serielle Konsole geflashte System in der App-Partition ist das **Grundsystem**
(einspielen: [`docs/recovery/dsd501-flashen.md`](../docs/recovery/dsd501-flashen.md)): Es bleibt unverändert und
startet immer zuerst. Neue Versionen kommen in `mtd1` und `mtd2` (je 32 MB, „Slot a" und „b"); das Grundsystem wechselt
beim Start hinein. Der PIC kennt keine Slots, deshalb entscheidet `init` (`module/os/apps/zd1-slot/src/plan.rs`).

- **Einspielen:** Weboberfläche, System, Update, Datei `dsd501-update.bin`. Oder `denon/tools/dev.py IP update DATEI`.
- **Probelauf:** Eine neue Version startet einmal. Sie bleibt, wenn 15 s lang alles zugleich steht: PIC angemeldet,
  Weboberfläche und SSH antworten, Adresse im Netz. Sonst startet nach 4 Minuten die vorige; stürzt sie ab, sofort.
- **Von Hand ins Grundsystem:** Weboberfläche, oder den Netzstecker viermal ziehen und einstecken und dazwischen jeweils
  30 s warten. Drei Starts ohne Bestätigung, dann startet einmal das Grundsystem.
- **Flashen gewinnt:** Nach dem Flashen eines anderen Images startet dieses, die Slots gelten als leer.
- **Nachsehen:** `zd1-slot plan`, Protokoll „Prüfung nach dem Start"; Stand in `/data/zd1/boot`.
- **Grenzen:** Kernel und Grundsystem ändert ein Update nicht, dafür bleibt die serielle Konsole nötig. Die Datei ist
  gegen Beschädigung geschützt, nicht signiert: Wer das Passwort hat, kann einspielen. Ohne eingerichtete Datenpartition
  geht es nicht.

Geprüft im Emulator, mit absichtlich kaputten Versionen und gezogenem Stecker (`denon/tools/emu_update.py`), und am Gerät:
Rückfall auf die vorige Version (2026-12-29), Einspielen und Bestätigen (2026-12-30).

## SSH
Dropbear auf Port 22, nur für `root`, mit Schlüssel oder Passwort; Weiterleitungen sind nicht einkompiliert.
- **Passwort:** ab Werk `denon`, dasselbe wie für die Weboberfläche. Dort lässt es sich ändern (Einstellungen, Sicherheit).
  Vergessen: siehe `firmware/webui-plan.md` im RE-Repo.
- Wer mit Schlüssel hineindarf, steht in `ssh/authorized_keys` (öffentliche Hälfte, im Image unter `/etc/zd1/ssh/`). Der private Schlüssel
  liegt nur auf dem Mac: `~/.ssh/dsd501_ed25519`.
- Den Schlüssel des Geräts erzeugt es selbst und behält ihn auf der Datenpartition. Im Image steht nichts Geheimes.
- `ssh -i ~/.ssh/dsd501_ed25519 root@IP`; Dateien mit `ssh ... 'cat > ZIEL' < DATEI` (kein scp/sftp auf dem Gerät).

## Weboberfläche
`http://IP/` oder `http://denon-cocoon-MAC.local/`: `module/os/apps/denon-web`. Aufbau und Grenzen: `firmware/webui-plan.md`
(RE-Repo). Ansehen ohne Lautsprecher: `cargo run -p denon-web --example demo`.

Das Bild `ui/cocoon.webp` stammt aus einem Produktfoto des DSD-501; Stoffstruktur, Schriftzug und leeres Display sind
nachbearbeitet. Den Text im Display setzt die Seite selbst ein.

**Nicht verwenden: die zd1-App und die zd1-Weboberfläche** (`pawlowskialex.github.io/zd1`). Sie sind für den B&W Zeppelin Air,
und ihre Installation spielt dessen Firmware ein.

## Bluetooth (USB-Stick)
Ein Stick in der USB-Buchse macht den Cocoon zum Bluetooth-Lautsprecher. `module/musb` treibt die Buchse
(Nokias eingebauter USB-Treiber kann keine Bluetooth-Sticks), `module/bthci` den Stick, `btd` (`module/bt`) spricht
Bluetooth, `denon-bt` spielt und verbindet mit Lautstärke, Titel und Tasten.

- **Stick:** TP-Link UB500 (`2357:0604`, Realtek RTL8761BU). Hat eine andere Ausführung einen anderen Chip, braucht sie
  eine andere Firmware und einen Eintrag in `module/bt/btd.c`.
- **Stand:** am Gerät geprüft (2026-12-30): Handy gekoppelt, auch per NetLink-Taste, rund 55 min Musik am Stück mit einem
  Aussetzer (Ursache offen), Titel im Display. Als
  Update installiert, ist der Stick rund 45 s nach dem Einschalten bereit, auch nachdem der PIC der Buchse beim Start kurz
  den Strom genommen hat. Offen: Tasten und Lautstärke vom Handy, Wiederverbinden, Standby, ein
  USB-Speicherstick.
- **Quelle:** Der PIC nimmt der Buchse auf der Quelle AirPlay und im Standby den Strom. Bluetooth läuft deshalb auf
  seiner Quelle DLNA (`F0 03 00 03 09`). War einmal ein Stick da, wechselt `denon-linkd` dorthin, sobald 60 s niemand
  spielt (300 s, solange ein Sender nur pausiert).
- **Koppeln:** Weboberfläche, Musikdienste, Bluetooth, „Neues Gerät koppeln", **oder die NetLink-Taste am Gerät kurz
  drücken** (wie der Pairing-Knopf einer Bluetooth-Box). Offen für 3 Minuten, ohne Code; solange noch kein Handy
  gekoppelt ist, immer. Kopplungen liegen in `/data/zd1/bluetooth`.
  Die Taste wechselt zuerst auf die Quelle, auf der der Stick Strom hat; was gerade spielt, läuft weiter, bis das
  Handy spielt. Das Display zeigt „Bluetooth Pairing". Sie hängt am Modul, nicht am PIC (GPIO 0, gedrückt = low; WPS:
  GPIO 9): `denon-linkd` liest sie selbst, deshalb geht sie auch mit LAN-Kabel.
- **Zweites Handy:** Während eines spielt, darf ein anderes koppeln, wird danach aber getrennt; spielt keines, übernimmt
  das nächste. Bisher nur mit `bt_sim.py` geprüft.
- **Grenzen:** nicht erreichbar, solange AirPlay, Spotify oder Snapcast spielen und im Standby; nur SBC; Vor und Zurück
  der Fernbedienung sperrt der PIC auf dieser Quelle; auch Systemtöne des Handys schalten den Lautsprecher um.
- **Lizenz:** BTstack ist nur für private, nicht kommerzielle Nutzung frei.

Ohne Stick prüfen: `bt_sim.py --serve 7788 x TON.sbc` auf dem Mac, dann
`ARGS="--hci tcp:MAC:7788 --dir /tmp/bt" denon/tools/dev.py IP push linkd web bluetooth`.

## WLAN per WPS
WPS-Taste am Lautsprecher drücken, dann innerhalb von 2 Minuten WPS am Router starten. Der Lautsprecher merkt sich das Netz
als bevorzugtes und verbindet sich. Noch einmal drücken bricht ab.
- **Anzeige:** Der PIC zeigt seine Seite „WPS" und danach, ob es geklappt hat. Mit LAN-Kabel hält er sie geschlossen; WPS
  läuft dann ohne Anzeige.
- **Wie:** `denon-linkd` liest die Taste (GPIO 9), meldet sie dem PIC (Block F1, `0C`) und lässt `wpa_supplicant` die
  Anmeldung machen. Das Ergebnis bekommt der PIC auf Register 6A. Das Menü „WPS" des PIC geht genauso, eine PIN nicht.
- **Grenzen:** nur WPA2 oder offene Netze; mit reinem WPA3 gibt es kein WPS. Am Router muss WPS eingeschaltet sein.
- **Zugangsdaten:** Der Schlüssel liegt wie jeder andere auf der Datenpartition und steht in keinem Protokoll
  (`wpa_supplicant -q`, sonst schriebe er ihn auf die Konsole).
- **LAN-Kabel vorher abgezogen:** Der PIC vergisst „LAN steckt" bei „kein Netz" nicht und zeigte statt seiner Seite
  „Power off and unplug Ethernet cable …". `denon-linkd` meldet ihm deshalb vor der Taste kurz eine Adresse im WLAN
  (Register 32, `32`).
- **Stand:** am Gerät geprüft (2026-12-30): 9 s vom Tastendruck bis zum gespeicherten WLAN, nach 14 s eine Adresse.
  Offen am Gerät: die Seite „WPS" im Display.

**Kabel abziehen, weiter im WLAN:** Linux 2.6.24 behält Adresse und Route von `eth0` ohne Kabel; der Lautsprecher war im WLAN
und trotzdem nicht erreichbar. `init` gibt sie nach 3 s ohne Kabel auf, sofern das WLAN eine Adresse hat, und startet
`eth0` neu, wenn das Kabel wieder steckt. Mit fester LAN-Adresse geschieht das nicht. Am Gerät offen.

**Offene Netze in der Nähe:** Ohne eingerichtetes WLAN verband sich der alte WLAN-Stack kurz mit offenen Netzen, auch in
Version c346991. Behoben in `module/wifi`; derselbe Test am Gerät ergab vorher 28 Anmeldeversuche, danach keinen.

## Internetradio
`module/os/apps/denon-radio` spielt MP3, AAC und AAC+ (HTTP und HTTPS); was bei Ausfällen passiert, steht im README dort.
- **Bedienen:** Weboberfläche, „Radio": suchen, anhören, mit dem Stern merken. Eine eigene Adresse geht auch.
- **Quellentaste:** Die Plätze 1 bis 3 sind die Quellen „Preset 1" bis „Preset 3" des Lautsprechers.
- **Verzeichnis:** Die Suche fragt radio-browser.info direkt vom Handy aus. Gemerkte Sender spielen auch ohne das
  Verzeichnis und liegen in `/data/zd1/radio`. Der Lautsprecher fragt dort nur nach, wenn ein Sender umgezogen ist.
- **Grenzen:** kein HLS (2 % der deutschen Einträge) und kein Ogg; AAC+ ohne die höchsten Töne; Vor und Zurück der
  Fernbedienung und die Pausentaste am Lautsprecher behandelt der PIC auf den Presets selbst (Pause schaltet nur stumm).
- **Noch nicht am Gerät geprüft:** stundenlanger Betrieb. Quellentaste, Ton und Display auf den Presets: bestätigt.

Ausprobieren ohne Flashen: `ARGS="--dir /tmp/radio" denon/tools/dev.py IP push linkd web radio`.

## Datenpartition
Angelegt am 2026-12-28 auf `mtd3` (32 MB ab 0x6000000, JFFS2, keine defekten Blöcke). Vorher Byte für Byte gelesen: `mtd1`
bis `mtd3` waren vollständig leer, es ging nichts verloren. Einstellungen, WLAN, Kopplungen und SSH-Schlüssel überstehen
damit Neustart und Flashen. Werkseinstellungen im Menü des Lautsprechers löschen Einstellungen, WLAN und Kopplungen.

## Am Gerät gesehen (2026-12-28)
- Start, PIC-Anmeldung, LAN, AirPlay mit Ton, Lautstärke vom Telefon: läuft, über Minuten ohne Aussetzer.
- **LAN-Empfang blieb beim ersten Abspielen stehen.** Vermutete Ursache: zu viele Kernel-Meldungen auf der langsamen
  Konsole. `init` schaltet die Konsole nach dem Start still und startet eth0 neu, wenn der Empfang steht.
- **Ein zweites „ready" lässt den laufenden PIC neu initialisieren.** Er wartet dabei ohne Zeitgrenze auf den DSP
  (`dsp_init`, PORTE.7) und blieb einmal hängen, bis zum Trennen vom Strom. `denon-linkd` meldet sich deshalb nur einmal
  je Start an.
- **Kaltstart mit Hänger bei 57 % und voller Lautstärke** (Image 9434fdd). Zwei Ursachen: Der DSP des PIC wartet beim Start
  auf den Audiotakt des Moduls, den es erst beim Abspielen gab. Und `denon-linkd` beantwortete die 30 Konfigurationswerte,
  bevor der PIC sie las; dadurch landete jeder Wert eine Stelle zu weit, auch das Maximum. Behoben: `denon-linkd` spielt
  bis zum Start des PIC Stille und wartet auf seine Leseanfragen. Im RAM geprüft, Kaltstart damit noch offen.
- **Kein Ton bei laufendem AirPlay, zwei Ursachen:**
  - Der Audiotreiber schaltet beim Schließen des Ausgangs den Takt ab; nach unserer Deutung bleibt der DSP danach stumm,
    bis der PIC ihn neu startet. `assemble.py` nimmt das Abschalten aus `av-device.ko`. Das Taktregister bleibt nach dem
    Schließen auf `0x14`, und danach kam wieder Ton.
  - Spotify gewählt, aber Spotify verweigerte den Schlüssel für den Titel: Es spielte nie und gab den Lautsprecher nie
    zurück; AirPlay blieb gesperrt, auch neu gewählt. Jetzt hat ihn, wer zuletzt gewählt wird oder zu spielen beginnt
    (`zd1-audio/src/speaker.rs`).
- **`snd_sulu` und `av_device` nie entladen:** Der Kernel stürzt ab, und nur Trennen vom Strom hilft.
- `denon-linkd` nahm sich die ganze CPU, solange der PIC auf seinen DSP wartete; SSH und Konsole standen still. Es gibt
  sie jetzt nach 12 s regelmäßig ab.
- Die 14 Fragen der Weboberfläche an den PIC gehen erst nach seinen 30 Konfigurationswerten hinaus. Davor kosteten sie
  beim langsamen PIC (900 µs je Byte, nur im Emulator gesehen) 3 s seiner 9-s-Grenze: nur 23 Werte kamen rechtzeitig an.
- Titel und Interpret stehen auf dem Display, auch mit Umlaut; ein iPhone schickt sie.
- Weboberfläche im RAM: Lautstärke gesetzt, vom PIC nach 50 ms bestätigt; Lautstärke vom Telefon erscheint dort sofort.
- Ohne eingerichtetes WLAN buchte sich der Kernel beim Start 18-mal in ein fremdes offenes Netz ein. `init` setzt
  jetzt eine SSID, die es nicht gibt: höchstens einmal.

- Auf dem PIC läuft sehr wahrscheinlich V510 (`HostVersion` in der gesicherten Konfiguration). V510 schickt zu Beginn jeder
  Sitzung von sich aus Play/Pause und Play; `denon-linkd` verwirft beides, sonst gäbe es auch eine Kopplung ohne Tastendruck frei.

- **Bluetooth im RAM mit simuliertem Handy über das LAN:** gekoppelt, Titel und Interpret am PIC, Ton zur Soundkarte bei
  Lautstärke 0 ohne Aussetzer; `btd` 9,5 % und `denon-bt` 5,4 % CPU. Wechsel auf die Quelle DLNA auch aus dem Standby: Der
  PIC springt beim Aufwachen auf seine alte Quelle zurück, `denon-linkd` fragt dann ein zweites Mal.

## Nur am Gerät zu klären
- Bluetooth: Reichweite, Lautstärke und Tasten vom Handy, Wiederverbinden, Standby, zwei Handys
- WPS-Seite im Display; Erreichbarkeit im WLAN nach dem Abziehen des LAN-Kabels
- Uhrzeit mit Zeitzone; Netzwerkmenü des PIC mit MAC und DNS; ob V510 die beiden Tastencodes wirklich schickt
- Kaltstart, Tasten am Gerät, Quellenwechsel, Ausschalten, Bestätigungstaste
- Übrige Befehle der Weboberfläche: Quelle, Aus- und Einschalten, Sleeptimer, Helligkeit, Sprache, Uhr
- WLAN mit dem eigenen Netz
- LAN-Wächter in `init` (im Emulator nicht auslösbar)

## Fehlt
- **Ton über Spotify Connect:** Anmeldung und Auswahl klappen, aber Spotify verweigert dem Konto den Schlüssel jedes Titels
  (`error audio key 0 1`, am Gerät gesehen 2026-12-28; librespot-org/librespot#1649, `docs/streaming.md`). In unserem Code
  nicht lösbar; über AirPlay spielt Spotify.
- WLAN-Empfangsstärke für das Display (Anfrage 0xF1 `11`)
- WLAN-Einrichtung über ein eigenes WLAN des Lautsprechers, für Router ohne WPS: `firmware/webui-plan.md`
- Titel/Interpret von Snapcast (dort steht nur „Snapcast" auf dem Display)
- DLNA und USB der Stock-Firmware
