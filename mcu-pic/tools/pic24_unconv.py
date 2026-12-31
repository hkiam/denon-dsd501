#!/usr/bin/env python3
"""Decode a Denon `501app_conv_*.bin` (the firmware.denon.jp update payload) into raw PIC24 program memory.

The conv file is PIC24 program memory, one 24-bit instruction word per 4 file bytes, little-endian, with the
4th byte the PIC24 "phantom byte" (always 0x00). PIC24 program addresses are even (one word every 2 addresses),
so file offset o -> program address PA = (o/4)*2.

Outputs next to the input:
  <name>.prog3.bin  the 24-bit words packed 3 bytes each (phantom dropped) -- a compact program-memory image
  <name>.prog4.bin  the words kept 4 bytes each (phantom retained) -- what some PIC24 loaders expect
  <name>.ihex       Intel HEX of the 3-byte words at their byte addresses (addr = PA, i.e. file_off/2 ... *see note)

Run isolated against the untrusted download:  python3 -I pic24_unconv.py <conv.bin> [outdir]
Prints the reset vector, the IVT default handler, and any phantom-byte anomalies (which would disprove the format).
"""

import sys, os


def u24le(b):  # 3 bytes -> int
    return b[0] | (b[1] << 8) | (b[2] << 16)


def main():
    if len(sys.argv) < 2:
        sys.exit("usage: pic24_unconv.py <501app_conv_*.bin> [outdir]")
    path = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(os.path.abspath(path))
    data = open(path, "rb").read()
    if len(data) % 4:
        print(f"WARN: size {len(data)} not a multiple of 4", file=sys.stderr)
    nwords = len(data) // 4
    prog3 = bytearray()
    prog4 = bytearray()
    phantom_bad = 0
    for i in range(nwords):
        w = data[4 * i : 4 * i + 4]
        if w[3] != 0:
            phantom_bad += 1
        prog3 += w[0:3]
        prog4 += w
    base = os.path.join(outdir, os.path.splitext(os.path.basename(path))[0])
    open(base + ".prog3.bin", "wb").write(prog3)
    open(base + ".prog4.bin", "wb").write(prog4)

    # Intel HEX of the 3-byte words; PA = word_index*2 (PIC24 word addressing), emitted as byte addr = PA*? -
    # we emit at addr = word_index*2 so a disassembler mapping even addresses to words lines up.
    def ihex(words3, step=2):
        out = []
        ext = -1
        for i in range(0, len(words3), 3):
            pa = (i // 3) * step
            hi = (pa >> 16) & 0xFFFF
            if hi != ext:
                ext = hi
                rec = bytes([2, 0, 0, 4, (hi >> 8) & 0xFF, hi & 0xFF])
                out.append(
                    ":%02X%04X%02X%s%02X"
                    % (rec[0], (rec[1] << 8) | rec[2], rec[3], "%02X%02X" % (rec[4], rec[5]), (-sum(rec)) & 0xFF)
                )
            chunk = words3[i : i + 3]
            addr = pa & 0xFFFF
            rec = bytes([len(chunk), (addr >> 8) & 0xFF, addr & 0xFF, 0]) + chunk
            out.append(":%s%02X" % (rec.hex().upper(), (-sum(rec)) & 0xFF))
        out.append(":00000001FF")
        return "\n".join(out) + "\n"

    open(base + ".ihex", "w").write(ihex(prog3))

    # structure report
    reset = u24le(prog3[0:3])
    second = u24le(prog3[3:6])
    ivt_slot = u24le(prog3[6:9])
    ivt_slot2 = u24le(prog3[9:12])
    print(f"file: {path}  ({len(data)} B, {nwords} words, {nwords * 2:#x} program addresses)")
    print(
        f"phantom-byte anomalies (nonzero 4th byte): {phantom_bad}  "
        f"({'format CONFIRMED' if phantom_bad == 0 else 'FORMAT SUSPECT'})"
    )
    print(f"word[0] = {reset:#08x}   word[1] = {second:#08x}   (GOTO if high byte 0x04: target {reset & 0x7FFFF:#x})")
    print(f"IVT slot example: {ivt_slot:#08x} / {ivt_slot2:#08x} (repeated = default trap handler)")
    print(f"wrote: {base}.prog3.bin  {base}.prog4.bin  {base}.ihex")


if __name__ == "__main__":
    main()
