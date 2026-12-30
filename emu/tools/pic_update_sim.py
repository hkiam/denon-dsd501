#!/usr/bin/env python3
"""pic_update_sim.py -- the Denon PIC firmware-update transfer, emulated and checked.

The stock PIC (PIC24FJ256GA106, 501app) pulls a firmware update from the CR870
module over two links that already exist between the two chips:

  * SPI1 register link (PIC is master): the PIC asks for packet n by writing
    register 0x9F `[size_lo size_hi num_lo num_hi 00 00]` (board.c:
    update_download_start -> link_send_long(0x9F, 6, ...));
  * UART2: the module answers with that packet (a 7-byte header, the payload,
    then a 16-bit sum), which the PIC validates and stages into external SPI
    flash (console.c: dsp_update -> extflash.c: extflash_write).

After the last packet the PIC writes the boot flag 0x456 to 0x50FE
(bootflag.c: bootflag_write(0)) and jumps to 0x0200, where its own (protected,
0x0000-0x4FFF) bootloader copies the staged image from external into internal
flash on the next boot. The module never speaks a bootloader command protocol to
the PIC; the running PIC application drives the whole download.

This models BOTH sides of that exchange, ported line-for-line from the
reverse-engineered PIC source (mcu-pic/src/{console,board,extflash,bootflag}.c),
and verifies that a real firmware image is reassembled byte-exact, with the right
packet count and checksums, and that the finalize (boot flag + jump) happens.
It is a self-contained protocol check -- it does not need Renode or the module
firmware, which does not implement the stock update push. See the module 9F/9E/9C
registers in mcu-pic/docs/03-modul-register.md and the flow in 05-ablaeufe.md 5.7.

A PASS means our reading of the PIC's update code reassembles the image; it is not
a claim about the real unit.

Usage:
    python3 -I emu/tools/pic_update_sim.py --image path/to/501app_conv_div0002.bin
    python3 -I emu/tools/pic_update_sim.py --image IMG --corrupt 42   # exercise the retry/OSCTUN path

The image is the raw PIC-FW download (309248 B = 604 * 512); it is the stock
Denon firmware and is not part of this repository -- pass its path.
"""

import argparse
import os
import sys

# --- fixed facts from the PIC source --------------------------------------------------------------
PKT_SIZE = 0x200          # update_download_start(0x200, n) for the PIC target (g_dl_target == 1)
HDR = 7                   # u2_packet = 0x27bb, payload at 0x27c2 -> 7-byte header
FRAME_EXTRA = 10          # dsp_update: v14 += 10 (header + 2-byte sum + 1 trailing byte)
STAGE_BASE = 0x300000     # external-flash staging window 0x300000..0x3DFFFF (docs/05-ablaeufe.md 5.7)
TYPE_MORE = 1             # data type byte: more packets follow (dsp_update case 1/2)
TYPE_LAST = 0             # data type byte: last packet (dsp_update case 0/3 -> finalize)
MAX_CKSUM_RETRY = 40      # dsp_update: g16_3c7c <= 39 keeps retrying one packet


class ExtFlash:
    """The external SPI flash, as far as the update writes it (extflash.c: extflash_write)."""

    def __init__(self):
        self.mem = {}  # byte address -> value; staging is contiguous, a dict keeps it sparse

    def write(self, addr, data):  # extflash_write(addr_lo, addr_hi, src, len): len bytes to flash[addr]
        for i, b in enumerate(data):
            self.mem[addr + i] = b
        return len(data)

    def read(self, addr, n):
        return bytes(self.mem.get(addr + i, 0xFF) for i in range(n))


