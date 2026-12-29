#!/usr/bin/env python3
"""Minimal, independent PIC24 opcode cross-checker — NOT a full disassembler.

Decodes only the instructions that carry the values we must verify against the Ghidra output:
  - GOTO / CALL   (to sanity-check the image + follow dispatch)
  - MOV #lit16,Wnd / MOV.B #lit8,Wnd   (immediates: DRC codes, register numbers, descriptor-table literals)
Everything else is printed as a raw 24-bit word. Operates on the `*.prog3.bin` image (24-bit words, 3 bytes each,
little-endian). PIC24 program addresses are even: word i sits at program address 2*i.

Usage (isolated, path as arg; the firmware is untrusted data):
  python3 -I pic24_peek.py <img.prog3.bin>                 # self-test: decode reset vector, count MOV #imm
  python3 -I pic24_peek.py <img.prog3.bin> 0x5100 0x5140   # disassemble a program-address range [start,end)
  python3 -I pic24_peek.py <img.prog3.bin> --find-imm 0xB0 # list every MOV #0xB0 site (a candidate DRC emit)

Encodings (PIC24F ref manual, 24-bit): GOTO w1=0x04<lit15:0>(bit0=0), w2=0x00<lit22:16>; CALL w1=0x02...,
MOV #lit16,Wnd = 0x2 <lit16@bits19:4> <Wd@bits3:0>; MOV.B #lit8,Wnd = 0xB <...>.  Always cross-check, never trust blindly.
"""
import sys

def words(data):
    return [data[3*i] | (data[3*i+1] << 8) | (data[3*i+2] << 16) for i in range(len(data)//3)]

def decode(w, w2=None):
    op = (w >> 16) & 0xFF
    if op == 0x04:  # GOTO
        tgt = ((w2 & 0x7F) << 16) | (w & 0xFFFF) if w2 is not None else (w & 0xFFFF)
        return f"GOTO   0x{tgt:06x}", 2
    if op == 0x02 and ((w >> 20) & 0xF) == 0x0:  # CALL (lit)
        tgt = ((w2 & 0x7F) << 16) | (w & 0xFFFF) if w2 is not None else (w & 0xFFFF)
        return f"CALL   0x{tgt:06x}", 2
    if (w >> 20) & 0xF == 0x2:  # MOV #lit16, Wnd
        lit = (w >> 4) & 0xFFFF
        wd = w & 0xF
        return f"MOV    #0x{lit:04x}, W{wd}", 1
    if (w >> 20) & 0xF == 0xB and ((w >> 14) & 0x3) != 0:  # MOV.B #lit8 family (rough)
        lit = (w >> 4) & 0xFF
        wd = w & 0xF
        return f"MOV.B  #0x{lit:02x}, W{wd}", 1
    return f".word  0x{w:06x}", 1

def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    ws = words(open(sys.argv[1], "rb").read())
    if len(sys.argv) >= 4 and sys.argv[2] == "--find-imm":
        val = int(sys.argv[3], 0)
        hits = 0
        for i, w in enumerate(ws):
            if (w >> 20) & 0xF == 0x2 and ((w >> 4) & 0xFFFF) == val:
                print(f"  PA 0x{2*i:06x} (file 0x{3*i:x}): MOV #0x{val:x}, W{w & 0xF}")
                hits += 1
            if (w >> 20) & 0xF == 0xB and ((w >> 4) & 0xFF) == (val & 0xFF):
                print(f"  PA 0x{2*i:06x} (file 0x{3*i:x}): MOV.B #0x{val & 0xFF:x}, W{w & 0xF}")
                hits += 1
        print(f"total {hits} immediate-load sites for 0x{val:x}")
        return
    if len(sys.argv) >= 4:  # range [start,end) in program addresses
        start, end = int(sys.argv[2], 0), int(sys.argv[3], 0)
        i = start // 2
        while 2*i < end and i < len(ws):
            txt, step = decode(ws[i], ws[i+1] if i+1 < len(ws) else None)
            print(f"  0x{2*i:06x}: {ws[i]:06x}{('  '+format(ws[i+1],'06x')) if step==2 else '        '}  {txt}")
            i += step
        return
    # self-test
    print(f"image: {len(ws)} words (program 0x0..0x{2*len(ws):x})")
    txt, _ = decode(ws[0], ws[1])
    print(f"reset vector word[0]=0x{ws[0]:06x} word[1]=0x{ws[1]:06x} -> {txt}  "
          f"({'OK: GOTO 0x5100 as expected' if txt.strip()=='GOTO   0x005100' else 'CHECK'})")
    movs = sum(1 for w in ws if (w >> 20) & 0xF == 0x2)
    print(f"MOV #lit16 sites: {movs}")

if __name__ == "__main__":
    main()
