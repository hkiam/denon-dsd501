# Module stage-1 preloader (DSD-501)

What the DM870 stage-1 preloader does, instruction group by instruction group, from a disassembly of the DSD-501's own
`denon_preloader.bin`. Context and the surrounding stages: [`boot-chain.md`](boot-chain.md); the clock tree and the
peripheral map it writes to: [`memory-map.md`](memory-map.md). Tags: `docs/README.md`.

## What it is

The **stage 1** of the DSD-501's boot chain: `boot ROM → BL1 → stage 1 (this) → stage 2 (the app/BL2 image) @ 0x60008000`.
8080 bytes of bare-metal ARM (ARMv5TE, ARM926EJ-S), no header, no OS. It sits in every app/BL2 `.bcd` image directly
behind the 64-byte boot header and runs from **SRAM 0x40DA00**.

- Extracted from the device's own dump: `backup/firmware/fw-app-0x240000.bin`, boot header +0x40, 0x1F68 B,
  sha256 `613f1d6f9690ced1…`. **Device-specific (≠ B&W)** — `denon/tools/mkbcd_denon.py` uses it as stage 1 instead of
  `blobs/dm870/preloader.bin`. Not in the repo (fetch your own: `denon/blobs/README.md`).
- Built with **armcc / RealView** and linked against the ARM C/C++ runtime: the only strings in it are that runtime's
  exception messages ("Divide By Zero", "Pure virtual fn called", "C++ library exception", …) and the retargeted
  semihosting exit (`SVC 0x123456`, reason `0x18` / `ADP_Stopped_ApplicationExit` 0x20026). **It prints no boot
  diagnostics of its own — it is silent.** No console output to watch; JTAG only.

## Control flow

```
entry 0x40DA00  (crt0)
  SP = 0x40DA00
  FUN_0040daa0()   zero BSS / set up the C stack
  <lib init calls>
  main = FUN_0040f518()        ── never returns on success ──
     FUN_0040f460(cfg)   phase 1: clocks / PLL + SDRAM bring-up (from a board-config blob)
     FUN_0040e5b8()      phase 2: flash controller up, read NAND chip ID, pick geometry
     FUN_0040e684()      phase 3: read stage 2 from NAND → SDRAM, verify, jump
     while(1){}          (unreached; see fallback below)
  <on main return> semihosting exit  (unreached on hardware)
```

### Phase 1 — clocks and SDRAM (`FUN_0040f460` → `FUN_0040e2d8`)
`FUN_0040f460` reads a **board-config blob** (`DAT_0040f538`/`DAT_0040f534`), computes timing with a 64-bit
divide helper (`FUN_0040f08c`) and `FUN_0040e144`, then `FUN_0040e2d8` programs a register block (`DAT_0040e58c`)
with many 6-bit divider fields (`param & 0x3f`) plus enable bits (0x80000000, 0x4000000, 0x1000000, 0x400): the
**PLL / clock-tree ("tgen") setup** that brings the ARM / AHB / SDRAM clocks up to the live values in
[`memory-map.md`](memory-map.md) (ARM 240 / AHB 80 / SDRAM 160 MHz from a 480 MHz system PLL). **This config blob is
the device-specific heart** (see below).

### Phase 2 — flash controller + NAND ID (`FUN_0040e5b8`)
Brings up the **flash/NAND controller at 0xB1003000**: resets it (reg `+0x84 = 10`, `+0x04 = 0x10000`, poll `+0xF18`),
issues a read-ID (`+0x200 = 0x90`, `+0x218 = 0`, `+0x254 = 4`), reads the ID at `+0xE00`, and matches its device byte
`(id >> 8) & 0xff` against a geometry table to fix the page/block sizes used in phase 3. A second block then programs
NAND timing (`+0x100 / +0x104 / +0x108`) from a detected board variant.

### Phase 3 — load, verify, jump (`FUN_0040e684`)
1. Re-init the controller (`0xB1003000`: reg0 = `0x01000001`, `+0x04 = 0x10000`, `+0x200 = 0xFF`).
2. Walk the stage-2 descriptor (`DAT_0040e930`): `[0]` = load offset, `[2]` = byte length, `[3]` = expected checksum.
3. Read NAND page by page into SDRAM at **`descriptor[0] + 0x60000000`** (i.e. 0x60008000), **skipping bad blocks**
   (spare-area markers `!= 0xFF`, logical→physical via `FUN_0040dcd4`) and applying **ECC** (`FUN_0040ea84` reads a
   page, `FUN_0040ed78` lays it out; spare-byte table at `0x40F578`).
