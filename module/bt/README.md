# btd: the speaker as a Bluetooth loudspeaker

A2DP sink (SBC) and AVRCP (keys, title, absolute volume) on BlueKitchen's **BTstack**, pinned in `os.toml` `[bluetooth]`.
BTstack is free for personal, non-commercial use only: an image with btd in it must not be sold. `btd.c`'s head has the
command line and both directions of its pipe.

- `nix build .#btd`: static, for the speaker. On a Mac or PC: `make -f module/bt/Makefile BTSTACK=... OUT=...`.
- Realtek's RTL8761BU loses its firmware with the power: btd loads `blobs/realtek` at each start.
- `denon/tools/bt_sim.py` tests it against simulated phones (Bumble) and a simulated RTL8761BU, without radio.
  `--serve PORT`: a phone for the speaker itself (`denon-bt --hci tcp:MAC:PORT`).
