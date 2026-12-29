# Backlog

Open work, grouped by area, roughly in priority order within each group. Each entry says what is wrong or missing
and what is known. What already works: `status.md`; checks that need a person at the unit:
`units/<unit>/hw-checks.md` (not in git). Remove an entry when it is done (the topic doc gets the result).

## Updates and control over the network (`docs/protocol/net.md`)
- **On the unit, what is left of the network link**: the pairing by the 5 s hold (6dbf94d); a provisional change that
  cuts the link going back by itself.
- **A developer's key onto a speaker**: today by writing `/data/zd1/keys/NAME.pub` over USB; a request of its own
  (USB only) would make it a first-class step.
- **Discovery**: a `_zd1._tcp` record from zd1-netd would let a paired client find each speaker by its link.

## Module OS
- **The protocol's last pieces, checked on the unit**: on the unit since
  2026-11-01 (4f2215a), the Wi-Fi's status and the scan seen working; open on the unit: the Wi-Fi's failure cases (a wrong key, none in
  range, two networks).
- **A small API on the module for home automation** (Home Assistant): the State record as JSON (the same schema,
  `docs/module/settings.md`), settings writes, play / pause / volume / source, with a credential of its own; the
  USB-only rule for settings relaxes then (`decisions.md`).
- **Setting up Wi-Fi without a computer**: the stock app's setup flow (JBConnect: the MCU's key combination, a setup
  network, the B&W app) is not supported by our OS; setting Wi-Fi over USB is the way. Smaller: a
  supplicant without the internal TLS library (PSK needs only SHA-1 / AES).
- **Power and heat**: the kernel's board init switches most clock gates off and `zd1-board up` turns the stock set
  back on (`dm870::clocks::Gates::STOCK_APP`); gates nothing here needs (LCD 17, Warp0 2 while idle, USB host 8, the
  AV ports' 3 until audio starts) could stay off (`docs/module/memory-map.md`, Clocks).
- **Idle power, what it saves**: the boot stub patches the kernel's idle loop to WFI (`linuxboot.rs`, `idle_wfi`;
  on the unit since `os.bcd` 515c689, 2026-10-30: playback, Warp0 and the network as before). Not measured: the
  module's power and temperature with it (the MCU's ADC4 / ADC5 against the days before).
- **Telnet after a module reboot** times out from the Mac until the module has sent the Mac a packet. Find out why
  (ARP?), or send a gratuitous ARP / one ping at boot.
- **The boot stub's UART1 output** is garbled after BL1 (another divisor): set UART1 up in the stub.
- **GPIO-17 "BIST activate"** (J2 pin 48, low-active, pulled up): what BL1/BL2 do when it is low at boot is not known
  (`docs/hardware/cr870-module.md`). Leave it alone.

## Streaming
- **AirPlay: groups with Apple's receivers** (`docs/streaming.md`, Synchronised playback): with an Apple TV and a
  MacBook in step by ear; open: realtime streams against the Apple TV (the 42.5 ms after the Mac's reported
  latency), a HomePod; AirPlay 1 on its NTP timeline; the output's ±0.5 ms steering band (ALSA's period-granular
  delay is the noise; a fractional trim of the AV PLL would follow the master without dropped frames).
- **Rates above 48 kHz**: on the module source the DSP's core runs at the CS2000's 44.1 kHz and the module's input
  goes through an ADAU1445 ASRC (a 48 kHz input plays at the right pitch with the CS2000 untouched [INF]), so a higher
  rate is converted down there; AirPlay never sends one. Snapcast turns anything but 44.1 kHz into 44.1 by linear
  interpolation on the ARM (it aliases, more so from 88.2/96 kHz); handing ALSA the stream's rate (snd-sulu takes
  32/44.1/48/96) would leave it to the ASRC, and 88.2 kHz, not in snd-sulu's list, would need a 2:1 decimator. 96 kHz
  through snd-sulu hasn't been tried.
- **AirPlay remote control, what is left**: the next key as a skip with a real podcast app (Podcasts on an iPhone:
  `the sender takes a skip instead` in `airplay.log`); DACP's `play` / `pause` with a real AirPlay 1 sender.
- **Pairing faster, what is left**: transient pair-setup's M3 takes 0.52 s (`shairplay` `crypto/mont.rs`, ~1.1 ms per
  3072-bit Montgomery multiplication, ~474 of them); a squaring of its own (252 of them are squarings) would save
  ~10 %. Pairing without a PIN stays transient for senders outside a home.
- **The Home app, what is left**: Siri and scenes through the Apple TV as the home hub; a way to forget the home
  when it was removed while the speaker didn't hear of it (its pairings then refuse a new setup: today only by
  removing `/data/zd1/airplay/peers` and `home`), e.g. a long ON/OFF gesture or a setting.
- **The receive path's cost**: with Warp0 decoding, a realtime stream still takes ~17 % of the ARM (null output):
  the kernel's UDP receive on Ethernet 5-9 % for 126 packets/s (`sulu_eth` block-moves every frame between SRAM rings
  and SDRAM), the receiver ~9 % (tokio, RTP, timing). Measure on Wi-Fi; profile the receiver.
