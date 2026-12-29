/*
 * What FFmpeg's MPEG audio decoder (ffmpeg/) needs of libavutil and libavcodec, and no more. Included ahead of each of
 * its files (cc -include av.h). Parts after libavutil's macros.h, common.h, intreadwrite.h, attributes.h (LGPL-2.1-or-later).
 */
#pragma once
#include <assert.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef __arm__
#define ARCH_ARM 1
#else
#define ARCH_ARM 0
#endif
#if defined(__arm__) && !defined(__thumb__)
#define HAVE_INLINE_ASM 1
#else
#define HAVE_INLINE_ASM 0
#endif
#define HAVE_ARMV5TE_INLINE HAVE_INLINE_ASM
#define HAVE_ARMV6_INLINE   0
#define ARCH_AARCH64        0
#define ARCH_MIPS           0
#define ARCH_PPC            0
#define ARCH_X86            0
#if UINTPTR_MAX > 0xFFFFFFFF
#define HAVE_FAST_64BIT 1
#else
#define HAVE_FAST_64BIT 0
#endif
#define HAVE_THREADS                 0
#define CONFIG_SMALL                 0
#define CONFIG_HARDCODED_TABLES      0
#define CONFIG_SAFE_BITSTREAM_READER 1
/* the decoders' descriptors stay out: ../mp3dec.c calls the code behind them */
#define CONFIG_MP1_DECODER         0
#define CONFIG_MP2_DECODER         0
#define CONFIG_MP3_DECODER         0
#define CONFIG_MP3ADU_DECODER      0
#define CONFIG_MP3ADUFLOAT_DECODER 0
#define CONFIG_MP3ON4_DECODER      0
#define CONFIG_MP3ON4FLOAT_DECODER 0

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_SQRT2
#define M_SQRT2 1.41421356237309504880
#endif

#define av_always_inline      inline __attribute__((always_inline))
#define av_noinline           __attribute__((noinline))
#define av_const              __attribute__((const))
#define av_pure               __attribute__((pure))
#define av_cold               __attribute__((cold))
#define av_unused             __attribute__((unused))
#define av_flatten            __attribute__((flatten))
#define av_uninit(x)          x
#define av_fallthrough        __attribute__((fallthrough))
#define av_builtin_constant_p __builtin_constant_p
#define av_printf_format(f, a)
#define av_assert0(x)               ((void)0)
#define av_assert1(x)               ((void)0)
#define av_assert2(x)               ((void)0)
#define attribute_visibility_hidden __attribute__((visibility("hidden")))
#define FF_VISIBILITY_PUSH_HIDDEN   _Pragma("GCC visibility push(hidden)")
#define FF_VISIBILITY_POP_HIDDEN    _Pragma("GCC visibility pop")
#define EXTERN                      extern attribute_visibility_hidden
/* our state comes from Rust, 8-byte aligned; no SIMD here wants more */
#define DECLARE_ALIGNED(n, t, v)  t __attribute__((aligned(8))) v
#define LOCAL_ALIGNED_16(t, v, s) t __attribute__((aligned(8))) v s

/* signed in FFmpeg's checked builds, unsigned in the others: it may wrap */
#define SUINT   unsigned
#define SUINT32 uint32_t

#define FFMAX(a, b)     ((a) > (b) ? (a) : (b))
#define FFMIN(a, b)     ((a) > (b) ? (b) : (a))
#define FFMIN3(a, b, c) FFMIN(FFMIN(a, b), c)
#define FFABS(a)        ((a) >= 0 ? (a) : (-(a)))
#define FFSWAP(type, a, b)                                                                                             \
    do {                                                                                                               \
        type swap_ = b;                                                                                                \
        b = a;                                                                                                         \
        a = swap_;                                                                                                     \
    } while (0)
#define FF_ARRAY_ELEMS(a) (sizeof(a) / sizeof((a)[0]))
#define FFALIGN(x, a)     (((x) + (a) - 1) & ~((a) - 1))

#define AV_RB16(p) ((uint32_t)(((const uint8_t *)(p))[0] << 8 | ((const uint8_t *)(p))[1]))
static av_always_inline uint32_t AV_RB32(const void *p) {
    const uint8_t *b = p;
    return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3];
}
#define AV_RB64(p) ((uint64_t)AV_RB32(p) << 32 | AV_RB32((const uint8_t *)(p) + 4))
static av_always_inline uint32_t AV_RL32(const void *p) {
    const uint8_t *b = p;
    return (uint32_t)b[3] << 24 | b[2] << 16 | b[1] << 8 | b[0];
}
#define AV_WB32(p, v)                                                                                                  \
    do {                                                                                                               \
        uint8_t *b_ = (void *)(p);                                                                                     \
        uint32_t v_ = (v);                                                                                             \
        b_[0] = v_ >> 24, b_[1] = v_ >> 16, b_[2] = v_ >> 8, b_[3] = v_;                                               \
    } while (0)
