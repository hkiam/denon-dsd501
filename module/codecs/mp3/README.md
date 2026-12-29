# MP3 decoder (fixed point)

FFmpeg's fixed-point MPEG audio decoder (layers 1-3, MPEG-1/2/2.5), cut out of libavcodec, for the Denon DSD-501's
internet radio (`module/os/apps/denon-radio`). LGPL-2.1-or-later (`ffmpeg/COPYING.LGPLv2.1`).

| File | |
|---|---|
| `ffmpeg/` | the decoder's files from FFmpeg 9.1, as `tools/import.sh` makes them: without their libav `#include`s and the MPEG-4 channel layouts; not edited by hand |
| `av.h` | the little of libavutil and libavcodec they use, ours |
| `mp3dec.c`, `mp3dec.h` | a frame in, 16-bit PCM out: the interface, ours |
| `rust/` | crate `zd1-mp3` |
| `check/mp3check.c` | `dump` (the PCM), `fuzz` (mutated frames under ASan/UBSan), `bench` (speed on the unit); its build line first |

## Checked [2026-12-29]
- Against FFmpeg's own `mp3` (fixed) decoder: not one sample differs; 128 kbit/s at 48 kHz, 320 at 44.1 kHz, 22.05 kHz
  mono (MPEG-2), 32 kHz, and layer 2 at 192 kbit/s.
- Mutated frames (bit flips, cut short, random bytes) under ASan/UBSan: no fault.
- On the unit, the decoder alone: 20 % of the ARM926 at 128, 192 and 320 kbit/s [HW]. The whole radio: 26-37 %.
