/*
 * amp.c -- AD83586-Verstaerker, Lautstaerke, I2C1, RTC.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 24-Bit-Koeffizient in drei aufeinanderfolgende Register schreiben, hoechstes Byte zuerst. */
static inline __attribute__((always_inline)) void write_coeff(uint8_t dev, uint16_t reg, uint16_t lo, uint16_t hi)
{
    amp_write(dev, reg, hi);
    amp_write(dev, reg + 1, lo >> 8);
    amp_write(dev, reg + 2, lo);
}

/* 0x023c46 */
void i2c1_init(void)
{
    i2c1_open(0xc220u, 0x27);
    i2c1_idle();
}

/* 0x023c60 -- AD83586 Reset und Register und EQ */
void amp_init(void)
{
    g_i2c1_busy = 1;
    PIN_LOW(AMP_RESET);
    delay_poll(65530u);
    PIN_HIGH(AMP_RESET);
    delay_poll(65530u);
    delay_poll(65530u);
    PIN_HIGH(AMP_ENABLE);
    delay_poll(65530u);
    delay_poll(65530u);
    uart1_puts(TXT_INITIALIZING_AD83586);
    amp_write_block(AMP1, 0, 0x2c, 0xeb42u);
    uart1_puts(TXT_AMP1);
    amp_write_block(AMP2, 0, 0x2c, 0xeb16u);
    uart1_puts(TXT_AMP2_DONE);
    uart1_puts(TXT_INITIALIZING_AMP_EQ);
    amp_eq_init();
    uart1_puts(TXT_DONE_F087);
    volume_set(0);
    g_i2c1_busy = 0;
}

/* 0x023cd2 -- Lautstaerke fuer Verstaerker und DSP */
void volume_set(uint8_t level)
{
    uint16_t t0, t6;
    uint32_t v0l;

    if (g_dsp_absent == 0) {
        g_i2c1_busy = 1;
        if (g8_36ba == 1) {
            amp_write(AMP1, 3, MEM8(level + 0xef16u));
            if (level == 0) {
                amp_write(AMP1, 4, 0xff);
                amp_write(AMP1, 5, 0xff);
                amp_write(AMP1, 6, 0xff);
            } else {
                amp_write(AMP1, 4, 0x1e);
                amp_write(AMP1, 5, 0x1e);
                amp_write(AMP1, 6, 0x1e);
            }
            amp_write(AMP2, 3, MEM8(level + 0xef16u));
            if (level == 0) {
                amp_write(AMP2, 4, 0xff);
                amp_write(AMP2, 5, 0xff);
                amp_write(AMP2, 6, 0xff);
            } else {
                amp_write(AMP2, 4, 0x18);
                amp_write(AMP2, 5, 0x18);
                amp_write(AMP2, 6, 0x18);
            }
            switch ((uint16_t)g_ctl_reply0) {
            case 0:
                amp_write(AMP2, 2, 0);
                amp_write(AMP1, 2, 0);
                break;
            case 1:
                amp_write(AMP2, 2, 8);
                amp_write(AMP1, 2, 4);
                break;
            case 2:
                amp_write(AMP2, 2, 8);
                amp_write(AMP1, 2, 2);
                break;
            case 3:
                amp_write(AMP1, 2, 8);
                amp_write(AMP2, 2, 4);
                break;
            case 4:
                amp_write(AMP1, 2, 8);
                amp_write(AMP2, 2, 2);
                break;
            default:
                break;
            }
            t0 = level;
            v0l = dsp_command(1, 1, MEM16(t0 + t0 + 0xef7au));
            v0l = dsp_command(1, 0, 0x42);
            dsp_command(0, 0, 0);
            do {
                v0l = dsp_command(0, 0, 0);
            } while (v0l != 0ul);
        } else if (g8_372b != 1) {
            if (level == 0) {
                amp_mute();
                amp_write(AMP2, 3, ROM8(0xef17u));
            } else {
                amp_unmute();
                amp_write(AMP1, 3, MEM8(level + 0xef16u));
            }
            if (level == 0) {
                amp_mute();
                amp_write(AMP2, 3, ROM8(0xef17u));
            } else {
                amp_unmute();
                amp_write(AMP2, 3, MEM8(level + 0xef16u));
            }
            t6 = level;
            v0l = dsp_command(1, 1, MEM16(t6 + t6 + 0xef7au));
            v0l = dsp_command(1, 0, 0x42);
            dsp_command(0, 0, 0);
            do {
                v0l = dsp_command(0, 0, 0);
            } while (v0l != 0ul);
        }
        g_i2c1_busy = 0;
    }
}

