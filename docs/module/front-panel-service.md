# Front-panel service functions: access and updates without UART

Getting at an **unmodified** DSD-501 *without opening it or touching the module UART* turns out to have two levers.
**Lever 1** is the strong one, and the emulator confirms it: the stock module runs a BridgeCo **sds shell on the
network** (TCP 10000) that the **factory CnE enables by default** — reachable **unauthenticated**, with flash-burn,
firmware-update and CnE read/write commands. **Lever 2** is the stock **network update** mode, reachable through
front-panel key combos the stock **PIC** recognises. This page connects the dots across the already-documented pieces
and says honestly what is proven and what still has to be checked on a real unit.

This is the **no-hardware-access** counterpart to `docs/module/stock-reflash.md` (which pushes an image through the web
updater). The underlying mechanics are documented elsewhere and **not repeated** here:
- the key combinations themselves: `mcu-pic/docs/05-ablaeufe.md` §5.6 (boot-time and in-operation);
- the DPMS service sub-protocol: `mcu-pic/docs/04-weitere-schnittstellen.md`;
- the registers used (`0x45` CnE, `0x98`/`0x99`/`0x9A`/`0x9C`/`0x9D`/`0x9E`/`0xB3`): `mcu-pic/docs/03-modul-register.md`;
- the module's shell routing and telnet: `docs/protocol/spi-registers.md` (regs `0x75`/`0x76`/`0x77`) and
  `docs/protocol/host.md` (`0x0D Debug`).

All PIC-side behaviour below is **reconstructed from the stock V510 image and `difftest.py`-checked** against it
(`mcu-pic/`), so it reflects what the **stock PIC** does on a normal device. The **module-side** reaction is partly
seen on hardware, partly still to verify — flagged per item. Evidence tags: `docs/README.md`.

## Lever 1 — a network shell on the module (sds telnet, port 10000)

**The stock module exposes a BridgeCo *sds* shell on the network, and the factory CnE enables it by default.** This is
the single most valuable finding here, and it is **verified in the emulator `[EMU]`** (below) — stronger and simpler
than first assumed: it does **not** need the button combo.

**Factory CnE.** `[UartSwitch] TelnetShellEnable = '1'`, `TelnetShellPort = '8000'`;
`[CommunicationSettings] Shell = 'UART1'`, `TelnetPort_Obsolete = '10000'`, `HostController = 'SPI'`
(the last also independently confirms the register channel is SPI — `docs/module/pic-update.md`). The stock boot runs
`CommunicationSettingsService` **[ok]** and `TelnetShellService` **[ok]** `[HW]`.

**This is the factory value, not a leftover of our own dump.** Two reasons. (1) **Architecture:** runtime CnE changes
(a `set`, the web UI, or the PIC combo) are written to the separate **user-CnE NVRAM log at NAND 0x60000** (a different
format; `tools/zeppelin/fw/cneu_dump.py`), *not* to this factory **Attribute** namespace at 0x40000
(`[START_OF_ATTR_NAME_SPACE]`), which only the factory, a BL2 "CnE to factory default", or a `.bcd` install writes
(`docs/module/boot-chain.md`). The emulator NAND here carries **only** 0x40000; the 0x60000 user log is empty — so the
port opened from the factory attribute alone, with no runtime override in play. (2) **Independent unit:** the B&W
Zeppelin Air — a *different* device on the same BridgeCo platform, from the archive.org dump of the upstream zd1
project, **not this unit** — has the identical factory attributes (`TelnetShellEnable = '1'`, `TelnetShellPort =
'8000'`, `TelnetPort = '10000'`, `Shell = 'UART1'`, `HostController = 'SPI'`; `re/netmodule/cne_attr.txt`). So
`TelnetShellEnable = '1'` is a **BridgeCo factory default**, not an artefact of how this unit was read.

**Verified `[EMU]` (2026-12-30, `denon/tools/telnet_probe_emu.py`).** The stock app booted in Renode with this unit's
**factory CnE**, port 10000 forwarded over `usernet`. A plain TCP connect to port 10000 reaches an **unauthenticated**
BridgeCo shell — prompt `sds://>`, `help` lists the full command set, including **`get`/`set`** (read/write CnE),
**`fburn`** (flash burn), **`fu`** (FirmwareUpdate), **`filetransfer`**, **`flashtest`**, **`guard`**, `ls`/`cd`,
`iperf`. A negative-control boot with `Shell = 'UART1'` **unchanged** still had the port open — so the port is gated by
`TelnetShellEnable = '1'`, not by the `Shell` value.

