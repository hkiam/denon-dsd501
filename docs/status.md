# Status

What has been seen working on the unit, what has only run in the emulator, what is open and what is broken. The topic
docs carry the detail and the evidence; this page points at them. As of 2026-11-21. What is installed on a unit now
(versions, slots, settings) is per-unit: `units/<unit>/status.md`, not in git.

A result counts once it was seen on the unit. An emulator run says the code does something plausible, nothing more
(`emu/README.md`, "What the emulator proves"); where the two disagree, the unit is right.

## Works on the unit

### Module: boot, recovery, updates
| What | Seen | Detail |
|---|---|---|
| BL2's web updater installs stock and our images; BL1 captured decrypted from SRAM | 2026-10-19 on | `docs/module/boot-chain.md` |
| Into BL2 whatever the image does: BL1's serial menu (2026-11-02), HCR 0x21 (against the stock app, the boot stub and `zd1-linkd`), JTAG (mailbox + reset pulse) | 2026-10-23, 2026-10-26 | `docs/module/boot-chain.md`, Getting into BL2 |
| The system slots: the stub asks the MCU (reg 0xC4) which slot to boot, an empty slot fails once (panic, `panic=10`), the rescue starts when no slot gets ready, a slot started on trial is confirmed by its ready | 2026-10-26 | `docs/module/storage.md` |
| **The network link** (over Wi-Fi, `docs/protocol/net.md`): the pairing by a press (the LED flashing purple; MCU 6512879, before the 5 s hold of 6dbf94d), then Info, the volume, the settings and the slots through the tunnel and our OS, Peek refused; `eth.dns` changed and kept once the client came back (still kept after the 120 s window), cleared again; the signed system update over the network: one signed by an untrusted key refused at BEGIN, one signed by a key in `/data/zd1/keys` into slot B, started once, the good slot (95 s in all) | 2026-11-19, MCU and system 6512879 | `docs/protocol/net.md` |
| `reboot` under our OS (timer 0 reset) comes back through BL1 into our OS | 2026-10-23 | `docs/module/memory-map.md`, timers |
| JTAG (J-Link on the carrier's pads): halt, registers, memory, the kernel log from RAM | 2026-10-23 | `docs/module/jtag.md` |

### Module: our OS
| What | Seen | Detail |
|---|---|---|
| Boots from NAND through BL1 and the stock preloader; `zd1-board up` sets what the Nokia kernel leaves unset (the pad matrix, the PHY's reset and clock, the clock gates); `zd1-linkd` brings the MCU to READY; `[os] up` ~16-22 s after power-on | 2026-10-23 on | `docs/module/linux.md` |
| The system as a JFFS2 root in its slot: 4.1 MB used, 24.3 MB of RAM available with every service running; `/data` kept across installs | 2026-10-26 | `docs/module/storage.md` |
| Settings reaching the module: Wi-Fi joined from them within ~3 s, a rename reaching every receiver | 2026-10-26 | `docs/module/settings.md` |
| The records (servers, pairings and forgetting them) and the receivers' options (`spotify.bitrate`, `snapcast.latency`: each receiver restarted once with them) | 2026-11-02 | `docs/module/settings.md` |
| Ethernet 100 Mb/s: 169.254.1.1 at once, DHCP in the background; eth0 = MAC0, wlan0 = MAC0 locally administered (from PersParam, read raw) | 2026-10-23 | `docs/module/linux.md`, The MAC |
| Wi-Fi: WPA2-PSK through `wpa_supplicant` (`-Dwext`), a DHCP lease, on the radio's second antenna port (the AP hears the module at -56 dBm); ~0.7-1 % of downlink packets lost | 2026-10-24/25 | `docs/module/memory-map.md`, Wi-Fi |
| Wi-Fi on our `cfg80211` and `mac80211` (`module/wifi`) with Nokia's `sulu_wlan`, from the system's slot: joined at boot (after the AP's disassociation of the stale association, on the second request), WPA2-PSK CCMP, DHCP; on a quiet channel the downlink loses 0.67-1.1 % (a 120 s AirPlay-like stream, as with Nokia's modules); `SIGNAL_POLL` gives the AP's level (-61 dBm; Nokia's said -80); regulatory domain `world` (19 dBm, 12-13 passive: a full scan 0.97 s); no scan after the join | 2026-11-21, system d8cc616 | `module/wifi/README.md` |
| The wall clock by NTP over the Wi-Fi lease (init's `time`: the module boots in 1970, TLS needs the date) | 2026-10-25 | `module/os/README.md`, Init |
| Audio out through Nokia's `snd-sulu` (AV port 2 at 512·fs MCLK, like KnOS), heard through the speaker; the whole ALSA path ~1.8 % of the ARM with few wake-ups | 2026-10-24 on | `docs/module/linux.md`, `docs/module/memory-map.md` |
| The module's own auth chip on its I2C bus (an Authentication Coprocessor 2.0B) | 2026-10-25 | `docs/hardware/cr870-module.md` |

### Receivers
| What | Seen | Detail |
|---|---|---|
| **AirPlay 2** from a Mac (Music, the system's audio) and an iPhone, over the wired link and over Wi-Fi: realtime ALAC (decrypted and decoded on Warp0) and buffered AAC (our decoder on Warp0); 48 kHz at the right pitch; buffered ALAC/48000/S24 from a test sender | 2026-10-24 on | `docs/streaming.md` |
| AirPlay 2 in step with a Mac's own speakers in a group, within 0.6 ms (wired and Wi-Fi), through pause, seek and track changes; seeks and track changes faded, no xruns; the Mac's system audio 42.5 ms after the latency macOS reports | 2026-10-28 | `docs/streaming.md`, Synchronised playback |
| AirPlay 2 in a group with a MacBook and an Apple TV, in step by ear | before 2026-10-29 | `docs/streaming.md`, Synchronised playback |
| AirPlay 2 from an Apple TV as the sender: YouTube (AAC at 48 and 44.1 kHz, one video after another), Apple Music radio, lossless ALAC/48000/S24 (Home Sharing) without a gap; the installed receiver offers AAC-LC/48000 (system a1b290d on) | 2026-10-30 | `docs/streaming.md`, Formats |
| 24-bit AirPlay: an Apple TV's lossless ALAC/48000/S24 decoded on Warp0 and kept 24-bit to the DSP (two Apple Music lossless tracks; the receiver ~15 % of the ARM) | 2026-10-30, system e674e93 | `docs/streaming.md`, Formats |
| AirPlay's play times on CLOCK_MONOTONIC: a step of the wall clock by an hour each way under a stream drops nothing (the boot's NTP step made a stream already playing late); in step with a test sender's timeline at 44.1 and 48 kHz (45.4 / 45.0 ms with the microphone path) | 2026-10-30, system 515c689 | `docs/streaming.md`, The local clock |
| The Home app: the speaker added to a home without a code, allowed by ON/OFF held 5 s; the Apple TV as home hub managing it (pairings, `/configure`); "Only People Sharing This Home" (`acl=1`) with an iPhone of the home playing to it; removed from the home again | 2026-11-26, PR #26's test build (shairplay with the `pi` and `psi` changes) | `docs/streaming.md`, The Home app |
| AirPlay 2 sessions back to back from a sender whose PTP master restarted under the same identity (its sequence numbers from 0: every run), at 44.1 and 48 kHz: nothing late (a Sync pairs only with a Follow_Up within a second; before, 151 frames late in a 30 s stream) | 2026-10-30, shairplay d855726 | `docs/streaming.md`, The clock |
| AirPlay 2: pairing's M3 0.52 s (was 1.0); next / previous by the sender's supported commands; a vanished sender's connections closed after 30 s | 2026-10-30 | `docs/streaming.md` |
| The kernel's idle loop on WFI (the boot stub's patch): playback, Warp0's AAC, the network and the sync as before; `top` 77 % idle during an AAC stream | 2026-10-30, `os.bcd` 515c689 | `docs/backlog.md`, Idle power |
| AirPlay 2 remote control and volume both ways (MediaRemote commands to a Mac's Music; senders told the speaker's level); a second sender takes over and the first is disconnected; the speaker presents itself as a Zeppelin Air by Bowers & Wilkins; the accessory identity kept in `/data` | 2026-10-28 | `docs/streaming.md` |
| AirPlay 2 on the reworked receivers and the restructured shairplay (`module/os/forks.md`): the iPhone (a track, a seek, pause and play, the next track), the Mac's system audio, the Apple TV's lossless; an iPhone as the second sender starting at the speaker's volume, the Mac's Music and the iPhone taking the speaker from each other, a disconnect in Control Center; a PIN asked and paired, and after it is removed no sender asks for it | 2026-11-02 | `docs/streaming.md` |
| zd1-airplay against what shairplay's review found (an AirPlay 1 DMAP length near 2^32, a plaintext SETUP or ANNOUNCE with a PIN set; the rest in the fork's tests): the DMAP probe answered 200 with the receiver running on, an ANNOUNCE before pairing refused 470 | 2026-11-02, system ebe57e6 on | `module/os/forks.md` |
| AirPlay 1 from a test sender, decrypted and decoded on Warp0, sample for sample the source | 2026-10-24 on | `docs/streaming.md` |
| AirPlay 1 asks for lost packets again (10 missing, 20 asks in 10 s over Wi-Fi; the test sender doesn't resend, so recovery is unseen); zd1-airplay lives on at a full `/tmp` with its log there | 2026-10-31, system 5f66c37 (by hand before the install) | `docs/streaming.md`, Lost packets |
| **Snapcast**: a snapserver found over mDNS, its stream played (PCM and FLAC, FLAC on Warp0), the server's client volume setting the speaker's; a network stall stretched, nothing lost | 2026-10-29 | `docs/streaming.md`; `module/os/README.md`, Snapcast |
| **Spotify Connect** (`zd1-spotify`): advertised, picked in the app, logged in, the queue loaded; Spotify refuses the test account every audio key (Not done, below), and the receiver stops on the track instead of skipping. The decode-and-output path (our Vorbis decoder on Warp0) plays a file sample for sample | 2026-10-25, 2026-10-28 | `docs/streaming.md` |

### Warp coprocessors and decoders
| What | Seen | Detail |
|---|---|---|
| Warp0 and Warp1 run our code from SDRAM and local RAM (one cycle per instruction there), under KnOS and under our OS | 2026-10-21 on | `docs/module/warp.md` sections 3, 6 |
| The Warp0 runtime: four images on one job loop (crypto; AAC, Vorbis and FLAC decoders), every pointer checked, a hang diagnosed and logged; the ciphers against the RFC / FIPS / SP 800-38A vectors and ~15,000 random jobs, the decoders bit-identical to their ARM builds | 2026-10-24/25/29 | `module/warp0/README.md` |
| Deliberate bus hangs on either core, parked afterwards, upset nothing measurable (18 hangs) | 2026-10-25 | `docs/module/warp.md` section 7 |
| Sol's ISA decoded for everything the vendor programs use and nearly everything else; SuluDMA block moves started by either Warp | 2026-10-22/23 | `docs/module/warp.md` sections 5, 9 |
| Our fixed-point decoders on the ARM926: AAC-LC 14.8 %, Vorbis 20.4 % (320 kb/s), FLAC (the Snapcast client 15.2 %) | 2026-10-24 on | `module/codecs/*/README.md` |

## Emulator only
None of these has been seen on the unit. Treat them as "the code does something plausible".
- **The pairing by ON/OFF held 5 s** (6dbf94d; the update's hold, the same key's pin, is on the unit, above).
- **The debug services' default** in `os-debug.bcd` (on), and the MCU's choice kept across module reboots (the
  switch itself works on the unit).
- **Snapcast**: the handover between Snapcast and AirPlay, the speaker's keys and knob reaching the server.
- **Recovery tiers** not listed above (`docs/recovery/factory-reset.md`).
- BL2's handling of HCR 0x2421 and of the strap.
- **A ZD1's boot image through its BL2's web updater** (`docs/module/updater.md`) [EMU].
- **The network link's rest** (`docs/protocol/net.md`): a provisional change that cuts the link going back after 120 s.
- **The stock PIC firmware update** over the register-`0x9F`/UART protocol (`docs/module/pic-update.md`): both halves
  are our reconstruction, reproduced over real Renode UART/SPI (`pic_flash_emu.py`) and byte-exact to the offline sim
  (`pic_update_sim.py`). This port keeps the stock PIC and never pushes one, so none of it is seen on a PIC.
- **A complete vendor update on an unmodified Denon** (`docs/module/stock-reflash.md`, `stock_update_sim.py`): the
  container, the module `.bcd` install and the PIC transfer are internally byte-exact; not run against the stock ARM
  updater in Renode or on a unit.
- **A network shell on the stock module** (`docs/module/front-panel-service.md`, Lever 1): the factory CnE has
  `TelnetShellEnable = '1'` (a **BridgeCo default** — runtime changes go to the user-CnE log at 0x60000, empty in the
  test, and the B&W Zeppelin Air's factory CnE matches), and the stock app opens an **unauthenticated BridgeCo sds
  shell on TCP 10000** — `get`/`set` (CnE), `fburn`, `fu`, `filetransfer`, `flashtest` — seen in Renode
  (`denon/tools/telnet_probe_emu.py`, both the `Shell=TELNET` and the `Shell=UART1` control). `[EMU]`; the one open item
  is whether a real unit binds it to its network interface (one `nc <ip> 10000` confirms). The PIC's NetLink+WPS×7 combo
  (`Shell=TELNET`) only moves the primary console, it is not the port's gate.
- **The DPMS/Develop network-update mode** (`docs/module/front-panel-service.md`, Lever 2): `[RE]`-proven on the PIC
  side (sends PID/PWD/URL + `0xB3`); that the module fetches and installs from a PIC-supplied URL is **not yet
  verified**.

## Not done
- **Spotify Connect from a Spotify app**: Spotify refuses the test account the audio key of every track
  ("error audio key 0 1"), also to upstream librespot on the Mac with every login and client ID
  (librespot-org/librespot#1649); the other key path is Spotify's DRM. Not fixable in our code; needs an account
  that gets the keys. Spotify plays through AirPlay. Its credentials are not
  kept across boots.
- AUX optical (needs a mini-TOSLINK cable).
- Wi-Fi setup without a computer (the stock JBConnect flow).
- Our OS with the stock MCU firmware: not supported (it answers none of the stock MCU's checks: "9112", the
  network-settings backup; `docs/protocol/spi-registers.md`, section 4.2).
- Recovery that needs a programmer (BL1, a total brick); rewriting BL2 from a running image.

Work items: `backlog.md`. Checks that need a person at the unit: `units/<unit>/hw-checks.md` (not in git).

## Known problems on the unit
- **Telnet from the Mac times out after a module reboot** until the module has sent the Mac a packet (a ping from the
  module console fixes it); not every time. Not understood; the MAC's address filter is right.
- **The Wi-Fi doesn't get back on after the AP restarts** [2026-11-15, system 05cf98f]: the AP (a UniFi Dream Router 7)
  rebooted for an update and deauthenticated the module (reason 3). The module then sent authentication requests for
  ~8 min, all "timed out"; the AP's driver log shows none of them arriving, while other clients joined within seconds
  of the AP coming back. After that the kernel logged nothing more and `wpa_supplicant` sat in `SCANNING` for 2.3 days
  with empty scan results (a scan showed no network; the `sulu-wlan` IRQ ~2/s). `zd1-ctl restart wifi`
  (wlan0 down/up) brought the scans back; the requests still went unheard for ~2.5 min, then one reached the AP and
  the module joined at once (2026-11-17). Not reproduced by a deauthentication from the AP, a restart of the service,
  or 4 min of the supplicant held off the AP (a BSSID nobody has): each rejoined within 1-15 s, its frames on the AP's
  monitor interface at 1 Mb/s on its channel. So the AP going away is the trigger; why the frames then don't reach it
  (a wrong channel? the rate?) and why the scan stops is not understood. Init's health check of the `wifi` service
  starts it again after 5 min unjoined (`module/os/README.md`, Wi-Fi): with the supplicant held off the AP, init
  restarted it 5 min 4 s later and the module joined again within 2 s [HW 2026-11-17, this change before its commit: system 1cd511c-dirty].
  A reload of the Wi-Fi modules does it too: after our own deauthentication (`zd1-ctl stop wifi`, `rmmod`/`insmod` of
  `sulu_wlan` and `mac80211`, `zd1-ctl start wifi`) the authentication requests timed out for 2-4 min, then one got
  through; the same with Nokia's mac80211 and with one built from source, so not that module's doing (once the
  join came within 30 s) [HW 2026-11-21, system 4557b09]. The kernel now logs each request and whether the AP acked
  it (`module/wifi/README.md`): at boot the AP acks the first, answers with a disassociation of the association it
  still holds (reason 8), ignores the next, answers the one after [HW 2026-11-21, system 87c6e51 and d8cc616]. A long
  failure with that log is still to be seen: acked requests would put it on the AP's side.
- **Stretches of loss on the Wi-Fi** [HW 2026-11-21]: for minutes at a time the downlink loses 5-10 % in bursts with
  gaps up to 2 s (pings up to 1.8 s late), then for minutes ~1 % in single packets; with Nokia's modules as with
  ours. Through those stretches the module hears the AP's beacons with gaps of 0.5-4.6 s (the kernel's log: no
  scan, no TX stall meanwhile), so the channel or the AP goes quiet, not the module's software. Setting the
  firmware's `PowerSaveMode` (MIB 24:00) to 0 changed nothing seen.
- `sulu_eth`'s `TX packets` counter climbs at ~400/s with nothing to send (RX and IRQ counts are sane): cosmetic.
- The boot stub's own lines arrive garbled on the module console (BL1 leaves UART1 at another divisor); Linux's
  console is clean.
- The first boot after a boot image goes on is the rescue installing itself, then that slot: about a minute more than
  a normal boot (~16-22 s to `[os] up`); the MCU gives the rescue 180 s, a slot 90 s.
- The Nokia kernel's `sulu_nand` "corrects" a good bit in about half of all 256-byte halves of the vendor's pages on a
  normal MTD read (`docs/module/boot-chain.md`, NAND): those are read raw, and never written through MTD.