typedef uint32_t __attribute__((may_alias)) av_alias32;
typedef uint64_t __attribute__((may_alias)) av_alias64;
#define AV_RN32A(p)     (*(const av_alias32 *)(p))
#define AV_WN32A(p, v)  (*(av_alias32 *)(p) = (v))
#define AV_COPY64(d, s) memcpy(d, s, 8)

static av_always_inline av_const int av_log2(unsigned v) { return 31 - __builtin_clz(v | 1); }
#define av_log2_16bit       av_log2
#define av_unreachable(why) __builtin_unreachable()
static av_always_inline av_const int16_t av_clip_int16(int a) {
    return (a + 0x8000U) & ~0xFFFF ? (a >> 31) ^ 0x7FFF : a;
}
static av_always_inline av_const int av_clip(int a, int lo, int hi) { return a < lo ? lo : a > hi ? hi : a; }

#define AVERROR(e)           (-(e))
#define AVERROR_INVALIDDATA  (-1000)
#define AVERROR_PATCHWELCOME (-1001)
#define AVERROR_BUG          (-1002)
#define EINVAL               22
#define ENOMEM               12

/* what it says about a broken stream: nobody reads it */
#define av_log(...)                ((void)0)
#define ff_dlog(...)               ((void)0)
#define ff_tlog(...)               ((void)0)
#define avpriv_request_sample(...) ((void)0)

/* mp3dec.c sets the tables up once, before any stream */
typedef int AVOnce;
#define AV_ONCE_INIT 0
static inline void ff_thread_once(AVOnce *once, void (*f)(void)) {
    if (!*once) {
        *once = 1;
        f();
    }
}

#define av_malloc             malloc
#define av_malloc_array(n, s) calloc(n, s)
#define av_mallocz(s)         calloc(1, s)
#define av_free               free
#define av_freep(p)                                                                                                    \
    do {                                                                                                               \
        free(*(void **)(p));                                                                                           \
        *(void **)(p) = NULL;                                                                                          \
    } while (0)
#define av_realloc_f(p, n, s) realloc(p, (size_t)(n) * (s))

/* the few codes of a table, in order */
#define AV_QSORT(p, num, type, cmp)                                                                                    \
    do {                                                                                                               \
        for (int i_ = 1; i_ < (num); i_++)                                                                             \
            for (int k_ = i_; k_ > 0 && cmp((p) + k_ - 1, (p) + k_) > 0; k_--)                                         \
                FFSWAP(type, (p)[k_ - 1], (p)[k_]);                                                                    \
    } while (0)

#define R2(n) n, n + 2 * 64, n + 1 * 64, n + 3 * 64
#define R4(n) R2(n), R2(n + 2 * 16), R2(n + 1 * 16), R2(n + 3 * 16)
#define R6(n) R4(n), R4(n + 2 * 4), R4(n + 1 * 4), R4(n + 3 * 4)
static const uint8_t av_unused ff_reverse[256] = {R6(0), R6(2), R6(1), R6(3)};
#undef R2
#undef R4
#undef R6

/* libavcodec's types, as far as the decoder touches them */
enum { AV_SAMPLE_FMT_S16, AV_SAMPLE_FMT_S16P };
enum AVCodecID {
    AV_CODEC_ID_NONE,
    AV_CODEC_ID_MP1,
    AV_CODEC_ID_MP2,
    AV_CODEC_ID_MP3,
    AV_CODEC_ID_MP3ADU,
    AV_CODEC_ID_MP3ON4,
    AV_CODEC_ID_AHX
};
enum {
    AV_EF_CRCCHECK = 1,
    AV_EF_BITSTREAM = 2,
    AV_EF_BUFFER = 4,
    AV_EF_EXPLODE = 8,
    AV_EF_COMPLIANT = 16,
    AV_EF_AGGRESSIVE = 32
};
enum { AV_INPUT_BUFFER_PADDING_SIZE = 64 };
typedef struct AVChannelLayout {
    int nb_channels;
} AVChannelLayout;
#define AV_CHANNEL_LAYOUT_MONO      {1}
#define AV_CHANNEL_LAYOUT_STEREO    {2}
#define av_channel_layout_uninit(l) ((void)0)
typedef struct AVCodecContext {
    void *priv_data;
    enum AVCodecID codec_id;
    int request_sample_fmt, sample_fmt, err_recognition, frame_size, sample_rate;
    int64_t bit_rate;
    AVChannelLayout ch_layout;
} AVCodecContext;
typedef struct AVFrame {
    int nb_samples;
    uint8_t **extended_data;
} AVFrame;
typedef struct AVPacket {
    uint8_t *data;
    int size;
} AVPacket;
#define ff_get_buffer(a, f, x) ((void)(f), 0) /* mp3dec.c gave it one */
typedef uint32_t AVCRC;
#define AV_CRC_16_ANSI      0
#define av_crc_get_table(x) NULL /* not asked to check */
#define av_crc(t, c, b, n)  (c)
