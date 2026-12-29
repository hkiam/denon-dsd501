# Vendor binaries (not in the repo — fetch your own)

The tools, the emulator, the builds and a recovery need vendor binaries: B&W / BridgeCo firmware from 2010–2015 and the
pieces of Nokia's Linux our module OS runs on. They are **not** committed here — `.gitignore` keeps the whole `blobs/`
tree out of git except this README and the redistributable Realtek firmware (`realtek/`). Fetch or extract your own:
the `Source` columns below say where each comes from — some from your own device (`fburn rd`), some from archive.org or
B&W's Recovery Utility. The full image only builds once they are in place (`nix/os-image.nix`). None of them holds
per-unit data (MAC, settings, Wi-Fi): that lives in `units/` (gitignored) and is rebuilt from a MAC by
`tools/zeppelin/recover/mkunit.py`. By model: `zd1/` the Zeppelin Air (the emulator base, same SoC family as the
Denon); what the module images share: `dm870/` (B&W's module images' common part) and `nokia-hd1/` (the Linux our
module OS runs on). The device-specific Denon stage-1 is separate, in `denon/blobs/` (see its README).
`tools/zeppelin/paths.py` names them for the tools.

## `zd1/`: the Zeppelin Air

| File | Bytes | sha256 | What | Source |
|---|---|---|---|---|
| `module/bl1.enc` | 65536 | `b2d406d2…dc7c860` | module BL1 as stored in NAND block 0 (encrypted, ROM-decrypted; used extent 0x869C) | `fburn rd` of our unit; identical to the archive.org dump's block 0 |
| `module/bl1.plain` | 34464 | `fba3b527…f7eb7654b` | BL1 decrypted, as it runs at SRAM 0x400000 | SRAM capture at stage-2 entry (`re/netmodule/bl1/README.md`), 2026-10-19 |
| `module/bl1.run` | 35336 | `58f30c4d…f2e9b92c9` | BL1, re-runnable: the stage-2-entry SRAM capture (`re/netmodule/bl1/sram_at_stage2_entry.bin`) cut at BL1's end 0x8A08, the scatter-load call at 0x400010 replaced by `b 0x400688` (the C entry; its data is already unpacked, in the post-boot state). What `zemu run --nand --real-bl1` executes | made from that capture (`re/netmodule/bl1/README.md`), 2026-10-23 |
| `module/bl2.bin` | 798720 | `fefd9a49…30181c` | module BL2 partition from NAND 0xA0000 (MetaInfo header + BL2, CRC OK) | `fburn rd` of our unit |
| `module/app_DMP.bcd` | 6847488 | `568bc824…f8b11b8dd` | stock module image (app + factory CnE + resources), JukeBlox 3.8.0.9112 | B&W `zd1v20405.zip` / Recovery Utility |
| `module/cne.bin` | 69096 | `ff4bed39…6e945592` | its factory CnE (`.bcd` section 1, `TCPIPTunnel = 'REMOTE_REGISTERS'`), the CnE of `os.bcd` | `app_DMP.bcd`, section 1 |

## `dm870/`: the module images' common part

| File | Bytes | sha256 | What | Source |
|---|---|---|---|---|
| `preloader.bin` | 8016 | `77934b1d…4f4b76b1` | B&W's stage 1 (the SDRAM/clock/NAND preloader, run from SRAM at 0x40DA00): an app section's bytes 0x40-0x1F8F, behind the boot header `mkbcd.py` writes; the same across B&W's module images | `zd1/module/app_DMP.bcd` section 0 |

## `nokia-hd1/`: Nokia's Linux for the module's chip

Nokia's Home Music / HD-1 runs Linux (BCoLinux 2.2.1, kernel 2.6.24.7 `mach-sulu`) on the CR870's SoC family; its
kernel and drivers are what our module OS runs on (`re/netmodule/NOKIA_HD1.md`, `module/os/os.toml`). Taken from a
third party's full NAND dump, archive.org item `nokia-hd-1-dump`, file `mtd0-11ro.zip` (sha256 `2f0582e3…f8c4d00`,
sha1 `ba009444…31994aad7`); unmodified, and checked against a fresh extraction (2026-10-25):

| Path | What | From |
|---|---|---|
| `kernel.bin` (2986200 B, sha256 `66763b00…e3d2eff`) | Kernel_A, the ARM Image | `mtd6ro` (sha256 `897b49c1…4649d83`): gzip stream at 0x3380, inflated |
| `rootfs/` | the part of Nokia's root filesystem we use: the 9 kernel modules in `os.toml [vendor]` (Wi-Fi, AV, sound, Warp), the Wi-Fi firmware, `.rootfs-version` (2009-10-01). | `mtd7ro` (sha256 `0b47be3e…0bc1f91`), JFFS2, extracted with jefferson |
| `wslsepp_warp.bin` (27268 B, sha256 `f44a9e34…0a6d00b6c`) | Nokia's WarpSol: the Warp1 program their app loads (linked at 0x61FC0000; `docs/module/warp.md`), for `tools/zeppelin/warp` | the symbol `wslsepp_warp` in `rootfs/home/root/JukeBlox_Release_ELX` (sha256 `33ea9045…1b904af02`; the app itself is not kept), cut by `tools/zeppelin/warp/warpblob.py` |

No per-unit data: the dump's settings partitions are not here.

## `realtek/`: the firmware of a Bluetooth adapter

What an RTL8761BU (the TP-Link UB500's chip) is given at each start, by btd (`module/bt`), in the Denon DSD-501's image
only. From linux-firmware (`rtl_bt/`, kernel.org, 2026-12-28), unmodified; redistributable by its licence there (`LICENCE.rtlwifi_firmware.txt`).

| File | Bytes | sha256 |
|---|---|---|
| `rtl8761bu_fw.bin` | 44484 | `1d7a9597…bbe59edb` |
| `rtl8761bu_config.bin` | 6 | `6c28a3f0…ab45095f` |

Everything else that was downloaded (installers, other devices' firmware, documents) is on archive.org, listed in
`downloads/manifest.json` (`python3 tools/zeppelin downloads fetch`).