/* 0x023ee8 */
void amp_mode_set(uint8_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3)
{
    uint16_t v8, v10, v12, v14, t0, t1, t3, t4, t5, t6;
    uint16_t t7;

    amp_write(arg0, 0x14, arg1);
    t0 = arg2 & 0;
    v8 = arg3 & 0xff;
    v10 = 0;
    t1 = v8;
    v8 = 0;
    v10 = t1;
    t3 = v10;
    v8 = t0;
    v10 = 0;
    amp_write(arg0, 0x15, t3 | v10);
    t4 = arg2 & 0xff00u;
    v12 = arg3 & 0;
    v14 = 0;
    t5 = v12;
    v12 = 0;
    v14 = t5;
    t6 = v12;
    t7 = v14;
    v12 = t4;
    v14 = 0;
    amp_write(arg0, 0x16, ((t7 | v14) << 8) | ((t6 | v12) >> 8));
    amp_write(arg0, 0x17, arg2);
    amp_write(arg0, 0x24, 1);
}

/* 0x023f9e -- Ein Biquad-Satz an Verstaerker */
void amp_eq_write(uint8_t dev, uint16_t index, uint16_t b0_lo, uint16_t b0_hi, uint16_t b1_lo, uint16_t b1_hi, uint16_t b2_lo, uint16_t b2_hi,
                  uint16_t a1_hi, uint16_t a1_lo, uint16_t a2_hi, uint16_t a2_lo)
{
    amp_write(dev, 0x14, index);
    write_coeff(dev, 0x15, b0_lo, b0_hi);
    write_coeff(dev, 0x18, b1_lo, b1_hi);
    write_coeff(dev, 0x1b, b2_lo, b2_hi);
    write_coeff(dev, 0x1e, a1_lo, a1_hi);
    write_coeff(dev, 0x21, a2_lo, a2_hi);
    amp_write(dev, 0x24, 2);                /* Satz uebernehmen */
}

/* 0x0242b4 */
void amp_eq_init(void)
{
    uint16_t v0, i;

    g_i2c1_busy = 1;
    v0 = 0xeb6eu;
    for (i = 0; (int16_t)i <= 19; i++) {
        if (g_cne_step <= 28 && g_start_progress <= 98) {
            buffer_service();
        }
        amp_eq_write(0x60, i * 5, MEM16(v0), MEM16(v0 + 2), MEM16(v0 + 4), MEM16(v0 + 4 + 2), MEM16(v0 + 8),
                     MEM16(v0 + 8 + 2), MEM16(v0 + 12 + 2), MEM16(v0 + 12), MEM16(v0 + 16 + 2), MEM16(v0 + 16));
        v0 += 20;
    }
    for (i = 0; (int16_t)i <= 16; i++) {
        if (g_cne_step <= 28 && g_start_progress <= 98) {
            buffer_service();
        }
        amp_mode_set(0x60, i + 100, MEM16(v0), MEM16(v0 + 2));
        v0 += 4;
    }
    v0 = 0xed42u;
    for (i = 0; (int16_t)i <= 19; i++) {
        if (g_cne_step <= 28 && g_start_progress <= 98) {
            buffer_service();
        }
        amp_eq_write(0x62, i * 5, MEM16(v0), MEM16(v0 + 2), MEM16(v0 + 4), MEM16(v0 + 4 + 2), MEM16(v0 + 8),
                     MEM16(v0 + 8 + 2), MEM16(v0 + 12 + 2), MEM16(v0 + 12), MEM16(v0 + 16 + 2), MEM16(v0 + 16));
        v0 += 20;
    }
    for (i = 0; (int16_t)i <= 16; i++) {
        if (g_cne_step <= 28 && g_start_progress <= 98) {
            buffer_service();
        }
        amp_mode_set(0x62, i + 100, MEM16(v0), MEM16(v0 + 2));
        v0 += 4;
    }
    g_i2c1_busy = 0;
}

