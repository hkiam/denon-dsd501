# The Denon web updater: container and MCU firmware

How the **vendor's** own update path is wrapped, and how it updates the system MCU (PIC). This is the layer *around* a
plain `.bcd`: the `.bcd` image itself, BL2's check and the NAND layout are in `docs/module/boot-chain.md`; our own
slot updater is in `docs/module/updater.md`. The MCU link it rides on is `docs/protocol/host.md`. Tags: `docs/README.md`.

**Why this is here even though we don't use it.** This port keeps the **stock MCU** and installs the module OS as a
**bare `.bcd` over BL2's TFTP menu** (`docs/recovery/dsd501-flashen.md`), so none of the container/MCU machinery below
is on the critical path. It is documented because it answers two recurring questions: *could we go through the web
updater instead* (no, see below), and *does a vendor update touch the MCU bootloader* (no — the application and the
bootloader are separate targets). All findings are from the BL2 stage-2 code (`[RE]`, base 0x60008000, the same base
as `boot-chain.md`); cross-checks from the app image are `docs/protocol/host.md`.

## Two routes, two formats

| | BL2 TFTP menu `e` (what we use) | Web updater / `FwUpdater` |
|---|---|---|
| Input | **bare `.bcd`** (starts with `bCoD`) | **vendor container `.fw`** (32-byte header + sections) |
| MCU part | none | expected (missing → hang, below) |
| Trigger | serial console, menu `e` | `POST /goform/formPostHandler` (GoAhead) |
| Validation | the `.bcd`'s own CRC/version | container CRC32 → then each section |
| On the unit | **proven** (used for every flash) | not used by this port |

Both routes end in the same section parser (`addData`, below); only the envelope in front differs.

## The container `.fw` (web updater only)

The file the web updater downloads (for the DSD-501: `501app_conv.bin`) is the BridgeCo/B&W over-the-air `.fw`: a
32-byte header, the `.bcd`, the MCU/host part, and a trailing newline. The header is eight little-endian `uint32`:

```
+0x00  u32  version        (= 2)
+0x04  u32  bcd length
+0x08  u32  encryption     (0 = off)
+0x0C  u32  MCU-part length
+0x10  u32  CRC32 over (bcd + MCU)
+0x14  u32  release         (decimal M*10000 + mm*100 + pp, e.g. 20435 = 2.04.35)
+0x18  u32  0
+0x1C  u32  0
+0x20  section 1: the .bcd   (starts with "bCoD" — see boot-chain.md for its own format)
+...   section 2: the MCU image (starts with "host"; optional Blowfish)
+end   a single newline (0x0A) that shipped files carry
```

**CRC gate** — `FUN_600cb174` `[RE]`:

```
crc = crc32( data, bcd_len + mcu_len );   // over both sections
if (crc == header.crc)  decrypt_image();   // no signature
else                    error + delay;
```

The gate reads these into an update-context struct at `+0x30` (bcd length), `+0x34` (MCU-part length), `+0x38` (CRC32) —
those are *struct* offsets, not file offsets. There is **no signature**, consistent with BL2's `.bcd` check
(`boot-chain.md`, `checkBCDAndFlashStatus`).

> **Verified.** The on-disk 32-byte layout above is confirmed against a **real** BridgeCo `.fw` (`image` rebuilds it
> byte-for-byte from its extracted parts) and matches the independent packer in zeppelin `bwfw.py`. The DSD-501 uses the
> same `FwUpdater`/BridgeCo stack, so its `501app_conv.bin` is expected to carry the same wrapper; a Denon sample was
> never captured (the Denon update server is gone). Our bare-`.bcd`/TFTP route does not need this header anyway.

## The section parser — `addData` (`FUN_60043b4c`) `[RE]`

Dispatches on the first four bytes of a section:

| Magic | ASCII | BL2 log | Meaning |
|---|---|---|---|
| `62 43 6f 44` | `bCoD` | "Its a BCO Image" | module `.bcd` (→ `boot-chain.md`) |
| `68 6f 73 74` | `host` | "Its a Encrypted Host Image" | **MCU image, encrypted** (8-byte header stripped, Blowfish) |
| else | — | "Its a Unencrypted Host Image" | **MCU image, raw** (streamed) |

The same two markers (`bCoD`, `host`) are checked by the file-based driver `FUN_600b5c44` (reads the file in 0x400-byte
blocks, sets the sink flag per block, logs "Starting the BCD Decryption"), so the dispatch is attested on two code
paths. "Host" is BridgeCo's name for the system MCU.

## `FwUpdater::DecryptImage` (`FUN_600ca858`) `[RE]`

Walks the two-section container: section 1 (the `.bcd`) fed to `addData` in 0x1400-byte chunks, then section 2 (the MCU
image, starting at offset = bcd length). It reads `EncryptionMandatory` from the CnE config; it is **off**, so a
plaintext image is accepted (encrypting buys nothing — the Blowfish key is BridgeCo's known placeholder, see
`boot-chain.md` and the flash guide).

## A container with no MCU part (`mcu_len = 0`) `[RE]`

Traced in `FUN_600ca858`: with `mcu_len == 0`, after section 1 is consumed the state advances to 1 and section 2 is
"entered" with length 0 (nothing fed); the next pass finds the same state and **loops forever** — the "done" state is
never reached. So a container **without** an MCU section **hangs the web updater** (nothing burned, no clean finish).

Over **TFTP menu `e`** this is moot: no container and no MCU part are expected there — the bare `.bcd` goes straight in.
That is exactly why the bare-`.bcd`/TFTP route is the right one for "module OS only, never touch the MCU".

## The MCU / PIC firmware update

**Where the code is.** In both large images:
- **BL2** carries the full MCU-update vocabulary (strings): `RmUartAccess::writePortion`, `UARTRegisterTransportLayer`,
  `uart0`/`uart1`, `ERROR: wrong checksum (0x%08x) or last block repetition`, `Found BSL Checksum 0x%X`,
  `BSLDownloadFirmware`, `Bootloader::firmwareUpdate()`, `BootloaderFunctorThread::doFirmwareUpdate() OK/FAIL`,
  `SYSTEM_RESTART_BOOTLOADER`, `FirmwareUpdate::startDownload: erase image failed`, `Update Bootloader`,
  `DMP3Bootloader::checkRescuePin` — i.e. BL2 can flash the MCU on its own (a rescue path).
- The **module app** carries a wiring that *looks* like it drives this over a UART register transport
  (`DenonFirmwareUpdateServiceImpl` → `UartService` → `RemoteRegRequestUpdateDataViaUart`). **On the real unit that
  wiring is inert** `[HW]`: the stock boot log shows `DSPUARTRegisterTransportLayer` failing at init,
  `SPIRegisterTransportLayer` selected instead, and so `UartService` null ("Could NOT retreive the UartService" from
  several services). The live module↔MCU path is **register-controlled over SPI** (`RemoteRegCtrldFileTransferService`,
  `MCUShareRegModule`). The full finding, the two update channels (register control over SPI, bulk the PIC receives on
  its UART2), and the emulator reproduction are in **`docs/module/pic-update.md`**.

**What is updated, and the bootloader.** BL2 names **two separate targets**:

| Tag | Target |
|---|---|
| **`DM850IMG`** | the MCU **application** (what a normal update writes) |
| **`DM850BL`** | the MCU **bootloader** (its own, separate target) |

Because the application and the bootloader have **different image tags**, a normal application update writes
**`DM850IMG` only** — the **MCU bootloader (`DM850BL`) is preserved**. This agrees with the app-side "start bootloaderL2
to update application" (a two-stage MCU bootloader; the lower stage stays for application updates). The MCU image is
validated by **checksum + block-repetition**, **no signature** (`ERROR: wrong checksum … or last block repetition`).