```sh
# patches the factory CnE's Shell value, forwards 10000, boots the stock app, then TCP-probes the port:
python3 denon/tools/telnet_probe_emu.py --shell TELNET    # → RESULT: PORT_OPEN, sds://> prompt, help lists fburn/fu/...
python3 denon/tools/telnet_probe_emu.py --shell UART1     # negative control: port still open (TelnetShellEnable gates it)
```
Needs the Docker Renode image and the stock NAND dump (not in this repo), like `stock_play.py`.

```mermaid
flowchart LR
    C["factory CnE:<br/>TelnetShellEnable = 1"] --> T["TelnetShellService<br/>(sds shell, TCP 10000)"]
    T -->|"plain TCP, no login [EMU]"| A["network shell on the module<br/>— get/set, fburn, fu, filetransfer"]
    K["NetLink + WPS ×7 →<br/>Shell = TELNET"] -. "moves the PRIMARY console to telnet,<br/>mutes UART1 — not the port gate" .-> T
```

**What this gives.** On a stock device this shell is the **bootstrap for everything without UART**: read/change CnE
(`get`/`set`), flash an image (`fburn`), transfer files (`filetransfer`), dump the NAND (the read-only inject path in
the RE notes, `re/code-exec-nand.md`), stage our own OS — all over the network, no opening, no soldering.

**What the button combo actually does.** Holding **NetLink + WPS ×7** makes the PIC write
`CommunicationSettings/Shell = TELNET` (`mcu-pic/src/buttons.c`, mask `0x60`, counter `g8_3c63`). Per the emulator that
is **not** what opens the port (it is already open); it moves the **primary console** onto telnet and **mutes the
serial console**. Useful if `TelnetShellEnable` were ever `0`, or to redirect the main console — the way back is
`Shell = UART1` + reboot (`docs/recovery/dsd501-flashen.md`).

**Open — the one thing left to confirm on a real unit (trivial, no opening):** connect to port **10000** (and **8000**,
the configured `TelnetShellPort`) on a stock device's IP and confirm the `sds://>` shell answers unauthenticated. The
emulator exposes it over `usernet`; a real unit must bind it to the Wi-Fi/Ethernet interface for this to work off-box.
(That `TelnetShellEnable = '1'` is the factory default is already supported by the CnE architecture and the matching
Zeppelin-Air attributes above, so this is really just the network-binding check.)

## Lever 2 — trigger a network update (DPMS / Develop mode)

**PIC side `[RE]`.** Held **at power-on**: *Vol-up* → **DPMS mode**, *Play + Vol-up* → **Develop mode** (`system.c`
→ `menu_dpms_mode()` / `menu_develop_mode()` → `fw_update_start()`; Develop sets `g8_3826 = 1`). The PIC then hands the
module, over registers `0x98`/`0x99`/`0x9A`, a **product id** (`000300080000`), a **password** (`nhtzdmxZ`) and a
**server URL**, and drives the download through `0xB3`/`0x9C`/`0x9D`/`0x9E` (`mcu-pic/src/netupdate.c`,
`mcu-pic/docs/05-ablaeufe.md` §5.7). The **module** resolves that URL, fetches an XML list and from it the firmware.
**Develop mode selects the *second* URL** (`0x3b9b` instead of `0x3b74`). There is also a full **DPMS service
sub-protocol** behind this (`EnterBSL`, `Login`, `DownloadUpdateData`, `StartModuleUpdate`, `StartUARTDownload`,
`VerifyMCU`) — `mcu-pic/docs/04-weitere-schnittstellen.md`.

```mermaid
sequenceDiagram
    participant U as Front panel (at power-on)
    participant P as stock PIC
    participant M as stock module
    participant SRV as update server
    U->>P: hold Vol-up (DPMS) / Play+Vol-up (Develop)
    P->>M: reg 0x98 PID, 0x99 PWD, 0x9A URL  (Develop → 2nd URL)
    P->>M: reg 0xB3 update command
    M->>SRV: resolve URL, GET firmware index (XML)
    SRV-->>M: list → firmware file
    M->>M: install (module .bcd into NAND; PIC part per 0x9F/UART)
```

**The catch — where it points.** The servers come from the factory CnE `[FirmwareDownload]` section:
`FirmwareIndexPage = http://www.bridgeco-jukeblox.net/download/index.xml` and
`EmergencyFirmwareUrl = https://firmware.denon.jp/firminfo_emg.php`, with `ProductId = 000300080000` /
`ProductPWD = nhtzdmxZ` — the **same PID/PWD the PIC sends** over `0x98`/`0x99`. The file server `firmware2.denon.jp` is
dead, but the **info server `firmware.denon.jp` still answers** with Basic-Auth (`ProductId:ProductPWD`) and serves the
real PIC image (`firmware/machbarkeit-und-roadmap.md` §8). (In our PIC reconstruction the URL buffers `0x3b74`/`0x3b9b`
are not even filled — that corner is incomplete; on the stock PIC they hold these hostnames.) To make this fetch from
**our** server, without UART, two levers exist:
- **DNS redirect** a Denon/BridgeCo update hostname on the LAN (the module does its own DNS + HTTP) — nothing on the
  device changes; or