class Pic:
    """The PIC update receiver: dsp_update() and update_download_start(), ported faithfully.

    Hardware/console side effects (uart1_puts, draw_text_centered, timers, delays) are dropped or
    turned into log lines; the control flow, the checksum, the writes and the finalize are exact.
    """

    def __init__(self, extflash, total_len, verbose=False):
        self.ext = extflash
        self.total_len = total_len          # end address from the XML (update_download_start guard)
        self.verbose = verbose
        self.u2 = bytearray(1024)           # u2_packet (memset_(u2_packet, 0, 1024))
        # update globals (globals.h)
        self.g_dl_target = 1                # 1 = flash the PIC
        self.g_dl_address = STAGE_BASE      # running write offset into external flash
        self.g_dl_retries = 1               # the packet number (1-based); ++ on success, held on a retry
        self.g16_3c7c = 0                   # per-packet retry counter
        self.g8_3c73 = 0                    # OSCTUN trim step
        self.g8_3c74 = 0                    # a UART2 timeout forces a mismatch (not used here)
        self.OSCTUN = 0
        # observable outcome
        self.pending = None                 # a 9F request the module still has to answer: (size, num)
        self.jumped = False                 # jump_to(0x200) reached
        self.bootflag_50fe = None           # bootflag_write(0) wrote 0x456 here
        self.written = 0                    # payload bytes staged into external flash

    def log(self, msg):
        if self.verbose:
            print("  [pic] " + msg)

    # board.c: update_download_start -- ask the module for one packet over register 0x9F
    def update_download_start(self, size, num):
        before = size * (num - 1)           # bytes already received (board.c: t18 = arg0 * (arg1 - 1))
        if self.total_len > before:         # more to come: send 0x9F [size, num, 0, 0]
            self.pending = (size, num)
            if self.OSCTUN == 0:
                self.OSCTUN = 0x0A
        else:
            self.pending = None             # end reached; the last packet's type already finalized

    # extflash_write(g16_3c7e, g16_3c80, 0x27c2, v14 - 10): payload -> external flash
    def _stage(self, payload):
        n = self.ext.write(self.g_dl_address, payload)
        self.g_dl_address += n
        self.written += n
        return n

    def _bootflag_write0(self):             # bootflag.c: bootflag_write(0) -> 0x456 at 0x50FE
        self.bootflag_50fe = 0x456

    # console.c: dsp_update -- process the packet now in u2_packet
    def dsp_update(self):
        v14 = self.u2[6] << 8 | self.u2[5]          # (g8_27c1 << 8) + g8_27c0 : payload length
        v10 = (self.u2[3] << 8) + (self.u2[2] << 2) + (self.u2[1] << 8) + self.u2[0]  # index (stock bug kept)
        v8 = self.u2[4]                             # g8_27bf : data type
        v14 += 10
        if not (v14 <= 1039 and v10 != 0):
            # malformed/short: dsp_update retries this packet up to 10 times, then gives up
            self.g16_3c7c += 1
            if self.g16_3c7c <= 10:
                self.u2 = bytearray(1024)
                self.update_download_start(PKT_SIZE, self.g_dl_retries)
            else:
                self.g16_3c7c = 0
                self.log("packet rejected (v14=%d v10=%d) and given up" % (v14, v10))
            return
        v12 = v14 - 3
        v2 = sum(self.u2[i] for i in range(v12)) & 0xFFFF   # 16-bit sum of header + payload
        v6 = (self.u2[v14 - 2] << 8) + self.u2[v14 - 3]     # the sum the module put in the packet
        if self.g8_3c74 == 1:                                # UART2 timeout -> force a mismatch
            v2 = 255
            self.g8_3c74 = 0
        if v6 == v2:
            self.g16_3c7c = 0
            payload = bytes(self.u2[HDR:HDR + (v14 - 10)])
            if v8 in (TYPE_LAST, 3):
                # last packet: write it, then finalize (PIC target)
                if self.g_dl_address != 0:
                    self._stage(payload)
                self.g_dl_address = 0
                self.g_dl_retries = 0
                self.log("download completed")
                if self.g_dl_target != 1:
                    return
                self.log("0x26 (App->BL2): bootflag_write(0), jump_to(0x200)")
                self._bootflag_write0()
                self.OSCTUN = 0
                self.jumped = True
                return
            elif v8 in (TYPE_MORE, 2):
                # a middle packet: write it and ask for the next
                self.g_dl_retries += 1
                self._stage(payload)
                self.u2 = bytearray(1024)
                self.update_download_start(PKT_SIZE, self.g_dl_retries)
                return
            else:
                return
        else:
            # checksum mismatch: retry the same packet, trimming OSCTUN, up to 40 times
            if self.g16_3c7c <= 39:
                self.g16_3c7c += 1
                self.g8_3c73 += 1
                if ((self.g8_3c73 >> 1) + 11) > 31:
                    self.log("OSC reached the max value, failed")
                else:
                    v0 = (74 - (self.g8_3c73 >> 1)) & 0xFF
                    if (self.g8_3c73 ^ 1) & 1:
                        self.OSCTUN = (v0 + 192) & 0xFF if v0 > 63 else v0
                    else:
                        self.OSCTUN = ((self.g8_3c73 >> 1) + 11) & 0xFF
                    self.log("checksum mismatch on packet %d: tune OSCTUN=0x%02x, resend"
                             % (self.g_dl_retries, self.OSCTUN))
                self.u2 = bytearray(1024)
                self.update_download_start(PKT_SIZE, self.g_dl_retries)
            else:
                self.g16_3c7c = 0
                self.OSCTUN = 0
                self.log("packet %d failed too many times" % self.g_dl_retries)