> **Open.** The exact MCU bootloader-loader opcodes (enter-BL / erase / write / verify / reset) are not statically
> resolvable: the physical transport entry is an indirect vtable call (`SendCommandToMCU`, the `0xf0` passthrough,
> `docs/protocol/host.md`) and the concrete BSL command bytes sit behind dispatch tables. Pinning them would need a
> UART capture. The MCU command framing itself (the `0x48`/`'H'` category, `0xf0`/`0xf1`) is documented in
> `docs/protocol/host.md`.

## Validation & crypto, in one place `[RE]`

- **Container:** CRC32 over bcd+MCU (`FUN_600cb174`). No signature.
- **`.bcd` inside:** header CRC32 + HWID + each section's CRC32 (`checkBCDAndFlashStatus`); the version is not enforced.
  Details and addresses in `boot-chain.md`.
- **Blowfish:** optional, `EncryptionMandatory = 0`; BridgeCo's placeholder key. BL2 logs "Data not encrypted" for a
  plain `.bcd` and **burns it anyway**; the only real rejection is "Wrong BCD version"/667.
- **MCU image:** checksum + block-repetition guard, no signature.

→ Modified/own images are installable; encrypting changes nothing on the flash path.

## Why this port uses none of it

The minimally-invasive stock→port path is a **bare `.bcd` over BL2 TFTP `e`**: module OS only, **stock MCU untouched**,
no container, no MCU flash — so the `mcu_len = 0` hang is irrelevant and the MCU bootloader is never at risk. Should an
MCU update ever be wanted, it would be a container with a valid `host` section targeting `DM850IMG`, leaving `DM850BL`
intact; this port deliberately keeps the stock MCU, so that is not done (`docs/decisions.md`).

## Addresses (BL2 stage 2, base 0x60008000)

| Symbol | Role |
|---|---|
| `FUN_60043b4c` | `addData` — section parser, three magics (`bCoD`/`host`/plain) |
| `FUN_600b5c44` | file-based BCD driver (0x400-byte blocks, same marker dispatch) |
| `FUN_600ca858` | `FwUpdater::DecryptImage` — two-section flow, the `mcu_len=0` loop |
| `FUN_600cb174` | CRC32 gate over bcd+MCU (fields +0x30/+0x34/+0x38) |
| `checkBCDAndFlashStatus` (0x60040de4) | the `.bcd` check (`boot-chain.md`) |

## Tools

`python3 tools/zeppelin image` is one entry point for every image format here: `detect FILE` names the format,
`info`/`check`/`extract`/`create` act on it. It implements the formats that had no tool — the network update package
(`dsd501-update.bin`, verified byte-identical to the build's), this web-update container `.fw` (verified byte-for-byte
against a real `.fw`: `extract` splits it into `image.bcd` + `mcu.bin`, `create container` repacks it), the `host`/PIC
image, and the original Denon PIC24 app `501app_conv` (`denon-fw`: info/check, extract to Intel HEX, create from HEX) —
and routes the rest (`.bcd`, NAND, ECC, CnE, resources) to the existing commands. Only the *encrypted* `host` wrapper is
still `[RECONSTRUCTED]` (no sample with encryption on); the container, the raw PIC image and the `.bcd` are verified.

## See also
- `docs/module/pic-update.md` — the PIC half of an update in detail: the two channels, the live-path hardware finding,
  the emulator reproduction
- `docs/module/stock-reflash.md` — the goal this format feeds: reflashing a **stock** Denon through this web updater,
  without opening it (what is solved, what gap remains)
- `docs/module/boot-chain.md` — the `.bcd` image, BL2's check, the NAND layout
- `docs/module/updater.md` — our own (slot) updater
- `docs/protocol/host.md` — the MCU link and command framing
- `docs/recovery/dsd501-flashen.md` — the owner-facing flash guide (bare `.bcd` over TFTP)
