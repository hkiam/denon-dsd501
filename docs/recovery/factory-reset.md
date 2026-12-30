# Module factory recovery

Goal: bring the module back to factory-fresh from any brick: stock module firmware, factory configuration,
no user settings (it comes up unconfigured, like new). Everything that is per unit is rebuilt from the **MAC address**
(label on the unit, or a backup). Two cases:
1. **The module's bootloaders are intact** (the common case): everything else may be broken.
2. **Total brick**: the NAND wiped. A programmer puts the images back, then case 1.

Every tier was rehearsed in the emulator [EMU], from the factory images of a test unit (an emulator
result here is a plausibility check, nothing more). The Status column says
which have been done on the unit. **Don't write to a real unit without its owner's
OK.**

## What is per unit

| Part | Factory state | Rebuilt by |
|---|---|---|
| NAND block 0, BL1 | `blobs/zd1/module/bl1.enc` | a programmer only |
| NAND 0x20000 PersParam | factory records + **the MAC** (`persparam.py --factory MAC`) | **BL2 rebuilds the defaults** (MAC 0) when it's blank [EMU]; then the MAC goes back (below) |
| NAND 0x40000 factory CnE | `.bcd` section 1 | BL2 "update image & CnE" |
| NAND 0x60000-0xA0000 user settings | erased | BL2 resets them on every update |
| NAND 0xA0000 BL2 | `blobs/zd1/module/bl2.bin` | open (below) |
| NAND 0x240000 app, 0xC40000 resources | `.bcd` sections 0 and 2 | BL2's web updater |

`python3 tools/zeppelin mkunit --mac EC:66:D1:xx:xx:xx --out units/<unit>/factory` writes the module image for one
unit: `nand.bin` (logical) and `manifest.json`. The output contains the MAC: keep it in `units/`.

## Case 1: tiers (the module's bootloaders intact)

| Broken | Recovery | Status |
|---|---|---|
| module image, anything (corrupt, erased, hangs, boot-loops) | over the module console, BL1's serial menu over USART1, option 4 → BL2 → install the stock `.bcd` with BL2's web updater | **unit** (2026-10-23; the serial menu 2026-11-02) |
| module image hangs, the image answers SPI | HCR 0x21 → BL2 → install | **unit** (both) |
| module image, with JTAG on the carrier | the BL2 mailbox over JTAG + a PA17 reset pulse (`docs/module/jtag.md`) → install | **unit** |
| module app corrupt / erased | the stock preloader's checksum fails / BL1 finds no valid app → BL2 by itself → install | EMU |
| PersParam + app | BL2 (any path above) rebuilds the PersParam defaults → install → the MAC back | EMU |
| PersParam only, app intact | the stock app boot-loops before its SPI link is up (~49 resets in 150 s), so HCR can't reach it; BL1's serial menu works because BL1 runs first [INF] | EMU |
| BL2, app intact | candidate: the stock app's `fburn ebin 0 0xA0000 0x160000` + XModem of `blobs/zd1/module/bl2.bin` over the module console (over telnet the y/n confirm never sees the answer) | **open** |
| BL1 | programmer | case 2 |

**Installing the module image**: get the module into BL2 (any path above), then BL2's web updater on the wired link
writes it. BL2 tries DHCP first and answers at 169.254.1.1 only minutes later on a link without a DHCP server.

**The MAC back** with the stock module app running: enable the app's telnet shell (set registers 0x75 / 0x76,
`docs/protocol/sequences.md`), then over it:
```
python3 tools/zeppelin knos --host <module ip> 'persparam wrb MAC0 0xec66d1xxxxxx' 'persparam wrb DTCV 0x01000000' 'persparam check'
```
(`persparam wr DTCV 1` stores 20 bytes: use `wrb`.) Then power-cycle the module. Untested alternative without the
app: BL2's serial menu "8 program MAC0" on the module console.

## Recovery without an external UART

