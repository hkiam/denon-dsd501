# Ghidra headless toolkit (PIC24FJ256GA106)

Reproducible disassembly of the Denon DSD-501 companion-PIC stock firmware with Ghidra's `PIC-24F`
language, run via the `blacktop/ghidra` docker image (no local Ghidra install). See
`../../re/00-disassembler-setup.md` for the full method and the address-scaling caveat.

## Run
```
# from mcu-pic/
python3 -I tools/mkhex_microchip.py original/501app_conv_div0001.bin tools/work/div0001.mchp.hex
bash tools/ghidra/run_headless.sh tools/work/div0001.mchp.hex tools/work/out_map MapAll.java
```
`run_headless.sh <input.hex> <outdir> [Script.java]` — imports the hex with `PIC-24F:LE:24:default`,
runs auto-analysis, then the Java post-script (compiled on the fly). Outputs land in `<outdir>/`.

## Scripts
- `FullDisasm.java` — linear-sweep the whole ROM → `listing.txt` (full, greppable), `imm.txt`, `strings.txt`.
- `MapAll.java` — build functions from CALL flow targets, classify by peripheral SFR use
  (SPI1/SPI2/I2C1/U1/U2/Timer), dump SPI1/I2C1 functions + string xrefs → `functions_map.txt`,
  `spi1_detail.txt`, `i2c1_detail.txt`, `map_overview.txt`.
- `Callers.java` — call-site context (8 preceding instructions) for chosen target functions → `caller_context.txt`.
- `Decompile.java` — run Ghidra's decompiler on the register-engine functions → `decompiled.c` (resolved the
  RemoteRegister frame format; see `re/21-descriptor-engine.md`).

## Decode caveat (important)
Ghidra's PIC24 output prints `MOV.B #lit8, Wnd` **without the `#`** (as `mov.b 0xNN,Wd`), indistinguishable from
a data-memory load. To tell them apart, check the instruction's high byte: **0xB3 = `MOV.B #lit8`** (immediate;
`lit=(word>>4)&0xff`, `Wd=word&0xf`). Register numbers and DRC codes are such 8-bit immediates — the
immediate-vs-load confusion caused a wrong Round-2 verdict (corrected in `re/21-…`).
- `Diag*.java` — calibration/diagnostics (address spaces, byte dumps) that established the rom-space
  word-addressing (`toAddr(N)` halves N; flow-target display values do not map 1:1 to file offsets).
- `DumpPic24.{java,py}` — earlier structure dump (the `.py` needs PyGhidra, not present in the image; use `.java`).

Outputs under `tools/work/out_*/` are regenerable and git-ignored.