/* 0x0243fe */
void i2c1_write(uint8_t dev, uint16_t reg, uint16_t len, uint8_t no_stop, uint16_t src)
{
    uint16_t v0, v2, i;
    volatile struct { uint8_t buf[14]; } loc __attribute__((aligned(2)));

    loc.buf[0] = (reg & 0xff00u) >> 8;
    loc.buf[1] = reg;
    v2 = src;
    i2c1_start();
    v0 = 0;
    while ((I2C1CON & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024518;
        }
    }
    i2c1_putc(dev & 0xfeu);
    v0 = 0;
    while ((I2C1STAT & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024518;
        }
    }
    v0 = 0;
    while (((I2C1STAT >> 8) & 0x80) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024518;
        }
    }
    i2c1_idle();
    i2c1_putc(loc.buf[1]);
    v0 = 0;
    while ((I2C1STAT & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024518;
        }
    }
    v0 = 0;
    while (((I2C1STAT >> 8) & 0x80) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024518;
        }
    }
    i2c1_idle();
    for (i = 0; i < len; i++) {
        i2c1_putc(MEM8(v2));
        v0 = 0;
        while ((I2C1STAT & 1) != 0) {
            v0++;
            if ((int16_t)v0 > 200) {
                goto L_024518;
            }
        }
        v0 = 0;
        while (((I2C1STAT >> 8) & 0x80) != 0) {
            v0++;
            if ((int16_t)v0 > 200) {
                goto L_024518;
            }
        }
        i2c1_idle();
        v2++;
    }
    if (no_stop == 0) {
        i2c1_stop();
    }
    return;
L_024518: ;
    uart1_puts(TXT_I2C1_ERROR);
    i2c1_init();
}

/* 0x02452a */
void i2c1_write_ack(uint8_t dev, uint16_t reg, uint16_t len, uint8_t no_stop, uint16_t src)
{
    uint16_t v0, v2, i;
    volatile struct { uint8_t buf[14]; } loc __attribute__((aligned(2)));

    loc.buf[0] = (reg & 0xff00u) >> 8;
    loc.buf[1] = reg;
    v2 = src;
    i2c1_start();
    v0 = 0;
    while ((I2C1CON & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024644;
        }
    }
    i2c1_putc(dev & 0xfeu);
    v0 = 0;
    while ((I2C1STAT & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024644;
        }
    }
    v0 = 0;
    while (((I2C1STAT >> 8) & 0x80) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024644;
        }
    }
    i2c1_idle();
    i2c1_putc(loc.buf[1]);
    v0 = 0;
    while ((I2C1STAT & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024644;
        }
    }
    v0 = 0;
    while (((I2C1STAT >> 8) & 0x80) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_024644;
        }
    }
    i2c1_idle();
    for (i = 0; i < len; i++) {
        i2c1_putc(MEM8(v2));
        v0 = 0;
        while ((I2C1STAT & 1) != 0) {
            v0++;
            if ((int16_t)v0 > 200) {
                goto L_024644;
            }
        }
        v0 = 0;
        while (((I2C1STAT >> 8) & 0x80) != 0) {
            v0++;
            if ((int16_t)v0 > 200) {
                goto L_024644;
            }
        }
        i2c1_idle();
        v2++;
    }
    if (no_stop == 0) {
        i2c1_stop();
    }
    return;
L_024644: ;
    uart1_puts(TXT_I2C_ERROR);
    i2c1_init();
}

/* 0x024656 */
void i2c1_read(uint8_t dev, uint16_t len, uint16_t dst)
{
    uint16_t v0, v2;

    v0 = 0;
    v2 = dst;
    i2c1_start();
    v0 = 0;
    while ((I2C1CON & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_0246d0;
        }
    }
    i2c1_putc(dev | 1u);
    v0 = 0;
    while ((I2C1STAT & 1) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_0246d0;
        }
    }
    v0 = 0;
    while (((I2C1STAT >> 8) & 0x80) != 0) {
        v0++;
        if ((int16_t)v0 > 200) {
            goto L_0246d0;
        }
    }
    i2c1_idle();
    i2c1_gets(len, v2, 0x64);
    i2c1_stop();
    return;