class Module:
    """The CR870 module answering a 0x9F request with the packet, in the format dsp_update() reads."""

    def __init__(self, image, corrupt_once=None):
        self.image = image
        self.npackets = (len(image) + PKT_SIZE - 1) // PKT_SIZE
        self.corrupt_once = corrupt_once    # packet number to send once with a bad checksum
        self.corrupted = set()

    def serve(self, pic, size, num):
        off = (num - 1) * size
        payload = self.image[off:off + size]
        last = (off + len(payload)) >= len(self.image)
        typ = TYPE_LAST if last else TYPE_MORE
        length = len(payload)
        pkt = bytearray(HDR + length + 3)   # header + payload + sum(2) + trailing(1)
        pkt[0] = num & 0xFF                  # index bytes: only need v10 != 0 (used for the progress line)
        pkt[1] = 0
        pkt[2] = 0
        pkt[3] = (num >> 8) & 0xFF
        pkt[4] = typ                         # g8_27bf : data type
        pkt[5] = length & 0xFF               # g8_27c0 : length lo
        pkt[6] = (length >> 8) & 0xFF        # g8_27c1 : length hi
        pkt[HDR:HDR + length] = payload
        cksum = sum(pkt[: HDR + length]) & 0xFFFF
        if self.corrupt_once is not None and num == self.corrupt_once and num not in self.corrupted:
            cksum ^= 0xFFFF                  # one bad packet, to exercise the retry/OSCTUN path
            self.corrupted.add(num)
        pkt[HDR + length] = cksum & 0xFF
        pkt[HDR + length + 1] = (cksum >> 8) & 0xFF
        # deliver over "UART2": fill u2_packet and the header globals dsp_update reads
        pic.u2 = bytearray(1024)
        pic.u2[: len(pkt)] = pkt


def run(image, corrupt_once=None, verbose=False):
    ext = ExtFlash()
    pic = Pic(ext, total_len=len(image), verbose=verbose)
    module = Module(image, corrupt_once=corrupt_once)

    requests = 0
    resends = 0
    seen = set()
    pic.update_download_start(PKT_SIZE, pic.g_dl_retries)   # the PIC kicks the download off
    guard = module.npackets * 4 + 100                       # never loop forever
    while pic.pending is not None and not pic.jumped and guard > 0:
        guard -= 1
        size, num = pic.pending
        pic.pending = None
        requests += 1
        if num in seen:
            resends += 1
        seen.add(num)
        module.serve(pic, size, num)
        pic.dsp_update()

    # --- checks -------------------------------------------------------------------------------
    problems = []
    if not pic.jumped:
        problems.append("the PIC never finalized (no jump to 0x0200)")
    if pic.bootflag_50fe != 0x456:
        problems.append("boot flag 0x50FE != 0x456 (bootflag_write(0) not reached)")
    staged = ext.read(STAGE_BASE, len(image))
    if staged != image:
        first = next((i for i in range(len(image)) if staged[i] != image[i]), -1)
        problems.append("staged external flash != image (first diff at 0x%x)" % first)
    if pic.written != len(image):
        problems.append("staged %d bytes, image is %d" % (pic.written, len(image)))
    if module.npackets != 604 and len(image) == 309248:
        problems.append("expected 604 packets, split into %d" % module.npackets)

    print("image:        %d bytes, %d packets of %d" % (len(image), module.npackets, PKT_SIZE))
    print("9F requests:  %d (%d were resends)" % (requests, resends))
    print("staged:       0x%06x..0x%06x, %d bytes" % (STAGE_BASE, STAGE_BASE + pic.written, pic.written))
    print("finalize:     bootflag 0x50FE=0x%s, jump_to(0x200)=%s"
          % ("%03x" % pic.bootflag_50fe if pic.bootflag_50fe is not None else "none", pic.jumped))
    if corrupt_once is not None:
        print("corruption:   packet %d sent once with a bad checksum; OSCTUN ended at 0x%02x"
              % (corrupt_once, pic.OSCTUN))
    if problems:
        for p in problems:
            print("FAIL: " + p)
        return 1
    print("PASS: image transferred and verified byte-exact; PIC would stage it and enter its bootloader")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--image", help="raw PIC-FW download (309248 B = 604*512); the stock firmware, not in this repo")
    ap.add_argument("--corrupt", type=int, metavar="N", help="send packet N once with a bad checksum (retry/OSCTUN path)")
    ap.add_argument("--verbose", action="store_true", help="log every PIC step")
    args = ap.parse_args()

    if not args.image:
        ap.error("pass --image (the raw PIC-FW download, e.g. mcu-pic/original/501app_conv_div0002.bin)")
    if not os.path.exists(args.image):
        sys.exit("no such image: %s" % args.image)
    image = open(args.image, "rb").read()
    if len(image) % PKT_SIZE != 0:
        print("note: image is not a multiple of %d; the last packet is short" % PKT_SIZE)
    sys.exit(run(image, corrupt_once=args.corrupt, verbose=args.verbose))


if __name__ == "__main__":
    main()