- **The buffered stream's decryption** (ChaCha20-Poly1305 over TCP, ~4 % of the ARM) could go to Warp0 too, in the
  AAC image or as a job before the decode.
- **Spotify Connect** (`docs/streaming.md`): blocked by the audio keys Spotify refuses the test account
  (librespot-org/librespot#1649). With an account that gets them, or a way upstream: a whole session (the CDN
  download through the 1.5 MB window, AES-CTR, track changes, seek, volume, keys) and its CPU with the network side
  (estimated ~15-20 % with Warp0). Then: the credentials across boots (librespot's cache in `/data`); MP3-only files
  (some podcasts: nothing decodes them, they are skipped); AES-CTR on Warp0 (~2 % of the ARM); which TLS cipher the
  CDN picks (ChaCha20 would be cheaper than AES-GCM here); upstream's #1795 (a pick of a track in a list played
  another: `Failed to resolve index by Some(Uri(""))`, seen on the unit 2026-10-28).
- **AAC decoder against float references** when `module/codecs/aac` changes again: its output against Apple's
  AudioToolbox (`afconvert`) and FFmpeg's float `aac` decoder before rounding, so what's left is our error beyond
  16-bit rounding.
- **Upstream** the shairplay-rust, librespot and libmdns changes (`module/os/forks.md`; the librespot playback one is
  librespot#1799 already).
- **Sol owning the audio output** (an option, `docs/streaming.md`, Where the Warps fit): PCM written once, SuluDMA to
  AV port 2, resampling/DSP on Sol. Needs the port and the PTU FIFO driven without snd-sulu; saves little (the ALSA
  path is ~1.8 %).
- **Warp0 runtime** (`module/warp0/`): the cause of the first Warp0 bus hang (2026-10-24, before the pointer checks
  and the diagnosis existed: if one comes back, its log line and replay file are the start); hangs during a codec job
  with SuluDMA or Sol active, and on other addresses (not tried); ALAC faster (~300 k cycles a packet: 32-bit
  predictor sums, a word-wise bit reader); a Vorbis profile; ChaCha20 by hand.

## Updates and recovery
- **1 Mbaud loses ~9 % of the update's frames** (871 of 9922 sent again; 460800: 7), a third of the line's speed
  (61 KB/s of ~95). Where the bytes go is unknown (the guess: the module's UART FIFO overruns while the NAND is
  written). Worth it only if updates must get faster: the driver's overrun bit, JTAG, or a larger frame window if the
  losses come in bursts (`module/updater.md`).
- **Rewriting BL2** from a running image: the stock app's `fburn ebin 0 0xA0000 0x160000` + XModem over the module
  console (its y/n confirm never sees an answer over telnet). Untested.
- **The MAC back without the stock app**: BL2's serial menu "8 program MAC0" on the module console. Untested.
- **A NAND programmer image**: the spare-area layout and ECC are known (`module/boot-chain.md`); needs the chip's
  bad-block list and whatever the boot ROM expects of block 0.

## Emulator
Places where the emulator is known to differ from the unit; fix the model when one gets in the way.
- **A boot image written by BL2's XModem doesn't boot** (module in BL2, a boot image written to it over XModem): all 2077 blocks and the EOT acknowledged, then the BL1 stand-in finds "no bootable type-2 partition"; on the unit the same write boots [HW 2026-11-03]. BL2's NAND writes or the stand-in's partition table read differ from the unit's.
- **`sulu_eth` "tx DMA queue full" panic** under streaming load (about 1 run in 4 with several sessions in
  parallel), and reliably after a `MEMREADOOB` ioctl at boot (bisected: the ioctl alone; the NAND model has no IRQ).
  The panic is sulu_eth's count of pending block moves (priv +0x1478) reaching 7. Not understood. The unit did 65536
  OOB reads while streaming the NAND backup without it.
- **Sol model** (`CR870Sol.cs`) is KnOS's reference model, not the hardware (`module/warp.md` section 8). Fix before
  running a vendor Sol program in the emulator.
- No WILD core (its SRAM is modelled); NAND without bad blocks or bit errors.
- AV port 2 ctrl `On` stays 0 in emulation (live: 1); nothing seems to need it.
- Bridged networking (or mDNS out of the emulator), so a real Mac / iPhone / snapserver can reach the emulated
  module; listening to the emulated DSP output live.

## Tooling and project
- **Stereo, level-calibrated probe**: `usprobe` uses the MacBook's single mic and can't run while other audio plays.
- **`musictest.py sync`'s network-timeline figure** is off by the same ~0.5 s for both devices since senders may stream
  4 MB ahead (its reference assumes the first frame sent is the track's start).
- Ideas: `zemu run`'s steps against the real speaker (usprobe + module ping, with an amp-time budget); a
  "porting to your CR870 device" page.