L_0246d0: ;
    uart1_puts(TXT_I2C_R_ERROR);
    i2c1_init();
}

/* 0x0246e2 */
void amp_write(uint8_t dev, uint16_t reg, uint8_t value)
{
    volatile struct { uint8_t buf[8]; } loc __attribute__((aligned(2)));

    loc.buf[0] = value;
    i2c1_write(dev, reg, 1, 0, ADDR(loc.buf));
    delay(100);
}

/* 0x024704 */
void amp_write_ack(uint8_t dev, uint16_t reg, uint8_t value)
{
    volatile struct { uint8_t buf[8]; } loc __attribute__((aligned(2)));

    loc.buf[0] = value;
    i2c1_write_ack(dev, reg, 1, 0, ADDR(loc.buf));
    delay(100);
}

/* 0x024726 */
void amp_write_block(uint8_t dev, uint16_t reg, uint16_t len, uint16_t src)
{
    i2c1_write(dev, reg, len, 0, src);
    delay(100);
}

/* 0x024746 */
void i2c1_read_reg(uint8_t arg0, uint16_t arg1, uint16_t arg2)
{
    i2c1_write(arg0, arg1, 0, 1, 0);
    i2c1_read(arg0, arg2, 0x3bda);
}

/* 0x024766 */
void touch_read(uint8_t dev, uint16_t len)
{
    g_i2c1_busy = 1;
    i2c1_read(dev, len, 0x3bfa);
    g_i2c1_busy = 0;
}

/* 0x024784 */
void touch_write(uint8_t dev, uint16_t reg, uint8_t value)
{
    volatile struct { uint8_t buf[8]; } loc __attribute__((aligned(2)));

    g_i2c1_busy = 1;
    loc.buf[0] = value;
    i2c1_write(dev, reg, 1, 0, ADDR(loc.buf));
    g_i2c1_busy = 0;
}

/* 0x0247ac -- RTC an I2C 0xA2 */
void rtc_write(uint16_t reg, uint8_t value)
{
    volatile struct { uint8_t buf[6]; } loc __attribute__((aligned(2)));

    g_i2c1_busy = 1;
    loc.buf[0] = value;
    i2c1_write(0xa2, reg, 1, 0, ADDR(loc.buf));
    g_i2c1_busy = 0;
}

/* 0x0247d2 */
void rtc_read(uint16_t reg, uint16_t len)
{
    g_i2c1_busy = 1;
    i2c1_write(0xa2, reg, 0, 1, 0);
    i2c1_read(0xa2, len, 0x3bff);
    g_i2c1_busy = 0;
}

/* 0x0247fc */
void volume_up(void)
{
    if (g_aux_muted == 1) {
        amp_unmute();
        draw_text_centered(SOURCE_NAME(SRC_AUX), 0, 0, 0);
        g_aux_muted = 0;
    } else if (g_net_muted == 1) {
        amp_unmute();
        g_display_text_shown = 1;
        g_net_muted = 0;
    } else {
        g16_3632 = 200;
        g_volume++;
        if (g_volume > g_volume_max) {
            g_volume = g_volume_max;
        }
        volume_set(g_volume);
        sprintf_ram(text_buf, TXT_VOL_F0BB, g_volume);
        uart1_puts(text_buf);
        if (g_volume_max == 0) {
            g8_3a54 = 240;
            g8_3a55 = 0;
            g8_3a6a = 0;
        } else {
            g8_3a54 = 240u - (int16_t)(g_volume * 240u) / g_volume_max;
            g8_3a55 = (int16_t)(g_volume * 255u) / g_volume_max;
            g8_3a6a = (int16_t)(g_volume * 100u) / g_volume_max;
        }
        if (g_source == SRC_AIRPLAY || g_source == SRC_IPOD || g_source == 7) {
            cne_write(REG_REMOTE_COMMAND);
        }
        g8_36f8 = 1;
        ui_refresh(1, 1);
    }
}

