#!/usr/bin/env python3
"""A file to BL2's TFTP server (its menu's "(TFTP)" items): tftp_put.py HOST[:PORT] FILE [REMOTE-NAME]. Octet mode, one
block at a time, resent if no answer comes. Exit status 0: every block was acknowledged (what BL2 made of the file is
on its console)."""
import os
import socket
import struct
import sys
import time


def put(host, port, data, name, say=print):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(2)
    peer = (host, port)
    pkt, want, sent, t0 = b"\0\2" + name.encode() + b"\0octet\0", 0, 0, time.time()
    last = len(data) // 512 + 1
    if last > 0xFFFF:
        sys.exit("too big for TFTP's block numbers")
    while True:
        for _ in range(8):
            s.sendto(pkt, peer)
            try:
                while True:
                    r, who = s.recvfrom(1024)
                    if who[0] != peer[0] or (want and who != peer):
                        continue
                    op, n = struct.unpack_from(">HH", r)
                    if op == 5:
                        sys.exit("block %d: BL2 says error %d %r" % (want, n, r[4:]))
                    if op == 4 and n == want:
                        break
                break
            except socket.timeout:
                say("block %d: no answer, again" % want)
        else:
            sys.exit("block %d: no answer" % want)
        peer = who  # the port it answers from
        if want == last:
            say("%d bytes in %.1f s" % (len(data), time.time() - t0))
            return
        pkt = struct.pack(">HH", 3, want + 1) + data[want * 512 : want * 512 + 512]
        want += 1
        if want % 4000 == 0:
            say("%d %%" % (100 * want // last))


if __name__ == "__main__":
    host, _, port = sys.argv[1].partition(":")
    with open(sys.argv[2], "rb") as f:
        put(host, int(port or 69), f.read(), sys.argv[3] if len(sys.argv) > 3 else os.path.basename(sys.argv[2]))
