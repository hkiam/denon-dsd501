# Updating the PIC over the chip-to-chip links

How a firmware update reaches the Denon **PIC24** (the MCU that runs the DSP, the amplifier, the display and the
keys) from the network module — the two channels it uses, how the PIC is "put into bootloader mode", and what of this
is read from code, modelled in the emulator, or seen on the unit. This is the **module/emulator** view of the
exchange; the **PIC-internal** side (the exact states, the staging into external flash, the jump) is in
`mcu-pic/docs/ablaeufe.md`, "Firmware-Update" and is not repeated here. The surrounding container/web-updater format is in
`docs/module/vendor-update-format.md`; the MCU link framing is `docs/protocol/host.md`. Tags: `docs/README.md`.

> **This port does not update the PIC.** It keeps the **stock PIC** untouched (`docs/decisions.md`, README). This
> document exists because dissolving the private research notes must not lose how the stock update works — it is the
> basis for the "reflash a stock Denon without opening it" strand (`docs/module/stock-reflash.md`), and it corrects a
> wrong assumption the earlier notes carried (the live path, below).

## There is no separate "enter bootloader" command

A recurring misconception is that the module first sends the PIC a command to drop into a bootloader, then uploads.
It does not. The **running PIC application drives its own update** `[RE]`:

1. the application pulls the whole image packet by packet (below), staging it into **external** SPI flash
   (`0x300000…`), the internal flash untouched;
2. after the last packet it writes a boot flag (`0x456` → `0x50FE`) and **jumps to `0x0200`**;
3. at `0x0200` the PIC's own **protected bootloader** (`0x0000–0x4FFF`, never overwritten by an application update)
   finds the flag on the next boot and copies the staged image from external into internal flash.

So "bootloader mode" is reached by the application itself, at the very end, by a jump — not by a handshake the module
initiates. The module never speaks a bootloader-command protocol to the PIC. Detail and addresses:
`mcu-pic/docs/ablaeufe.md`, "Firmware-Update", `mcu-pic/src/{console,extflash,bootflag}.c`.

## Two channels: control over the register link, bulk over UART

The update rides the **two links that already exist** between the boards — it adds no wire:

```mermaid
flowchart LR
    subgraph MOD["Network module (CR870)"]
        A["firmware-update driver"]
    end
    subgraph PIC["Denon PIC24 (stock app)"]
        B["update_download_start()<br/>console.c: dsp_update()"]
        C["external SPI flash<br/>0x300000…"]
        D["protected bootloader<br/>0x0000–0x4FFF"]
    end
    B -- "writes reg 0x9F:<br/>size, packet count, request n" --> A
    A -- "packet n (512 B payload)" --> B
    B -- "stage" --> C
    B -. "last packet → bootflag + jump 0x0200" .-> D
    C -. "bootloader copies ext→int on next boot" .-> D

    classDef ctrl stroke-dasharray:4 4;
```

- **Control = the register link.** The PIC is the master of the board-to-board register protocol
  (`docs/protocol/spi-registers.md`). It announces and requests packets by writing register **`0x9F`**
  (`[size_lo size_hi count_lo count_hi 00 00]`, then a request per packet); related registers `9E`/`9C`/`B3` carry
  download state. On the **real unit this register link runs over SPI** (see the hardware finding below).
- **Bulk = UART.** The PIC **receives** each packet's payload on its **UART2** `[RE]` (`mcu-pic/src/console.c`),
  512 bytes at a time, framed as a 7-byte header + payload + a 16-bit sum. The module-side sender for that bulk is
  **unconfirmed on the real unit** (below); our emulator models it on the module's UART line.

### The packet exchange

```mermaid
sequenceDiagram
    participant P as PIC (stock app, master)
    participant M as Module (update driver)
    P->>M: reg 0x9F = size, packet count   (download_start)
    loop every 512-byte packet n = 0 … 603
        P->>M: reg 0x9F request packet n
        M-->>P: UART: [idx,type,len] + payload(≤512) + sum16
        Note over P: verify 16-bit sum
        alt sum ok
            P->>P: write payload to ext flash 0x300000 + n·512
        else sum wrong (≤40×)
            P->>P: adjust OSCTUN (baud trim), re-request same n
        end
    end
    Note over P: last packet (type 0/3): bootflag_write(0) = 0x456 → 0x50FE
    P->>P: jump 0x0200 → protected bootloader copies ext→int next boot
```

A full stock image is **604 packets × 512 B = 309 248 B**. On a clean line the PIC asks for each packet exactly once
(604 requests, 0 resends). A corrupted packet is re-requested up to **40 times**, each retry nudging `OSCTUN` to pull
the PIC's RC-oscillator baud rate back toward the module's — a self-contained baud-trim loop, no renegotiation. The
checksum from the vendor's XML is **not** compared against the result (`mcu-pic/docs/ablaeufe.md`, "Firmware-Update").

## The hardware finding: the module's `UartService` is dead on the real unit

The stock module app contains a wiring that *looks* like it drives this over a UART register transport
(`DenonFirmwareUpdateServiceImpl` → `UartService` → `RemoteRegRequestUpdateDataViaUart`). **On the real unit that
wiring is not the live path** `[HW]`. The stock boot log shows, every boot:

- `DSPUARTRegisterTransportLayer` **fails at init** (error code 1);
- `SPIRegisterTransportLayer` is **[ok]** and is the **selected** register channel
  (`DummyRegisterTransportLayer` is skipped "since channel is selected");
- so `RmUartAccessService` / `UartService` is **null**, and `DenonFirmwareUpdateService`, `ConfigurationManager`
  and `webCfgBaseModule` each log **"Could NOT retreive the UartService"**;
- the live module↔MCU path that *is* up is **register-controlled over SPI**: `MCUShareRegModule`
  ("MCU_Share_Command"), **`RemoteRegCtrldFileTransferService`**, `JBRMcuCommandService` and
  `JBRMcuCapabilityHandler` are all **[ok]**.

**What this does and does not establish.** The register **control** of the PIC update (the `0x9F` traffic) runs over
**SPI**, not over the app's UART register transport — the named `UartService` chain is present in the binary but inert
on this unit. It does **not** contradict the PIC-side reconstruction that the PIC *receives bulk on its UART2*: that is
the PIC's own peripheral, a different thing from the module app's "UART register transport". **Open:** which module
peripheral actually feeds that bulk on the real unit (a raw UART line, or SPI) was not resolved — the module-side
sender is Thumb code outside the decompiler's inventory, and no live UART capture exists. See
`docs/module/vendor-update-format.md` ("The MCU / PIC firmware update") for the BL2 rescue path and the MCU image
validation (checksum + block-repetition, no signature).

## What the emulator reproduces

The emulator (`emu/README.md`) now runs the exchange **end to end over real Renode UART and SPI**, not just as an
offline protocol check:

- **`DenonPic`** (`emu/renode/cr870/DenonPic.cs`) is the companion-PIC model on the J2 link. It was extended with the
  stock update receiver: it requests packets over the SPI register link and **receives the bulk over the module's UART**
  (`uart1` in `emu/renode/platforms/denon.repl`), assembling the 7-byte-header frames and validating the 16-bit sum
  exactly as the PIC source does. `CR870.InjectTx` lets a test sender deliver bytes on the module UART's TX side the
  way a guest write would.
- **`emu/tools/pic_flash_emu.py`** boots the `cr870` machine, loads the platform, points `DenonPic` at an image and
  runs `Flash`, then checks the staged bytes equal the image, the boot flag is `0x456`, the jump happened, and the
  packet/resend counts match. A clean image → **604 packets, 0 resends**; a corrupted one → **1 resend with an
  `OSCTUN` trim** — byte-for-byte the same result as the offline `emu/tools/pic_update_sim.py`.

```mermaid
flowchart LR
    IMG["PIC image<br/>309 248 B"] --> SIM["pic_update_sim.py<br/>(offline, both halves)"]
    IMG --> EMU["pic_flash_emu.py<br/>→ DenonPic over real<br/>Renode UART + SPI"]
    SIM --> R1["604 pkt / 0 resend<br/>staged == image, bootflag, jump"]
    EMU --> R2["604 pkt / 0 resend<br/>(identical)"]
    R1 -. "byte-for-byte agree" .- R2
```

## Evidence — what is proven, modelled, open

| Statement | Status |
|---|---|
| The PIC application stages to external flash, writes the boot flag, jumps to `0x0200`; the protected bootloader copies on next boot | `[RE]` from the PIC source (`mcu-pic/docs/ablaeufe.md`, "Firmware-Update") — our reconstruction, not watched on a real PIC |
| Packet pull by register `0x9F`, 512-B payload, 16-bit sum, ≤40 resends with `OSCTUN` trim, 604 packets for a full image | `[RE]` + `[EMU]`: both ends are our reconstruction; the emulator and the offline sim agree byte-for-byte |
| The module app's `UartService` / `DSPUARTRegisterTransportLayer` is dead on the real unit; SPI is the selected register channel; `RemoteRegCtrldFileTransferService` drives the live MCU path | `[HW]` from the stock boot log |
| Which module peripheral feeds the **bulk** payload on the real unit, and whether the module actually performs the send | **Open** — module-side sender behind the Thumb wall, no live capture |
| Whether a real stock PIC accepts and boots an image pushed this way | **Open** — this port keeps the stock PIC and never pushes one |

`[RE]` read from vendor/reconstructed code, `[EMU]` seen only in the emulator, `[HW]` seen on the unit
(`docs/README.md`, Evidence tags). A `[RE]`/`[EMU]` pass means our reading of the update code is self-consistent; it is
not a claim about the real unit.

## See also
- `mcu-pic/docs/ablaeufe.md`, "Firmware-Update" — the PIC-internal update flow (states, staging, jump), the authoritative side
- `docs/module/vendor-update-format.md` — the web-updater container and the MCU image validation
- `docs/module/stock-reflash.md` — the goal this feeds: a stock Denon reflashed without opening it
- `docs/protocol/spi-registers.md`, `docs/protocol/host.md` — the register link and the MCU command framing
- `emu/README.md` — `pic_flash_emu.py`, `pic_update_sim.py`, `stock_update_sim.py` and the `DenonPic` model