The tiers above, seen through one question: **does it need the module's serial console opened up?** The recovery mode
itself — **BL2 — is network-capable on its own**: it brings up wired Ethernet (DHCP, else link-local `169.254.1.1`
after a few minutes), a **web updater on port 80 with no authentication**, and a TFTP server
(`docs/module/boot-chain.md`, BL2). It is a **passive server**: it waits to be flashed; it does **not** hunt for a TFTP
server or net-boot by itself. So the only question is how to reach BL2 without the console.

```mermaid
flowchart TD
    X["module firmware broken"] --> Q1{"app partition corrupt/erased?<br/>(bad MetaInfo/CRC/checksum)"}
    Q1 -->|yes| AUTO["preloader / BL1 → BL2 by itself  [EMU]"]
    Q1 -->|"no — valid but hangs / boot-loops"| Q2{"image still<br/>answers SPI?"}
    Q2 -->|yes| HCR["HCR 0x21 → BL2  [HW]"]
    Q2 -->|no| Q3{"can the MCU drive<br/>BL1's menu? (Module ESC)"}
    Q3 -->|"our MCU firmware: yes"| ESC["MCU drives BL1 menu → BL2  [HW]"]
    Q3 -->|"stock PIC: no"| UART["external UART (BL1 menu) or JTAG<br/>— the last resort  [HW]"]
    AUTO --> NET["BL2 web updater / TFTP over wired LAN — no UART"]
    HCR --> NET
    ESC --> NET
```

- **App corrupt or erased** → BL1 / the preloader falls to BL2 by itself (`docs/module/boot-chain.md`, Stages 1-2 and
  "Getting into BL2") — fully automatic, no UART, no MCU. `[EMU]`
- **App valid but hangs** → **no** automatic fallback (`boot-chain.md`: "a valid image that hangs does not"). It needs an
  active nudge into BL2: **HCR 0x21** while the image still serves SPI `[HW]`, or the **MCU driving BL1's menu over the
  internal link** ("Module ESC", `boot-chain.md`) `[HW]` — neither needs an external UART.

**The stock-PIC limit.** The stock PIC can push a **healthy** module app into BL2 over SPI
(`reg_write(0x28, 0x23, 0x20)` = DPMS_EnterBSL, `mcu-pic/src/console.c`, `menu_update.c`; also reachable from the
DPMS/Develop front-panel mode, `docs/module/front-panel-service.md`). But it **cannot rescue a hung app**: its only
hardware action is a module reset (`module_power_cycle()`, `mcu-pic/src/link.c`), which reboots to the **same** app — it
never sends BL1's boot-window escape, and there is no "Module ESC" in the stock PIC. So with **stock** firmware that is
valid-but-hung and no longer answering SPI, the **external UART (BL1 serial menu) or JTAG is the last resort**. `[RE]`

**Our port is better here.** The installed firmware has slot A/B + the rescue (the MCU confirms a slot by its readiness
and falls back otherwise, `docs/module/storage.md`), the network update with automatic rollback
(`docs/module/updater.md`, confirmed on the unit), and our MCU firmware does HCR 0x21 / Module ESC — so the
valid-but-hung case is covered without UART as long as the MCU runs.

## Case 2: total brick (programmer)
Writing mkunit's image into the emulator's backing file boots the module to stock with the unit's MAC [EMU]. Nothing of this has been done on hardware. What it needs:
- **Module NAND** with a TSOP48 programmer: `nand.bin` is logical. A chip image needs the chip's bad-block list (ours
  ends at 0x07FDFFFF: one block less than nominal), the spare layout (3-byte Hamming per 512 B in four 12-byte slots
  at spare 0x10-0x3F, `docs/module/boot-chain.md`) and whatever the boot ROM expects of block 0. The emulator's NAND
  synthesizes spare areas for a logical image (`emu/README.md`), so trying a chip image there first needs a model
  that takes one as it is.
