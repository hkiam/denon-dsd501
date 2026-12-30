# musb: the USB host controller, for Nokia's 2.6.24.7

The module's USB block is a Mentor MUSB (MHDRC, RTL 1.700; seven endpoints each way, 8 KB of FIFO RAM, no DMA) at
0xB0000000, IRQ 8. Nokia's kernel drives it with its own `sulu-usb-hcd`, built in, which rejects interrupt transfers and
leaves out the data stage of control OUT: enough for a memory stick, not for a Bluetooth adapter. `musb_sulu.ko` is
Linux's own driver in its place, only in the Denon DSD-501's image, loaded before `bthci` (`module/os/os.toml`
`[bluetooth]`). It takes every USB device there, so a memory stick runs through it too.

## The source
linux-omap's `drivers/usb/musb` and `include/linux/usb/musb.h` at the tag `v2.6.24-omap1` (`3ca40ae9cd60`,
https://git.kernel.org/pub/scm/linux/kernel/git/tmlind/linux-omap.git), GPL-2.0: the driver as it was for this kernel's
version, before mainline had it. Host side only, PIO only. Our changes are the `MUSB_SULU` ones in `musb_core.c` and
`musb_core.h`, and:

- `sulu.h`: this core's configuration, included before every file.
- `sulu.c`: taking the controller from `sulu-usb-hcd`, and the platform device.

## Never end the session
Once the session bit in DEVCTL is cleared, the next session comes up as a B-device (DEVCTL 0x99, no host) until the module
restarts; why is not known. `sulu-usb-hcd` clears it when it is unbound. So `sulu_take()` holds the block's clock and
points the old driver at plain memory first, and this driver never writes DEVCTL without that bit: not when it stops,
not on babble, not on a VBUS error (the PIC switches the socket's power). A device that is there already gives no CONNECT
interrupt then, so `musb_start()` makes one up.

`sulu_take()` relies on that kernel's binary: it checks the registers' physical address and the core's version before
it touches anything, and otherwise leaves the old driver in place (`insmod musb_sulu: ...` in the boot's log).

## Looking inside
`echo 3 > /sys/module/musb_sulu/parameters/debug` logs to dmesg (0: quiet, the default). Healthy: `start, devctl 5d` with
a full speed device in the socket.
