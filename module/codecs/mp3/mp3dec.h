/* MPEG-1/2/2.5 audio (MP3; layers 1 and 2 too) to 16-bit samples, in fixed point: FFmpeg's decoder behind a small door. */
#ifndef ZD1_MP3DEC_H
#define ZD1_MP3DEC_H
#include <stdint.h>

#define MP3_MAX_SAMPLES 1152     /* a frame's, per channel */
#define MP3_FRAME_MAX 2880       /* bytes: 320 kbit/s layer 2 at 32 kHz */
#define MP3_PADDING 64           /* bytes that may be read (never used) behind a frame */

struct mp3_info {
    int32_t rate, channels, samples, kbps, frame_size;
};

/* A frame header's 4 bytes: 0 and what it says, or -1: none (or free format, which nobody sends). */
int mp3_header(const uint8_t *h, struct mp3_info *info);

uint32_t mp3_state_size(void);
/* `d`: mp3_state_size() bytes, 8-byte aligned. Not from two threads at once: the first makes the tables. */
void mp3_init(void *d);
/* One whole frame of `len` bytes, MP3_PADDING behind it. `pcm`: 2 * MP3_MAX_SAMPLES, interleaved. The samples per
 * channel; < 0: a frame that can't be decoded (the first after a gap: the bits it needs are in one before it). */
int mp3_decode(void *d, const uint8_t *frame, uint32_t len, int16_t *pcm, struct mp3_info *info);
#endif
