# Internetradio und Google Cast: Untersuchung, Plan und Umsetzung (Stand 2026-12-29)

## Ergebnis
- **Google Cast lohnt nicht.** YouTube, Google Home und Chrome verlangen ein Google-signiertes Gerätezertifikat. Ohne
  eines gehen nur freie Sender wie VLC und pychromecast. Die Rust-Projekte (vibecast, openchromecast) lösen das nicht:
  vibecast braucht Material eines echten Cast-Geräts. Empfänger-Apps sind Webseiten, ein Browser passt nicht in 23 MB.
- **Ersatz für Android:** Bluetooth (alle Apps), später ein DLNA-Renderer (BubbleUPnP überträgt auch Ton anderer Apps,
  Spotify sperrt das). Einen fertigen Empfänger in Rust gibt es nicht, `dlna-dmr` ist nur ein Gerüst.
- **Internetradio geht.** Verzeichnis: radio-browser.info (frei, ohne Schlüssel). 5920 von 6877 deutschen Einträgen sind
  MP3 (86 %), 66 % haben eine HTTPS-Adresse, 2 % sind HLS (eigene Abfrage am 2026-12-28).

## Decoder
| Format | Stand | Last auf dem ARM |
|---|---|---|
| Vorbis, AAC-LC | vorhanden  | 18–20 % / 15 %, gemessen |
| **MP3** | eingebaut: FFmpegs `mpegaudiodec_fixed` (LGPL) | **19,6–20,1 %, gemessen** (128, 192 und 320 kbit/s) |
| HE-AAC | fehlt; FFmpegs `aac_fixed` kann es | 68 % (v1) / 64 % (v2), gemessen; zurückgestellt |

Gemessen am 2026-12-29 am Gerät: FFmpeg 9.1, nur ARMv5TE, je 30 s Stereo, 48 kHz (320 kbit/s: 44,1 kHz), reine Rechenzeit
des Decoders. Keine Fehler; gegen den Gleitkomma-Decoder auf dem Mac 72 dB Abstand, also hörbar gleich. FFmpegs AAC-LC
brauchte 16,6 %. Gleitkomma scheidet aus: `mp3float` war für 30 s Musik nach 60 s nicht fertig.

## Was der PIC mitbringt
Am 2026-12-29 am Gerät geprüft, per Befehl (`F0 03 00 03 ID`), noch nicht mit der Taste:
- **Die Presets leben.** ID 3, 4, 5 wählen „Preset1", „Preset2", „Preset3" (so meldet es der PIC); wenig später schreibt er
  Register 0x52 mit 0, 1, 2. Beim Verlassen kommt Taste `B2`, beim Eintreten `BA`: beides kein Tastendruck.
- **Er nimmt einen Sender an:** nach `51 20 00` und Play-XML meldet er „Now Playing", übernimmt Titel und Interpret und blieb
  45 s dabei.

Nur gelesen (`mcu-pic/src`):
- Die Quellentaste schaltet 1, 2, 3 der Reihe nach durch.
- Quelle 8 nimmt weitere Sender (`F0` 41 Name, 42 URL, 43 Start). Titel und Interpret wie bisher über `F0` 1E/1F.
- Das Modul muss Register 0x51 = 20 melden, sonst zeigt der PIC nach rund 40 s „Verbindung verloren".
- Play/Pause schaltet auf diesen Quellen nur stumm, Vor und Zurück der Fernbedienung sind gesperrt.

## Umsetzung des Radios (2026-12-29)
Gebaut im Fork (`module/os/apps/denon-radio`, dort im README auch, was bei welchem Ausfall passiert) und aus dem RAM am
Gerät geprüft; seit dem 2026-12-29 im geflashten Grundsystem (786e42e) enthalten.

| | Inhalt | Stand |
|---|---|---|
| 1 | MP3-Decoder (`module/codecs/mp3`) | fertig, auf das Bit gleich mit FFmpeg |
| 2 | `denon-radio`: HTTP(S), M3U/PLS, Titel, Puffer, neu verbinden | fertig; 30 von 30 echten Sendern spielen |
| 3 | Preset 1–3 in `denon-linkd` als eigener Weg neben AirPlay und DLNA | fertig, per Befehl geprüft |
| 4 | Suche, Favoriten und eigene Adresse in der Weboberfläche | fertig, mit nachgestellten Handygrößen geprüft |
| 5 | DLNA-Renderer auf dem Abspieler aus 2 | offen |

Entscheidungen:
- **Zwei Wege zum PIC:** Von der Webseite gestartet läuft das Radio über die Quelle DLNA, wie Bluetooth. Die Quellentaste
  wählt Preset 1–3, dann bleibt der PIC auf dem Preset.
- **Die Suche läuft im Handy-Browser** (vom Nutzer erlaubt), nicht auf dem Lautsprecher.
- **HE-AAC:** nur der AAC-LC-Kern, hochgerechnet; es fehlen die höchsten Töne. Der volle Decoder kostete 64–68 % CPU.
- **Gemerkt wird `url`**, nicht `url_resolved`: dort stehen oft Sitzungsschlüssel, die ablaufen.

Gemessen: 26–37 % CPU mit TLS, rund 3 MB, keine Aussetzer. Leitung unterbrochen: 11 s Ton aus dem Puffer, dann Stille, 12 s
nach der Rückkehr des Senders spielt es wieder.

DLNA teilt sich die PIC-Quelle 7 mit Bluetooth und Radio: `denon-linkd` muss sie dann unterscheiden.

Vom Nutzer am Gerät bestätigt (2026-12-29): Quellentaste wählt Preset 1, Ton und Display stimmen.

## Offen
- Stundenlanger Betrieb.
- Soll das Image weitergegeben werden? BTstack (Bluetooth) spricht dagegen, der MP3-Decoder (LGPL) nicht.