4. **Verify** with a **Fletcher-32 variant** over the image as 16-bit little-endian words, reduced every 0x168 (360)
   words, seed `0xFFFF`/`0xFFFF` (see pseudocode). The `boot-chain.md` note "app: Fletcher-32 variant" is this.
5. **On match: `( (void(*)(void)) (descriptor[0] + 0x60000000) )()`** — a plain call into stage 2, MMU and caches off,
   flat memory, no arguments. Never returns.
6. **On mismatch:** `FUN_0040f4f4(0)` writes the **BL2 mailbox** at `0xB1005000` = `{0xDEADBEEF, mode(0),
   ~0xDEADBEEF = 0x21524110}`, then spins. The watchdog resets the module and **BL1 forces BL2** on that mailbox
   (`boot-chain.md`, "Getting into BL2"). So a corrupt stage 2 falls back to the updater by itself.

### Checksum (clean-room spec)
```c
uint16_t s1 = 0xFFFF, s2 = 0xFFFF;
const uint16_t *p = (const uint16_t *)(descriptor[0] + 0x60000000);
uint32_t n = descriptor[2] >> 1;          /* 16-bit word count */
while (n) {
    uint32_t blk = n < 360 ? n : 360;     /* 0x168 before folding */
    n -= blk;
    do { s1 += *p++; s2 += s1; } while (--blk);
    s1 = (s1 & 0xffff) + (s1 >> 16);
    s2 = (s2 & 0xffff) + (s2 >> 16);
}
s1 = (s1 & 0xffff) + (s1 >> 16);
s2 = (s2 & 0xffff) + (s2 >> 16);
uint32_t sum = s1 | (s2 << 16);           /* compared against descriptor[3] */
```

## Addresses and constants (observed)

| Symbol | Value | Meaning |
|---|---|---|
| load / run address | `0x40DA00` | SRAM, where BL1 places and enters stage 1 |
| stage-2 target | `0x60008000` | `descriptor[0] + 0x60000000` (SDRAM) |
| flash/NAND controller | `0xB1003000` | reg0 init `0x01000001`; status `+0xF18`; ID `+0xE00`; cmd `+0x84/+0x200/+0x218/+0x254`; timing `+0x100/+0x104/+0x108` |
| BL2 mailbox | `0xB1005000` | `{0xDEADBEEF, mode, 0x21524110}` on checksum failure |
| spare/ECC byte table | `0x40F578` | 8 spare-byte offsets checked per page |
| C-runtime exit | `SVC 0x123456` | semihosting (no debugger → hang) |

## Can it be reimplemented? (assessment)

The **logic** is small and clean-room-reimplementable: the NAND read loop, bad-block skip, ECC (already mirrored in
`tools/zeppelin/nand/ecc.py`), the Fletcher-32 above, and the jump are a few hundred lines. The **risk** is not the
amount but the **hardware bring-up**: the clock/PLL and SDRAM/NAND timing values in phase 1–2 come from a board-config
blob and are exact for this silicon; a wrong timing = unstable RAM, and it all runs before any console exists
(JTAG-only debugging, test only by flashing). "Reimplementing" largely means transcribing those constants out of this
very binary.

**It is not functionally needed:** the extracted `denon_preloader.bin` boots our OS (radio ran 6.7 h on the unit). The
only real payoff of a from-scratch stage 1 would be **redistributability** — letting the public build produce a full
image with no vendor blob. For that, the open items are: (a) the exact phase-1 config blob (`DAT_0040f538`) decoded
field by field, and (b) a byte-level diff against B&W's `blobs/dm870/preloader.bin` to confirm what actually differs
(not done here — that blob is not in this checkout).

## Method / provenance

Static disassembly only, no device, no execution. `denon_preloader.bin` (sha256 `613f1d6f9690ced1…`) opened as raw ARM
with load address `0x40DA00` (REA / Ghidra 12.2, `ARM:LE:32:v7`); pseudocode is decompiler output, re-read against the
bytes for the constants above. Addresses are file-load addresses (file offset + 0x40DA00).
