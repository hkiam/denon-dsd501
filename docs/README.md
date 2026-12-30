# Documentation

What is true now, with the evidence. Start with `status.md`.

**State and work**
- `status.md`: what is on the unit, what works there, what is emulator-only, what is not done, known problems
- `backlog.md`: open work
- `decisions.md`: why things are the way they are
- `security.md`: what we defend (no fire, no botnet), the line between the module and the MCU, what is accepted
- `glossary.md`

**Hardware**
- `hardware/cr870-module.md`: the network module and its 120-pin connector
- `hardware/wiring.md`: what connects to what between the boards

**Board-to-board protocol**
- `protocol/spi-registers.md`: the register protocol, both sides, and the stock MCU's handling
- `protocol/registers.md`: the registers our code uses (generated from `protocol/spi/src/spec.rs`)
- `protocol/sequences.md`: power-up, AirPlay, source switching, BL2, telnet, shutdown

**Host to MCU (USB, the network)**
- `protocol/host.md`: the host link's messages (generated from `protocol/host/src/lib.rs`)
- `protocol/net.md`: the same messages over the network: the WebSocket to our module OS, the Noise session, pairing,
  what travels, the signed system update

**Network module**
- `module/boot-chain.md`: boot ROM → BL1 → BL2 / app, NAND layout and ECC, image formats, PersParam
- `module/memory-map.md`: memory, peripherals, IRQs, GPIO, DMA, audio out, Wi-Fi
- `module/knos.md`: the stock firmware and its shell
- `module/linux.md`: Linux on the module: how it boots, what works
- `module/jtag.md`: the module over JTAG
- `module/storage.md`: our OS on the NAND: partitions, the system and data partitions
- `module/settings.md`: the speaker's settings (name, Wi-Fi, receivers)
- `module/updater.md`: updating both boards (over USB; over the network: `protocol/net.md`): the flows, the design,
  what was measured (start here)
- `module/vendor-update-format.md`: the Denon web-updater container (`bCoD`/`host` sections) and the MCU/PIC firmware
  update (`DM850IMG` vs `DM850BL` → bootloader preserved); why this port uses the bare-`.bcd` TFTP route instead
- `module/pic-update.md`: updating the PIC over the chip-to-chip links — the two channels (register control, UART
  bulk), no separate "enter bootloader" command, the hardware finding that the app's UART service is dead (SPI is the
  live channel), and the emulator reproduction
- `module/stock-reflash.md`: the goal of reflashing a **stock** Denon through the web updater without opening it — what
  is solved (container byte-identical, no signature, `.bcd` install byte-exact, PIC transfer modelled) and the gap left
- `module/front-panel-service.md`: the stock front-panel service functions as a **no-UART** lever — a key combo that
  unlocks a network shell on the module (`Shell = TELNET`), and the DPMS/Develop power-on update mode; proven PIC side,
  module reaction partly `[HW]`, end-to-end still to verify
- `module/warp.md`: the Warp MIPS coprocessors and the Sol DSP; our Warp0 runtime: `../module/warp0/README.md`

**Streaming**
- `streaming.md`: AirPlay, Snapcast and Spotify Connect on the module: what they cost, how playback stays in sync,
  the Spotify bridge, where the Warps fit; the receivers themselves: `../module/os/README.md`

**Recovery**
- `recovery/factory-reset.md`: back to factory from any brick

The emulator: `../emu/README.md`.

> **About `re/…` references.** Many docs below cite raw reverse-engineering material under `re/` (decompiler exports,
> the Wi-Fi/DMA notes, the Nokia analysis, shell and register dumps, JTAG and probe traces). That tree is **not part
> of this repository** — it is vendor-firmware-derived material and lives in the upstream **[zd1](https://github.com/pawlowskialex/zd1)**
> project, where this port originated. Any `re/…` path in these docs refers there; it is a citation of evidence, not a
> file in this repo.

## Evidence tags

| Tag | Means |
|---|---|
| **[HW]** | measured or seen on our unit (the date where it matters) |
| **[RE]** | read from vendor code (an address where it helps) |
| **[EMU]** | seen only in the emulator: plausible, not confirmed |
| **[INF]** | inferred, untested; the text says how strong |

A claim that has been seen on the unit is [HW] even if it was found by reading code first. Where hardware and the
emulator disagree, the hardware is right and the emulator gets fixed. Older notes contain conclusions that were later corrected;
these docs supersede them.
