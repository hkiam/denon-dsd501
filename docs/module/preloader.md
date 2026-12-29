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

#### Phase-1 config blob, field by field

`FUN_0040f460` consumes **two structs** at fixed SRAM addresses:

- **`param_1` = `DAT_0040f538` = `0x40f930`** — the *reference-clock input* struct (~0x30 B).
- **`param_2` = `DAT_0040f534` = `0x40f828`** — the *PLL + SDRAM/DDR table* (272 B = 68 words).

**Reference value.** `f460` first derives a reference `ref`:

```
r   = FUN_0040f08c(param_1)              # if byte[+4]==1: word0 * byte[+5] / byte[+6], else word0
tmp = FUN_0040e144(byte[param_1+0xc] * r,  byte[param_1+9] * 1000)
ref = FUN_0040e144(1e9, tmp)             # DAT_0040f4d8 = 0x3B9ACA00 = 1 000 000 000
```

`FUN_0040e144(a,b)` is a **software integer divide** (restoring long division returning `remainder:quotient`; the
ARM926 has no hardware divider), so `e144(a,b) ≈ a / b`. `ref` is therefore a frequency/period reference in Hz·ns units,
fed to every divider computation. **A zero divisor here hits the `SVC 0x123456` abort inside `e144`** — which matters
below.

**PLL descriptor table (`FUN_0040f1f4`).** `param_2` holds up to **five 13-word PLL descriptor slots** at word indices
**2, 15 (0xf), 28 (0x1c), 41 (0x29), 54 (0x36)**, each gated by a non-zero first word (`guard`). For each active slot
`FUN_0040f3e4` + `FUN_0040f330` compute multiplier / divider / post-divider from four target-frequency fields
(descriptor byte offsets `+0x10/+0x14/+0x18/+0x1c` and `+0x20/+0x24/+0x28/+0x2c`) via `e144`, and write a 7-word result
group into the divider table that `FUN_0040e2d8` later programs. **Slot 5 (word 54) is the SDRAM/DDR block**: besides the
PLL math it reads extra geometry fields — `word0` (SDRAM-size log2 → `out[0]`), `[0x37]` (row count, log2 loop),
`[0x39]` (page size: `0x100/0x200/0x400` → 0/1/2, else 3), `[0x3d]` (`×1e6`, `DAT_0040f1b0`), `[0x3e]` (CAS, clamped
2..3, −2), `[0x3f]` (clamped 3..10, −3).

**The blob is a static constant, but phase 1 is largely dormant in this image.** A whole-image search shows the
addresses `0x40f828` / `0x40f930` appear **only** as the two `DAT_` literals — nothing copies into them (no scatter-load
table, no board-ID copy), so they are read-only constants. Yet in the shipped preloader **almost the entire blob is
zero**: `param_2` words 0–43 and nearly all of `param_1`. `f460`/`f08c` read the *low* words (`param_1` word0, bytes
+4/+5/+6/+9/+0xc; `param_2` word0) → all `0`, so `f08c` returns 0 and the reference chain degenerates (0/0 via `e144`).
`e2d8` then **returns early** at `if (*(int*)(param_2+0xa4)==0) return;` (that is word 41 = 0) and its remaining writes
reduce to a few constant bits (`*puVar1=1`, `puVar1[1]=0x20`, `puVar1[3]=0x1000400`). **Net: this phase-1 writes no
real PLL/DDR dividers** — the clocks and DDR are already up when stage 1 runs, and this preloader trusts that. It is
**not BL1** that sets them: disassembly of the decrypted BL1 shows its full init is I-cache, VIC/interrupts, the mailbox
snapshot, the flash driver and UART (it only *reads* the system clock to derive baud/timer divisors) and it never
references the `0x60000000` SDRAM window — see [`boot-chain.md`](boot-chain.md). The PLLs and DDR controller are
therefore configured by the **DM870 boot ROM** before BL1 (the on-chip mask ROM, not in any dump — inferred by
elimination + the dormant stage-1 config).