/* 0x024942 */
void volume_down(void)
{
    uint8_t v0;

    v0 = 0;
    if (g_aux_muted == 1) {
        amp_unmute();
        oled_draw_text_ram(strlen_(SOURCE_NAME(SRC_AUX)), SOURCE_NAME(SRC_AUX), g8_2381, 0, 0, 0);
        g_aux_muted = 0;
    } else if (g_net_muted == 1) {
        amp_unmute();
        g_display_text_shown = 1;
        g_net_muted = 0;
    } else {
        g16_3632 = 200;
        if (g_volume == 0) {
            v0 = 1;
        }
        g_volume--;
        if (g_volume > g_volume_max) {
            g_volume = g_volume_max;
        }
        if (g_volume < 0) {
            g_volume = 0;
        }
        volume_set(g_volume);
        sprintf_ram(text_buf, TXT_VOL_F0BB, g_volume);
        uart1_puts(text_buf);
        if (g_volume_max == 0) {
            g8_3a54 = 240;
            g8_3a55 = 0;
            g8_3a6a = 0;
        } else {
            g8_3a54 = 240u - (int16_t)(g_volume * 240u) / g_volume_max;
            g8_3a55 = (int16_t)(g_volume * 255u) / g_volume_max;
            g8_3a6a = (int16_t)(g_volume * 100u) / g_volume_max;
        }
        if ((g_source == SRC_AIRPLAY || g_source == SRC_IPOD || g_source == 7) && v0 == 0) {
            cne_write(REG_REMOTE_COMMAND);
        }
        g8_36f8 = 1;
        ui_refresh(1, 1);
    }
}

/* 0x024a94 */
void amp_mute(void)
{
    g_amp_mute_flag = 1;
    amp_mode_set(0x60, 0x6a, 0, 0);
    amp_mode_set(0x60, 0x6b, 0, 0);
    amp_mode_set(0x62, 0x6a, 0, 0);
    amp_mode_set(0x62, 0x6b, 0, 0);
    ui_refresh(0x54, 1);
}

/* 0x024ac8 */
void amp_unmute(void)
{
    if (g_amp_mute_flag != 0) {
        g_amp_mute_flag = 0;
        amp_mode_set(0x60, 0x6a, 0xffffu, 0x7f);
        amp_mode_set(0x60, 0x6b, 0xffffu, 0x7f);
        amp_mode_set(0x62, 0x6a, 0xffffu, 0x7f);
        amp_mode_set(0x62, 0x6b, 0xffffu, 0x7f);
        ui_refresh(0x54, 1);
    }
}

/* 0x024b0c */
void amp_filter_off(void)
{
    amp_mode_set(0x60, 0x6a, 0, 0);
    amp_mode_set(0x60, 0x6b, 0, 0);
    amp_mode_set(0x62, 0x6a, 0, 0);
    amp_mode_set(0x62, 0x6b, 0, 0);
}

/* 0x024b32 */
void amp_filter_on(void)
{
    amp_mode_set(0x60, 0x6a, 0xffffu, 0x7f);
    amp_mode_set(0x60, 0x6b, 0xffffu, 0x7f);
    amp_mode_set(0x62, 0x6a, 0xffffu, 0x7f);
    amp_mode_set(0x62, 0x6b, 0xffffu, 0x7f);
}

/* 0x024b60 */
void fn_024b60(void)
{
}

/* 0x024b66 */
void fn_024b66(void)
{
}

/* 0x024b6c */
void amp_zero_detect_off(void)
{
    if ((int16_t)(((uint16_t)(uint8_t)PORTE >> 3) & 1) > 0) {
        g_amp_zero_detect = 1;
        uart1_puts(TXT_AMP_ZERODETECTION_MUTE);
        amp_write_ack(AMP1, 0x13, 0x0b);
        amp_write_ack(AMP2, 0x13, 0x0b);
    }
}

/* 0x024b9c */
void amp_zero_detect_on(void)
{
    if ((int16_t)(((uint16_t)(uint8_t)PORTE >> 3) & 1) > 0) {
        g_amp_zero_detect = 0;
        uart1_puts(TXT_AMP_ZERODETECTION_UNMUTE);
        amp_write_ack(AMP1, 0x13, 8);
        amp_write_ack(AMP2, 0x13, 8);
    }
}
