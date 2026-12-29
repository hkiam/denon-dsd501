#!/usr/bin/env python3
"""Generate a Microchip-style Intel HEX from a Denon `501app_conv_*.bin`.

Microchip PIC24/dsPIC Intel HEX convention: program memory is byte-addressed at
2*PA (PA = PIC24 program address, which itself increments by 2 per instruction
word). Each 24-bit instruction word is stored as 4 hex bytes little-endian:
  byte0 = bits 7..0, byte1 = bits 15..8, byte2 = bits 23..16, byte3 = phantom 0x00
Hence instruction word i (PA = 2*i) occupies hex byte addresses 4*i .. 4*i+3.
This is the layout Ghidra's PIC-24F loader expects for raw Intel HEX import.

Run isolated against the untrusted download:
  python3 -I mkhex_microchip.py <501app_conv_*.bin> <out.hex>
"""
import sys

def main():
    if len(sys.argv) < 3:
        sys.exit("usage: mkhex_microchip.py <conv.bin> <out.hex>")
    data = open(sys.argv[1], "rb").read()
    nwords = len(data) // 4
    lines = []
    ext = -1
    for i in range(nwords):
        w = data[4*i:4*i+4]           # 3 real bytes + phantom (already 0x00)
        byte_addr = 4 * i             # Microchip: 2*PA = 2*(2*i) = 4*i
        hi = (byte_addr >> 16) & 0xFFFF
        if hi != ext:
            ext = hi
            rec = bytes([2, 0, 0, 4, (hi >> 8) & 0xFF, hi & 0xFF])
            lines.append(":%s%02X" % (rec.hex().upper(), (-sum(rec)) & 0xFF))
        addr = byte_addr & 0xFFFF
        rec = bytes([4, (addr >> 8) & 0xFF, addr & 0xFF, 0]) + w
        lines.append(":%s%02X" % (rec.hex().upper(), (-sum(rec)) & 0xFF))
    lines.append(":00000001FF")
    open(sys.argv[2], "w").write("\n".join(lines) + "\n")
    print(f"wrote {sys.argv[2]}: {nwords} words, byte addr 0 .. {4*(nwords-1)+3:#x}")

if __name__ == "__main__":
    main()
