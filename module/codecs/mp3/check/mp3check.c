/* mp3check: the MP3 decoder (../mp3dec.c) over a raw stream.
 *
 *   mp3check dump FILE.mp3 OUT.raw      our PCM (s16le, interleaved): the same as `ffmpeg -c:a mp3 -i FILE.mp3 -f s16le`
 *   mp3check fuzz FILE.mp3 [ROUNDS]     the frames with bit flips, cut short, random bytes; under the sanitizers
 *   mp3check bench FILE.mp3             CPU time against the audio's length (on the unit)
 *
 * Host:   cc -std=gnu17 -O2 -w -include av.h -I. -Iffmpeg -o /tmp/mp3check check/mp3check.c mp3dec.c \
 *            ffmpeg/{mpegaudio,mpegaudiodec_common,mpegaudiodecheader,mpegaudiodata,mpegaudiotabs,mpegaudiodsp_data,mpegaudiodsp_fixed,dct32_fixed,vlc}.c -lm
 * Fuzz:   the same with -O1 -g -fsanitize=address,undefined */
#include <stdio.h>
#include <sys/resource.h>
#include "mp3dec.h"

static double cpu(void)
{
    struct rusage u;
    getrusage(RUSAGE_SELF, &u);
    return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) / 1e6;
}
static uint32_t rnd(void)
{
    static uint32_t x = 1;
    x ^= x << 13, x ^= x >> 17, x ^= x << 5;
    return x;
}

int main(int c, char **v)
{
    FILE *f = c > 2 ? fopen(v[2], "rb") : NULL;
    if (!f)
        return fprintf(stderr, "mp3check dump|fuzz|bench FILE.mp3 ...\n"), 2;
    fseek(f, 0, SEEK_END);
    long n = ftell(f), at = 0;
    rewind(f);
    uint8_t *b = calloc(1, n + MP3_PADDING);
    n = fread(b, 1, n, f);
    fclose(f);
    int fuzz = !strcmp(v[1], "fuzz"), rounds = fuzz ? c > 3 ? atoi(v[3]) : 20 : 1;
    FILE *o = !strcmp(v[1], "dump") && c > 3 ? fopen(v[3], "wb") : NULL;
    static int16_t pcm[2 * MP3_MAX_SAMPLES];
    void *d = calloc(1, mp3_state_size());
    mp3_init(d);
    struct mp3_info i = {0};
    long long samples = 0;
    int frames = 0, bad = 0;
    double t = cpu();
    for (int r = 0; r < rounds; r++)
        for (at = 0; at + 4 <= n;) {
            if (mp3_header(b + at, &i) != 0 || at + i.frame_size > n) {
                at++;
                continue;
            }
            /* a block of its own, for the sanitizer to see its end */
            uint8_t *one = malloc(i.frame_size + MP3_PADDING);
            uint32_t len = i.frame_size;
            memcpy(one, b + at, len);
            memset(one + len, 0, MP3_PADDING);
            at += len;
            if (fuzz && r > 0) {
                int how = rnd() % 8;
                if (how < 4)
                    for (int k = rnd() % 12; k >= 0; k--)
                        one[rnd() % len] ^= 1 << rnd() % 8;
                else if (how == 4)
                    for (uint32_t k = 4; k < len; k++)
                        one[k] = rnd();
                else if (how == 5)
                    one[1] = rnd(), one[2] = rnd(), one[3] = rnd();
                else if (how == 6)
                    len = rnd() % (len + 1);
            }
            int got = mp3_decode(d, one, len, pcm, &i);
            free(one);
            frames++;
            if (got < 0) {
                bad++;
                continue;
            }
            samples += got;
            if (o)
                fwrite(pcm, 2 * i.channels, got, o);
        }
    t = cpu() - t;
    double sec = i.rate ? (double)samples / i.rate : 0;
    printf("%d frames, %d refused, %d Hz, %d ch, %.1f s: %.2f s CPU = %.1f %%\n", frames, bad, i.rate, i.channels, sec, t,
           100 * t / sec);
    return 0;
}
