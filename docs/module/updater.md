# Updating the speaker

How the module OS gets a new system and, when it changes, a new boot image. Once our OS runs, the system updates over
the network, signed (`docs/protocol/net.md`); the boot image (the vendor app partition) is read-only to Linux, so it
goes in through BL2 or the bootloader's relay. The design, what has been measured on the unit, and what is open.
Tags: `docs/README.md`.

The Denon DSD-501's own update path is `denon/tools/dev.py IP update` and the web UI (`denon/README.md`), which write
the module storage model described below.

The **vendor's** update format (the Denon web-updater container and its MCU/PIC firmware update) is a separate topic:
`docs/module/vendor-update-format.md`. This port does not use it — it installs the module OS as a bare `.bcd` over BL2's
TFTP menu and keeps the stock MCU.

## The flows

| What | Route |
|---|---|
| **module: the system** (routine) | the system image into the slot that doesn't run, started once on trial; ready makes it the good slot, a failed trial falls back (`docs/module/storage.md`, The boot) |
| **module's system over the network** | a signed image to our OS (`SystemUpdate`, `docs/protocol/net.md`), written into the slot that doesn't run as it comes, then started once on trial; allowed by ON/OFF held 5 s [HW 2026-11-19, 2026-11-20] |
| **module: stub, kernel or rescue** (the boot image differs from the one the module started from: State's `boot`) | the new `os.bcd` through the bootloader's relay or BL2's web updater; `/data` stays; our firmware started again, and the new boot image's rescue installs itself into the slot that isn't the good one and is started once (`docs/module/storage.md`) |
| **a boot image that differs, over Ethernet** (a speaker updated over the network alone) | BL2's web updater on the module's Ethernet takes `os-V.bcd`, burns it and resets the module; at our OS's first boot the new boot image's rescue installs itself into a slot. BL2's update writes a fresh header over the user settings (ours are in `/data`, which stays) [EMU 2026-11-27] |
| BL2 broken | BL1's menu 1 ("Download Bootloader Level 2"), XModem over the UART bridge (`blobs/zd1/module/bl2.bin`, 799 KB); untested anywhere; writes a protected region: the unit owner's OK each time |
| BL1 broken | JTAG (`docs/module/jtag.md`); none of our tools writes BL1 |

## Our updater: the design

The app partition (vendor format: BL1 checks MetaInfo and CRCs, the vendor's NAND ECC) stays as it is and changes
rarely. Everything that changes often lives in **system slots** on our own MTD partitions, which Linux can write.
How the module boots from them: `docs/module/storage.md` (The boot).

```
app partition (BL2 / relay only): boot stub + the kernel (deflated) + the system as the RESCUE initramfs (6.6 MB of 10 MB)
      stub: asks the MCU (reg 0xC4) -> root=/dev/mtdblock1|2 (a slot), the rescue, or the rescue to install itself
NAND 32-64 MB  system-a  (mtd1)    a whole root: busybox, zd1, /etc, /usr
NAND 64-96 MB  system-b  (mtd2)
NAND 96-128 MB data      (mtd3)    settings
MCU EEPROM: the good slot, a slot to try once, the boot image last seen; RAM: the boots that failed since the last ready
```

The module system update, over the module OS: `zd1-update` (`module/os/apps/zd1-update`; the rescue is the same
system) erases the slot that doesn't run, inflates and unpacks the image as the bytes come, reads the gzip stream to
its end (its CRC), checks the SHA-256 of everything, then writes the stamp (`VERSION SHA256[:12] LENGTH`, the version
from the image's `usr/lib/os-release`). `zd1-linkd` runs one update at a time. The slot is then started once on trial
(`Boot` TRY the slot with `restart`): ready makes it the good slot; a boot that doesn't get there (a panic restarting
the module, or no ready in 90 s) gives the old one back (`storage.md`).

## On the unit
- **The slots**: an empty speaker's first boot (then A and B failing, the rescue; since 75370da the rescue installing
  itself at once), a slot started on trial and confirmed, each update since into the slot that doesn't run
  (`storage.md`) [HW 2026-10-26 on]. A trial that fails and falls back [HW 2026-11-20: a network update whose init
  exits, back on the good slot in 55 s].
- **On the Denon** the slot choice is software, not the MCU (stock PIC, no MCU watchdog): the rescue always boots and
  `init` picks the slot (`plan.rs`/`enter.rs`, switch_root), the `confirm` service makes it good, an unconfirmed trial
  is marked failed on the next boot and the good slot runs again. A full network update with rollback was run on the
  actual Denon over `dev.py IP update` [HW 2026-12-29]: a good image into slot A confirmed (`good=a`); then a poison
  image (identical system, only `/sbin/init` replaced by `exit 1`) into slot B — its trial boot panicked
  (`panic=10`), the device rebooted and fell back to A (`good=a`, `failed=b start`, all services up).
- **The `.bcd`** is 6.6 MB (the stub, the kernel deflated, the system as the rescue; 2 MB with the barebones rescue
  of before 2026-11-19); the stub's inflate takes 2717 ms on the unit (D-cache off; 399 ms in the emulator).
- **BL2's paths, for recovery**: the relay (9 MB in 382 s, 23.4 KB/s; the 6.6 MB `os.bcd` in ~5 min). BL2's serial
  XModem (its menu's 1 and 2 over the module's console; ~14 min for 9 MB at 115200) is untested on the unit; in the
  emulator our `os.bcd` went through it whole (2076 blocks ACKed, "download passed"; 2026-11-02), then BL2 said "Data
  not encrypted" and went back to its menu without burning it: the app partition untouched, only the CnE blocks
  (0x60000, 0x80000) written [EMU]. So for our images BL2's serial menu is no way back unless the unit's BL2 does
  otherwise; its web updater and the relay are. **BL2 erases the app partition the moment a download starts**: never
  stop one midway.
- **The first boot after a `.bcd` install** fills the partitions (~46-61 s to `[os] up`). After a BL2 web burn BL2
  resets the module itself: don't power-cycle it.

## Where things are
- Protocol: `protocol/host/src/lib.rs` (`Update`, `UpdateStatus`, `Boot`), regenerate with
  `cargo run --manifest-path protocol/gen/Cargo.toml` (`nix develop`); the SPI registers in
  `protocol/spi/src/spec.rs` (`BOOT` 0xC4, `UPDATE` 0xC5, HCR values).
- Module OS: `module/os/` (`os.toml`, `assemble.py`, `apps/zd1-init` (PID 1, the rescue's `self-install`),
  `apps/zd1-slot`, `apps/zd1-update`, `apps/zd1-linkd`, `apps/zd1-netd` (the update over the network)); the stub
  `module/boot/src/bin/linuxboot.rs`.
- The unit: `units/<unit>/status.md` (not in git). Images: `units/<unit>/module/images/`.

## Working notes for the next agent
- Slot tests in the emulator: `zemu run os --nand --nand-image emu/run/PREV/nand.bin` boots the previous run's NAND
  through BL1 (without `--nand` it is the dev boot: no slots). A NAND written by `emu/tools/bcdinstall.py` over a
  previous run's keeps that run's `nand.bin.oob`, whose app pages then fail BL1's ECC (BL2 starts): give the app
  region the spare bytes BL2 would leave (`tools/zeppelin/nand/ecc.py` `calc`, as `CR870_NAND.Load` does) or drop
  the `.oob` (then the data partition's JFFS2 doesn't read back).
- The kernel's console level is 1 by itself; init sets 7 in the system and the rescue (the MCU logs the UART);
  `zd1-update` sets 1 while it holds the line and puts the old level back.
- JTAG (`docs/module/jtag.md`): inside `catch { }` OpenOCD swallows `mdw` output: `echo [capture {mdw phys A N}]`;
  always `resume` in the same session. The reference dumps in `re/netmodule/jtag/`.
- Flashing a board needs the unit owner's OK (`AGENTS.md`); the amp is allowed from every boot, so keep sound
  short. Commit before a flash so the version stamps name a commit.
