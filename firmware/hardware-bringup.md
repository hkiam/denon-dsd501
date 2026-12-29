# Denon DSD-501 — Hardware-Bring-up- & Capture-Plan

Dieses Dokument beschreibt, was am echten Gerät zu tun und zu messen ist. Track 1 wurde am 2026-12-28 nach der
Prüfung des PIC-Codes neu geschrieben. Am selben Tag liefen Rückweg, Flash (1b) und
erster Start am Gerät: Das System startet, der PIC nimmt ready an, LAN und die Empfänger laufen. Ton steht noch aus.

## Werkzeuge (einmalig beschaffen)
- **UART-Adapter** (3,3 V TTL) — Modul-Konsole (`/bin/sh`) + `zd1-settings` (WLAN ohne App).
- **I2C-Logic-Analyzer** (oder Scope mit I2C-Decode) an I2C1 SDA/SCL — die Audio-Sequenzen beim Einschalten.
  Nur für Track 2. **Track 1 braucht keine Messleitungen und kein Löten** an SPI oder Ton.
- **PICkit/Snap (ICSP)** — zum Dumpen/Flashen des PIC24 (nur für den eigenen-FW-Track).
- **Gebaute Artefakte:** Modul `denon_os.bcd` (`zd1-upstream/denon/BUILD.md`); PIC `dsd501_conv.bin` (`mcu-pic/tools/build.sh`).
- **NAND-Backup liegt vor** (`backup/firmware/`, aus dem Dump) — die Rückfallschiene.

---

## Track 1 — Modul-OS (Stock-PIC behalten)

### 1a. Vor dem ersten Flash
1. Serielle Konsole anschließen und den Weg in BL1/BL2 **einmal mit der Stock-Firmware** durchspielen
   (`docs/recovery.md`): beim Start `0x02` senden, `4` = BL2, dort `4` = Image starten. **`6` in BL1 und `6`, `7`, `8`
   in BL2 nicht wählen**, sie verändern den Flash. Ohne funktionierenden Rückweg nicht flashen.
2. `backup/firmware/denon-dsd501-stock.bcd` bereitlegen; sie ist der Rückweg zur Stock-Firmware.
3. Die Benutzereinstellungen sichern: BL2 löscht sie bei jedem Update.
4. `denon_os.bcd` nach `zd1-upstream/denon/BUILD.md` bauen und prüfen.

> **Nur `denon_os.bcd` flashen.** `os.bcd`, `os-debug.bcd` und `os-zd1l.bcd` aus demselben Bau tragen den Preloader und
> die Konfiguration des B&W Zeppelin. Auch ältere `denon_os.bcd` nicht verwenden: Vor dem 2026-12-28
> fehlten Teile (Modell 0x69, leere CnE und Ressourcen), der Ton lief im Format des Zeppelin, und die Request-Leitung
> wurde nicht aktiv auf Low gezogen (der PIC hätte endlos warten können).

### 1b. Flashen
Über TFTP in BL2, Ablauf in `docs/recovery.md` §2 (nicht über den Web-Updater). Den Strom dabei nicht unterbrechen. BL1 und BL2 bleiben
unverändert.

### 1c. Was beim ersten Start zu erwarten ist
- ready kommt rund 8 s nach dem Start der App. Der PIC wartet so lange. Schaltet er das Modul trotzdem aus und ein, die
  Konsole mitschneiden: Dann stimmt etwas an ready oder den 30 Konfigurationsantworten nicht.
- Einstellungen liegen seit dem 2026-12-28 dauerhaft auf der Datenpartition (`mtd3`, vorher leer).
- WLAN über die Konsole (`zd1-settings set wifi.add …`) oder bei angeschlossenem LAN über die Web-UI.
- Updates nur als `.bcd` über BL2. Ein Update über das Netz lehnt das System ab, weil es keinen zweiten Slot gibt.

