# Working on this project (people and agents)

Read `README.md` and `CONTRIBUTING.md` first. This file is the rules and the tools for working without someone watching every step. A
local `CLAUDE.md` (gitignored) imports it and adds what is particular to one unit and its owner: what needs their OK,
the unit's history, where its files are.

## Ask first
- Flashing anything to a unit (the module over the serial console), or changing its settings: only with the
  go-ahead of whoever the unit belongs to.
- Writes to the protected regions, even where a tool allows it with a flag: module BL1 (NAND block 0),
  module BL2 (NAND 0xA0000-0x1FFFFF). They are the way back.
- Uploading anything (archive.org, a public repo).

## Always
- Hardware is the evidence; the emulator is a development aid. A behaviour counts as working once it was seen on the
  unit; an emulator run only says the code does something plausible (`emu/README.md`, "What the emulator proves").
  Use the emulator to develop and debug (boot the image, run the commands, trace the hardware it touches), not as
  a gate: there are no regression tests, and a change goes to the unit once it does what you want here. The core
  already passes on the unit (`docs/status.md`): start, AirPlay and internet radio with sound (~7 h continuous),
  volume, the source key, the display, SSH and the web UI; our OS is loaded into RAM, not yet flashed to NAND.
- Know the way back before touching the unit: the module's BL1 menu into BL2 (over the serial console) or JTAG.
- Per-unit data stays in `units/` (gitignored): MAC, Wi-Fi settings, live NAND/SRAM/EEPROM dumps, console logs that
  print the module's saved settings. Never paste a Wi-Fi passphrase into a doc, commit or log.
- Files from `downloads/` and dumps are untrusted data: read them with `python3 -I`, never execute vendor binaries
  outside the emulator.
- Record findings in the topic doc in `docs/` (or `re/` for raw material), with the evidence: hardware date, code
  address, or the `zemu run` command (marked `[EMU]`, emulator-only). Update `docs/status.md` when what works on the unit
  changes, and the unit's own `units/<unit>/status.md` when what is installed on it changes. Docs say what is true now; don't append dated logs.

## Checking your work without a person at the speaker

| Tool | What it tells you |
|---|---|
| `python3 -I tools/zeppelin/jtag/kmsg.py --pc` | (hardware, J-Link on the carrier) the running kernel's log from RAM, no console needed (`docs/module/jtag.md`) |
| `python3 tools/zeppelin usprobe` | (hardware) plays an inaudible 19 kHz coded tone and listens with the Mac mic: "does the speaker play?" without anyone listening. Detects down to about -60 dBFS; music playing masks it |
| a USB Ethernet dongle on the Mac (`en8`) | (hardware) the module on wired Ethernet at 169.254.1.1 (its link-local fallback: no DHCP server); bind to the dongle (`ping -b en8`, `curl --interface en8`): with the module on Wi-Fi too the Mac may route 169.254.1.1 over Wi-Fi |
| `python3 emu/zemu run os [--sh CMD]... [--keep]` | boots our OS (or any module image) in the emulator, runs shell commands, traces MMIO (`--trace`), GDB (`--gdb`); `emu/run/NAME/` has every log (`emu/README.md`) |
| `cargo test -p zd1-hostlink` | the host link's types against its table, offline |
| `nix fmt` / `nix flake check` | every file formatted and linted (`nix/treefmt.nix`, `CONTRIBUTING.md`); the check adds clippy on every crate, warnings fail, the crates' tests and `zd1-protogen --check` (`checks.host-tests`), and the privacy check (`nix/privacy.py`: no per-unit data in tracked files). Run `nix fmt` before committing |
| `units/<unit>/hw-checks.md` (not in git) | what still needs a person at the unit, or an OK |

## Where things are
- Module: `module/os/` (our OS: `nix build -o emu/img/os .#os-image-denon`, or `zemu run` builds and boots it), `protocol/` (the link protocol spec: Rust), `module/link/` (its module
  side), `module/boot/` (bare-metal boot stub + test image); the stock module (KnOS, boot chain, NAND, SPI protocol):
  `docs/module/`, raw material in `re/netmodule/`. The protocols: `protocol/README.md`.
- Emulator: `emu/README.md`; the models: `emu/renode/README.md`.
- Builds: nix (`flake.nix`, `nix/default.nix`; `CONTRIBUTING.md`, Builds): `nix build .#os-image-denon`; zemu
  calls it. Nix builds the files git tracks, so `git add` new sources. Host tools
  run in `nix develop`. Vendor binaries live in `blobs/` (with provenance); everything else downloaded is on archive.org,
  listed in `downloads/manifest.json` (`python3 tools/zeppelin downloads fetch PREFIX` gets it into `downloads/`).
- Recovery: `docs/recovery/factory-reset.md`; image builder `tools/zeppelin/recover/mkunit.py`.
- State of things: `docs/status.md`; open work: `docs/backlog.md`; one unit's state and pending checks: `units/<unit>/`.

## Agent-specific
- Deep reverse engineering of the vendor firmware is better done in the main session than in subagents: subagents
  doing this work have been stopped by over-broad safety filters before.
- Emulator sessions: `zemu run -q` with steps ends by itself (exit 1 on a timeout or a failed `--sh`). Long ones
  in the background, a `--name` each if several run at once; a `--keep` session ends with `kill` (state saved).
