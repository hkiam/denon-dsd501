# Weboberfläche auf dem Lautsprecher

Stand: 2026-12-28. Gebaut: `zd1-upstream/module/os/apps/denon-web`. Sie ersetzt auf dem Denon `zd1-netd` an Port 80.

## Was sie ist
`http://GERÄT/` öffnet die Seite. Der Lautsprecher liefert alles selbst: kein Internet, keine Cloud, kein Konto. Als Symbol auf
dem Home-Bildschirm läuft sie ohne Browserleiste.

| Bereich | Inhalt |
|---|---|
| Bedienen | gezeichneter Cocoon mit Quelle, Titel, Interpret und Lautstärke; Wiedergabe, vor, zurück, Stumm, Netzwerk/AUX, Sleeptimer, Ein/Aus |
| Klang und Lautstärke | Maximum, feste Startlautstärke |
| Musikdienste | AirPlay (PIN, Kopplungen), Spotify (Qualität), Snapcast (Server, Verzögerung) |
| Netzwerk | WLAN suchen, verbinden, bevorzugen, vergessen; feste Adresse für WLAN und LAN |
| Anzeige und Uhr | Helligkeit, Sprache, Uhr, Zeitzone, Sommerzeit; Farben der Seite |
| Energie | automatisch ausschalten, Netzwerk-Standby |
| Sicherheit | wofür das Passwort gilt, Passwort ändern, abmelden |
| System | Name, Versionen, Protokolle, Neustart, Zurücksetzen (Einstellungen oder alles) |

Ansehen ohne Lautsprecher: `cargo run -p denon-web --example demo`, dann `http://localhost:8501`.

## Passwort
Ein Passwort für die Einstellungen und für SSH (Benutzer `root`). Ab Werk `denon`. Bedienen geht ohne; umstellbar auf alles
oder nichts.

Vergessen?
1. In der Anmeldung „Passwort vergessen“, dann innerhalb von 30 s Play/Pause am Lautsprecher drücken: nur das Passwort.
2. Lauter und leiser zugleich beim Einschalten: alles, auch das WLAN. Das kann der PIC von sich aus.

Das Passwort geht nie über das Netz: Die Seite rechnet den Hash selbst und beweist, dass sie ihn kennt. Ohne Zertifikat bleibt
eine Lücke: Wer den Verkehr im Heimnetz mitliest, kann eine laufende Anmeldung übernehmen.

## Schutz gegen Aussperren
Eine geänderte Adresse gilt erst, wenn die Seite den Lautsprecher dort wiederfindet. Sonst kommt nach 2 min die alte zurück.
Lücke: Wird in diesen 2 min der Strom getrennt, bleibt die neue.

## Erste Einrichtung nur mit dem Handy
| Weg | Stand |
|---|---|
| LAN-Kabel an den Router, Seite am Handy öffnen, WLAN wählen | geht |
| Eigenes WLAN des Lautsprechers | offen, siehe unten |
| WPS-Taste am Lautsprecher, dann am Router | geht, `denon/README.md` |

Eigenes WLAN: Nokias Treiber `sulu_wlan.ko` lehnt den Modus „Zugangspunkt“ ab, kennt nur Station, Ad-hoc und Mithören. Der
erste Versuch, ein Ad-hoc-Netz über `wpa_supplicant` zu starten, scheiterte schon im Stack darüber (`SIOCSIWESSID: Invalid
argument`, am Gerät 2026-12-28). Dieser Stack (`module/wifi`) wird aus Quellen gebaut und lässt sich im Betrieb austauschen. Der
nächste Versuch: ihm beibringen, sich dem Treiber gegenüber als Ad-hoc-Netz auszugeben, aber die Kennung eines Zugangspunkts zu
senden. Ob der Funkchip das mitmacht, ist nicht belegt.

## Als App: was geht und was nicht
Browser erlauben Service Worker und die echte Installation nur über HTTPS oder `localhost`. Für eine Adresse im Heimnetz
stellt niemand ein Zertifikat aus. iPhone und iPad öffnen das Symbol trotzdem ohne Browserleiste; bei Android kann es eine
Verknüpfung in den Browser bleiben.