### 1d. Zu beobachten (über Konsole, Display und Gehör, in dieser Reihenfolge)
1. **SPI:** Tempo und Ablauf stehen aus dem PIC-Code fest (`stock-dialect-port-design.md` §1). Offen ist nur, ob das
   Modul unter WLAN-Last mithält: Das zeigt sich an ausbleibenden Reaktionen und an der Konsole.
2. **Start:** Zeit vom Einschalten bis ready; kommen alle 30 Abfragen?
3. **Sitzung:** AirPlay starten. Fragt das Modul (0), antwortet der PIC (2), folgen 3 und 4? Was geschieht, wenn
   AirPlay am Lautsprecher selbst gewählt wird?
4. **Ton** bis zur Endstufe, mit kleiner Lautstärke beginnen; danach die Lautstärkekurve. Das Format
   (I2S, LRCK 44,1 kHz, Bittakt 64 fs, MCLK 256 fs) stammt aus den Registerwerten der Original-App. Klingt es verzerrt
   oder sind die Seiten vertauscht: sofort leise stellen und die Register des Tonausgangs über die Konsole vergleichen.
5. **Tasten:** Die Codes stehen aus dem PIC-Code fest (B0 weiter, B1 zurück, B2 Stopp, B3/FA Start/Pause, 9D JBConnect).
   Ausprobieren, welche Taste am Gerät welchen sendet; daraus die Bestätigungstaste für das Pairing.
6. **Ausschalten:** Quittung auf 0xE2.

---

## Track 2 — Eigene PIC24-Firmware — Capture-gated Rest

**Fertig (statisch, evidenzbasiert):** Startup/Clock/Fuses, **volle PPS-Pin-Map**, SPI1-Link (SPI1CON1=0x027F, Mode 2),
I2C-Transport + Write-Primitive, **Audio-Geräte-Adressen** (Amp 0x30/0x31, Codec 0x51), Amp-Register-Map + Fix-Gains
(0x1E/0x18, Mute 0xFF), Codec-Blockstruktur (0x14–0x24). Baut (`dsd501_conv.bin`). Verbleibend = **Messungen:**

### 2a. I2C-Capture beim Einschalten (die eine zentrale Messung)
Logic-Analyzer an **I2C1 SDA/SCL**, Stock-FW booten, die Schreibfolge mitschneiden:
- **Codec 0x51, reg 0x14–0x24:** die Werte sind im Stock laufzeit-berechnet → aus dem Mitschnitt die feste Einschalt-Sequenz ablesen → `codec.c`.
- **Amp 0x30/0x31, reg 0x02 (Einschaltreihenfolge) + 0x03 (Config, PSV-Tabelle @0xef1e):** aus dem Mitschnitt → `amp.c`.
- **CS2000-Existenz:** I2C-Adress-Scan beim Boot (0x4c/0x4d war ein Fehlgriff — am Bus verifizieren, ob ein Clock-Multiplier existiert).

### 2b. IR / OLED / Power (Agent B liefert gerade die statischen Teile; Rest messen)
- **IR:** Mechanismus (nicht Input Capture) → der zu samplende Pin + das Protokoll aus dem Mitschnitt.
- **OLED:** Display-Interface + Init-Sequenz (soweit nicht aus Flash extrahierbar → Capture/Datenblatt).
- **Power/Amp/Mute-Pins:** aus der PPS/TRIS-Nutzung abgeleitet → am Board gegenprüfen.

### 2c. ICSP-Flash-Experiment (risikoarmer Durchstich)
Wenn 2a/2b eingesetzt: `dsd501_conv.bin` per ICSP flashen und den **Modul-Link-Handshake** gegen ein `denon-linkd`-Modul testen (der SPI-Link ist der am besten belegte Teil). Erst danach Audio/UI schrittweise.

---

## Reihenfolge
1. Konsole und Rückweg mit der Stock-Firmware erproben (1a)
2. Modul flashen und beobachten (1b, 1c)
3. Beobachten (1d)
4. I2C-Mitschnitt und ICSP für die eigene PIC-Firmware (Track 2, getrennt)