This dormancy is confirmed against the authoritative stock NAND (`backup/nand-20261228/mtd0-vendor.bin`): the stage-1
blobs of **both BL2** (0xA0000) and the **stock app** (0x240000) carry the identical config — low words 0–43 all zero,
only the slot-54 guard set, same DDR tail — so the `/tmp` extract was faithful, not truncated. The stock app does carry
a runtime **System-clock-PLL / `tgen` (DCO) module** (debug shell `sys/tgen`, formula `Xtali × (M/N) / P`, managing the
ARM / AHB / Warp0 / SDRAM / AV / HV clocks) — the same divider math as `f3e4`/`f330` — but that runs in stage 2 (already
in SDRAM), so it re-tunes the tree at runtime rather than doing the initial DDR bring-up.

**DDR/timing tail, byte by byte** (`param_2` words 44–63; LE). Read *sequentially* these are a clean, human-readable DDR
geometry+timing record — but note they sit in the body of descriptor **slot 4**, whose guard (word 41) is `0`, so
`f1f4`/`e2d8` never consume them; only slot 5's guard (word 54) is set, and its `f330` inputs (w58–61) are read as scaled
32-bit integers, not as the packed bytes they look like. So the table below is the *authored meaning*, not a live,
code-confirmed JEDEC map:

| Word · addr | LE bytes | u32 | Authored meaning (sequential) |
|---|---|---|---|
| w44 · 0x40f8d8 | `01 00 00 00` | 1 | config-present / chip count |
| w45 · 0x40f8dc | `20 00 00 00` | 32 | bus width 32 bit |
| w46 · 0x40f8e0 | `04 00 00 00` | 4 | **4 banks** |
| w47 · 0x40f8e4 | `00 02 00 00` | 512 | page / columns 512 |
| w48 · 0x40f8e8 | `a6 00 00 00` | 166 | **DDR clock 166 MHz** |
| w49 · 0x40f8ec | `03 00 00 00` | 3 | CAS latency 3 |
| w50 · 0x40f8f0 | `03 00 00 00` | 3 | tRCD 3 |
| w51 · 0x40f8f4 | `07 00 00 00` | 7 | tRAS 7 |
| w52 · 0x40f8f8 | `50 46 00 00` | 18000 | tRFC / init 18000 ns |
| w53 · 0x40f8fc | `00 fa 00 00` | 64000 | **refresh window 64 µs** |
| w54 · 0x40f900 | `01 00 00 00` | 1 | slot-5 guard (only active slot) |
| w55 · 0x40f904 | `03 00 00 00` | 3 | `[0x37]` row field |
| w56 · 0x40f908 | `00 36 6e 01` | 24000000 | **24 MHz input crystal** |
| w57 · 0x40f90c | `01 28 02 00` | 0x22801 | `[0x39]` page switch |
| w58 · 0x40f910 | `00 06 03 02` | 0x02030600 | slot-5 `f330` input (read as int) |
| w59 · 0x40f914 | `02 01 02 02` | 0x02020102 | slot-5 `f330` input |
| w60 · 0x40f918 | `02 02 00 00` | 0x00000202 | slot-5 `f330` input |
| w61 · 0x40f91c | `00 05 05 00` | 0x00050500 | slot-5 `f330` input / `[0x3d]` |
| `param_1` +0x20 / +0x28 | — | 241 / 128 | only presets in the reference struct |

(Everything else in both structs is `0x00`.) The byte-wise tension — w58–61 *look* like packed cycle counts
(`02 03 06`, `02 01 02 02`, `05 05`) yet `f330` divides them as integers, and the clean geometry sits in the inactive
slot 4 — means the config layout and this preloader's code are **not the same revision**: the table is dormant template
data. Consequence for a redistributable clean-room stage-1: there is **no live config to copy**; a from-scratch stage-1
would either trust BL1 (as this one does) or supply its own correct PLL/DDR table, using the authored anchors above
(24 MHz in, 166 MHz DDR, 4 banks, CAS 3, 64 µs refresh).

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
