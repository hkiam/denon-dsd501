/*
 * FFmpeg's fixed-point MPEG audio decoder (ffmpeg/, LGPL-2.1-or-later) behind mp3dec.h. This file is part of it: the
 * same license.
 */
#include "ffmpeg/mpegaudiodec_fixed.c"
#include "ffmpeg/dct32.h"
#include "mp3dec.h"

/* mpegaudiodsp.c without the floating point's half: the windows of the inverse MDCT */
av_cold void ff_mpadsp_init(MPADSPContext *s) {
    static AVOnce once = AV_ONCE_INIT;
    s->apply_window_fixed = ff_mpadsp_apply_window_fixed;
    s->dct32_fixed = ff_dct32_fixed;
    s->imdct36_blocks_fixed = ff_imdct36_blocks_fixed;
    if (once)
        return;
    once = 1;
    for (int i = 0; i < 36; i++) {
        for (int j = 0; j < 4; j++) {
            if (j == 2 && i % 3 != 1)
                continue;
            double d = sin(M_PI * (i + 0.5) / 36.0);
            if (j == 1) {
                if (i >= 30)
                    d = 0;
                else if (i >= 24)
                    d = sin(M_PI * (i - 18 + 0.5) / 12.0);
                else if (i >= 18)
                    d = 1;
            } else if (j == 3) {
                if (i < 6)
                    d = 0;
                else if (i < 12)
                    d = sin(M_PI * (i - 6 + 0.5) / 12.0);
                else if (i < 18)
                    d = 1;
            }
            d *= 0.5 * IMDCT_SCALAR / cos(M_PI * (2 * i + 19) / 72);
            int at = j == 2 ? i / 3 : i < 18 ? i : i + (MDCT_BUF_SIZE / 2 - 18);
            ff_mdct_win_fixed[j][at] = d / (1 << 5) * (1LL << 32) + 0.5;
        }
    }
    for (int j = 0; j < 4; j++) {
        for (int i = 0; i < MDCT_BUF_SIZE; i += 2) {
            ff_mdct_win_fixed[j + 4][i] = ff_mdct_win_fixed[j][i];
            ff_mdct_win_fixed[j + 4][i + 1] = -ff_mdct_win_fixed[j][i + 1];
        }
    }
}

int mp3_header(const uint8_t *h, struct mp3_info *info) {
    MPADecodeHeader2 m = {0};
    uint32_t v = AV_RB32(h);
    if (ff_mpa_check_header(v) < 0 || ff_mpegaudio_decode_header(&m, v) != 0)
        return -1;
    info->rate = m.sample_rate;
    info->channels = m.nb_channels;
    info->samples = m.layer == 1 ? 384 : m.layer == 3 && m.lsf ? 576 : 1152;
    info->kbps = m.bit_rate / 1000;
    info->frame_size = m.frame_size;
    return 0;
}

struct state {
    AVCodecContext avctx;
    MPADecodeContext mp3;
};

uint32_t mp3_state_size(void) { return sizeof(struct state); }

void mp3_init(void *d) {
    struct state *s = d;
    memset(s, 0, sizeof *s);
    s->avctx.priv_data = &s->mp3;
    s->avctx.codec_id = AV_CODEC_ID_MP3;
    s->avctx.request_sample_fmt = AV_SAMPLE_FMT_S16; /* interleaved */
    decode_init(&s->avctx);
}

int mp3_decode(void *d, const uint8_t *frame, uint32_t len, int16_t *pcm, struct mp3_info *info) {
    struct state *s = d;
    uint8_t *planes[2] = {(uint8_t *)pcm, NULL};
    AVFrame out = {0, planes};
    AVPacket in = {(uint8_t *)frame, (int)len};
    int got = 0;
    if (len < HEADER_SIZE || mp3_header(frame, info) != 0 || info->frame_size > (int32_t)len)
        return -1;
    s->avctx.priv_data = &s->mp3; /* it may have moved */
    s->mp3.avctx = &s->avctx;
    if (decode_frame(&s->avctx, &out, &got, &in) < 0 || !got)
        return -1;
    return out.nb_samples;
}
