# bthci: a USB Bluetooth adapter on Nokia's 2.6.24.7

That kernel has neither a Bluetooth stack nor usbfs, so `bthci.ko` gives the adapter to a program as `/dev/bthci0`: H4
(a type byte, then the packet) both ways, one opener at a time; `ioctl BTHCI_ID` says vendor and product. `raw=1` takes any
USB device and only reads its descriptors: a test without an adapter. Built like `module/wifi`'s modules
(`nix/module/wifi.nix`), only in the Denon DSD-501's image. SCO (telephony) isn't passed.
Nokia's own USB host driver can't drive such an adapter: `musb_sulu.ko` (`module/musb`) must be loaded first.

`btd` (`module/bt`) speaks Bluetooth over it, `denon-bt` (`module/os/apps/denon-bt`) starts that.