- set the module CnE keys **`EmergencyFirmwareUrl`/`FirmwareIndexPage`** to our server — e.g. through the Lever-1
  telnet shell's `set` command.

Either way the **acceptance gap from `docs/module/stock-reflash.md` still applies**: the running stock updater must
accept our self-built image (CRC32 only, no signature — `docs/module/vendor-update-format.md` — but version/HWID
handling and the `mcu_len = 0` hang are unverified in situ).

## What is proven, what is open

| Statement | Status |
|---|---|
| The factory CnE has `TelnetShellEnable = '1'`; the stock app opens an **unauthenticated sds shell on TCP 10000** with `get`/`set`/`fburn`/`fu`/`filetransfer` | **`[EMU]`** 2026-12-30, `denon/tools/telnet_probe_emu.py` (both `Shell=TELNET` and the `Shell=UART1` control had the port open) |
| `TelnetShellEnable = '1'` is the **factory default**, not a runtime override (those go to the user-CnE log at 0x60000, empty in the test); the B&W Zeppelin Air's factory CnE matches | `[RE]` two independent units + CnE architecture (`re/netmodule/cne_attr.txt`, `cneu_dump.py`, `boot-chain.md`) |
| The stock module runs `CommunicationSettingsService` and `TelnetShellService` | `[HW]`, real stock boot log |
| The key combos set `Shell = TELNET` / enter DPMS/Develop and send PID/PWD/URL + `0xB3` to the module | `[RE]`, stock V510, `difftest.py`-checked (`mcu-pic/`) |
| The module supports a telnet shell and its routing (regs `0x75`/`0x76`) | `[HW]`, `docs/protocol/spi-registers.md` |
| That the port is reachable on a **real** unit's Wi-Fi/Ethernet interface (the emulator exposes it over `usernet`) | **Open** — one `nc <ip> 10000`/`8000` on a stock unit |
| That the module performs the DPMS network fetch from a PIC-supplied URL and installs | **Open** — emulator test next (Lever 2) |
| That our self-built image clears the stock updater's in-situ checks | **Open** — the `stock-reflash.md` acceptance gap |

`[RE]` reconstructed/vendor code, `[HW]` seen on the unit, `[EMU]` seen only in the emulator, **Open** not yet shown
(`docs/README.md`, Evidence tags). The `[EMU]` shell result means the stock code opens the port against our models; a
real unit must still bind it to its network interface (the one Open row above).

## How to verify next (no soldering)

1. **Lever 1 on a stock unit (trivial):** `nc <device-ip> 10000` (and `8000`) — if the `sds://>` shell answers, Lever 1
   is `[HW]`. Needs a stock unit on the LAN; this project's own unit already runs the new OS.
2. **Lever 2 in the emulator** (`emu/README.md`, `denon/tools/stock_play.py`): feed the module a PID/PWD/URL
   (`0x98`/`0x99`/`0x9A`) pointing at a local HTTP server and watch whether it fetches — turning the DPMS-fetch "Open"
   row into `[EMU]`.
3. **Lever 2 on a stock unit:** DPMS/Develop at power-on with the Denon update hostname redirected to a local server
   (`[HW]`). Note Lever 1's shell already offers `fburn`/`filetransfer`, so a reflash may not need the DPMS server at
   all — that path is the simpler one to pursue next.

## See also
- `docs/recovery/factory-reset.md` — recovery without an external UART: which tiers need the console, and the stock-PIC
  limit (it can command a healthy app into BL2, but cannot rescue a hung one)
- `docs/module/stock-reflash.md` — the web-updater path and the shared acceptance gap
- `docs/module/pic-update.md` — the PIC half of an update (the `0x9F`/UART transfer, the live-channel hardware finding)
- `docs/module/vendor-update-format.md` — the container and the MCU image validation (no signature)
- `mcu-pic/docs/05-ablaeufe.md` §5.6 / §5.7, `mcu-pic/docs/04-weitere-schnittstellen.md` — the PIC-side detail
- `docs/protocol/spi-registers.md`, `docs/protocol/host.md` — the register link, shell routing and debug services
