# Reflashing a stock Denon without opening it

**The goal.** Put new firmware on an **unmodified** DSD-501 the way the vendor did — through the stock module's own
**web updater**, by uploading one file over the network. **No opening, no soldering, no UART.** This is a *different*
path from how this port is installed today (a bare `.bcd` over the serial BL2/TFTP menu, which needs the module
console opened once — README, "Aufs Gerät bringen"). It is the harder, more valuable path, and it is **largely
understood and reproduced; one gap remains.**

This page is the map. The pieces live in:
- `docs/module/vendor-update-format.md` — the container `.fw` and the MCU image validation (format, CRC, no signature);
- `docs/module/pic-update.md` — how the PIC half is pushed over the chip-to-chip links, and the hardware finding;
- `docs/module/boot-chain.md` — the `.bcd` module image, BL2's check, the NAND layout;
- `emu/tools/stock_update_sim.py` — the whole update, modelled and verified byte-exact.

Tags and evidence conventions: `docs/README.md`.

## The idea

The vendor update is **one container** (`.fw`) carrying **two parts**: the module image (`.bcd`) and the MCU/PIC image.
The stock module app's web updater (`FwUpdater`) takes it over `POST /goform/formPostHandler`, checks a CRC32, then
installs each part. There is **no signature** anywhere on the flash path (`vendor-update-format.md`) — so a
container we build ourselves, from a stock-shaped module `.bcd` and the PIC image, is *structurally* acceptable.

```mermaid
flowchart TD
    U["Owner: upload one .fw over the LAN<br/>(stock web UI, no opening)"] --> FW["vendor container .fw<br/>32-B header + CRC32, no signature"]
    FW --> C{"FwUpdater<br/>unwrap + CRC gate"}
    C -->|"section 1: bCoD"| BCD["module .bcd → staged into NAND<br/>the way BL2's flasher writes it"]
    C -->|"section 2: host/MCU"| PIC["PIC image → pushed to the PIC<br/>(reg 0x9F control + UART bulk)"]
    BCD --> OK1["module app updated"]
    PIC --> OK2["PIC staged → bootflag → jump → bootloader copies"]
```

Reproduced offline by `emu/tools/stock_update_sim.py`: it builds the `.fw` from the two parts, checks the container
CRC, stages the **module part** into a NAND image exactly as BL2's flasher does (`bcd.install`), pushes the **PIC
part** over the `0x9F`/UART protocol (`pic_update_sim`), and verifies both land byte-exact.

## What is solved

| Layer | Result | Evidence |
|---|---|---|
| **Container `.fw`** — build it, wrap/unwrap, CRC | `tools/zeppelin image` builds a `.fw` that is **byte-identical** to a real BridgeCo `.fw` (extract → create round-trips) | `[RE]` + verified, `vendor-update-format.md` |
| **No signature gate** — own/modified images are installable | CRC32 only on the container; `.bcd` check has no signature; MCU image is checksum + block-repetition only | `[RE]`, `vendor-update-format.md` ("Validation & crypto") |
| **Module `.bcd` install into NAND** | `bcdinstall.py` writes a `.bcd` into NAND **byte-exact against a real BL2 burn**; this is the verified install `stock_update_sim` uses | `[HW]`-anchored, `docs/module/boot-chain.md` |
| **PIC transfer** — pull/push, staging, finalize | our reconstruction of **both** ends reassembles the image byte-exact and would stage + jump; the Renode run (`pic_flash_emu.py`) agrees with the offline sim | `[RE]` + `[EMU]`, `docs/module/pic-update.md` |
| **The live register channel is SPI** (not the app's dead `UartService`) | stock boot log: UART register transport fails, SPI selected, `RemoteRegCtrldFileTransferService` up | `[HW]`, `docs/module/pic-update.md` |

## The remaining gap

Everything above is **format and protocol**, checked for self-consistency and (for the `.fw` layout and the `.bcd`
burn) byte-exact against real artifacts. What is **not** proven, because this port keeps the stock PIC and never runs
the stock ARM binary against a real server:

1. **Acceptance by the real stock updater.** That our self-built container clears every check the running `FwUpdater`
   applies in situ — not just the CRC we can reproduce, but version/HWID handling and the `mcu_len = 0` hang trap
   (`vendor-update-format.md`) — has not been exercised against the stock app in Renode (this environment has no
   nix/Renode to build and boot the stock image) or on a unit.
2. **The PIC push on real hardware.** Which module peripheral actually sends the bulk, and whether a real stock PIC
   accepts and boots an image delivered this way, is open — the module-side sender is Thumb code outside the
   decompiler's reach and no live UART capture exists (`docs/module/pic-update.md`, the hardware finding).

In short: **the recipe is reconstructed and internally byte-exact; the last mile is running it against a real stock
updater and a real PIC.** None of this is on the critical path for the current port, which installs over BL2/TFTP and
leaves the PIC alone — this strand is groundwork for making a future update *installable on a stock unit without any
hardware access*.

## Try the model

```sh
# build the .fw from the stock parts and run the whole update (module + PIC), all byte-checked:
python3 -I emu/tools/stock_update_sim.py --bcd app_DMP.bcd --pic 501app_conv_div0002.bin
python3 -I emu/tools/stock_update_sim.py --fw complete.fw                 # a prebuilt container
python3 -I emu/tools/stock_update_sim.py --bcd … --pic … --nand N         # also run bcd.install, verify each section

# just the PIC half, over real Renode UART + SPI (needs the Docker Renode image):
python3 denon/tools/pic_flash_emu.py --image 501app_conv_div0002.bin
```

The module `.bcd` (`app_DMP.bcd`) and the PIC image (`501app_conv_div0002.bin`) are **vendor firmware, not in this
repo** — pass their paths. A PASS means the container, the module install and the PIC transfer are internally
consistent and byte-exact; it is **not** a claim about the real unit (`emu/README.md`, "What the emulator proves").

## A second, hardware-free lever

Reflashing through the web updater (above) still needs the image uploaded somehow. A **front-panel** path exists that
needs no UART and no PC-side upload at all: the stock PIC's service key combos can **unlock a network shell on the
module** (`Shell = TELNET`) and **trigger a network update** (DPMS/Develop at power-on, the module fetching from a
server URL the PIC supplies). That is the no-hardware-access counterpart to this page — proven on the PIC side, module
reaction partly seen on hardware, end-to-end still to verify. See **`docs/module/front-panel-service.md`**.

## See also
- `docs/module/front-panel-service.md` — the no-UART front-panel service levers (telnet unlock, DPMS/Develop update)
- `docs/module/vendor-update-format.md` — the container, the section parser, the MCU image validation
- `docs/module/pic-update.md` — the PIC half in detail, the two channels, the hardware finding, the emulator run
- `docs/module/boot-chain.md` — the `.bcd` image and the NAND install
- `docs/module/updater.md` — this port's own (network, with rollback) updater, the path actually in use
- `emu/README.md` — `stock_update_sim.py`, `pic_flash_emu.py`, `pic_update_sim.py`
