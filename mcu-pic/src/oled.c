/*
 * oled.c -- SSD1305-Anzeige an I2C2.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x01e7d6 -- I2C2 fuer SSD1305 */
void oled_i2c_init(void)
{
    i2c2_open(0xc220u, 3);
    i2c2_idle();
}

/* 0x01e7f0 */
void oled_cmd_byte(uint8_t b)
{
    i2c2_putc(b);
    while ((I2C2STAT & 1) != 0) {
    }
    i2c2_idle();
}

/* 0x01e80a */
void oled_data_byte(uint8_t b)
{
    i2c2_putc(b);
    while ((I2C2STAT & 1) != 0) {
    }
    i2c2_idle();
}

/* 0x01e824 */
void oled_clear(void)
{
    uint16_t j, i;

    for (i = 0; (int16_t)i <= 2; i++) {
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0);
        oled_cmd_byte(i + 176);
        oled_cmd_byte(0);
        oled_cmd_byte(0x10);
        i2c2_stop();
        i2c2_idle();
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0x40);
        for (j = 0; (int16_t)j <= 131; j++) {
            oled_data_byte(0);
        }
        i2c2_stop();
    }
}

/* 0x01e884 */
void oled_fill(void)
{
    uint16_t j, i;

    for (i = 0; (int16_t)i <= 2; i++) {
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0);
        oled_cmd_byte(i + 176);
        oled_cmd_byte(0);
        oled_cmd_byte(0x10);
        i2c2_stop();
        i2c2_idle();
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0x40);
        for (j = 0; (int16_t)j <= 131; j++) {
            oled_data_byte(0xff);
        }
        i2c2_stop();
    }
}

/* 0x01e8e4 */
void oled_fill_page(void)
{
    uint16_t j, i;

    for (i = 0; (int16_t)i <= 0; i++) {
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0);
        oled_cmd_byte(i + 176);
        oled_cmd_byte(0);
        oled_cmd_byte(0x10);
        i2c2_stop();
        i2c2_idle();
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0x40);
        for (j = 0; (int16_t)j <= 131; j++) {
            oled_data_byte(0xff);
        }
        i2c2_stop();
    }
}

/* 0x01e944 -- SSD1305 starten (RG8 Reset RG9 Versorgung) */
void oled_init(void)
{
    PIN_LOW(OLED_RESET);
    delay(5000);
    PIN_HIGH(OLED_POWER);
    PIN_HIGH(OLED_RESET);
    delay(60000u);
    i2c2_start();
    oled_cmd_byte(0x78);
    oled_cmd_byte(0);
    oled_cmd_byte(0xad);
    oled_cmd_byte(0x8e);
    oled_cmd_byte(0xae);
    oled_cmd_byte(0xa8);
    oled_cmd_byte(0x15);
    oled_cmd_byte(0xd3);
    oled_cmd_byte(0);
    oled_cmd_byte(0xda);
    oled_cmd_byte(0x12);
    oled_cmd_byte(0x40);
    oled_cmd_byte(0xa1);
    oled_cmd_byte(0xc8);
    oled_cmd_byte(0xa6);
    oled_cmd_byte(0xa4);
    oled_cmd_byte(0x81);
    oled_cmd_byte(g_contrast);
    oled_cmd_byte(0xd5);
    oled_cmd_byte(0x82);
    oled_cmd_byte(0x20);
    oled_cmd_byte(2);
    i2c2_stop();
    oled_clear();
    i2c2_start();
    oled_cmd_byte(0x78);
    oled_cmd_byte(0);
    oled_cmd_byte(0xaf);
    i2c2_stop();
}

/* 0x01e9d4 */
void oled_off(void)
{
    i2c2_start();
    oled_cmd_byte(0x78);
    oled_cmd_byte(0);
    oled_cmd_byte(0xae);
    i2c2_stop();
}

/* 0x01e9ee */
void oled_on(void)
{
    i2c2_start();
    oled_cmd_byte(0x78);
    oled_cmd_byte(0);
    oled_cmd_byte(0xaf);
    i2c2_stop();
}

/* 0x01ea08 -- unbenutzt */
void oled_test_pattern(void)
{
    uint16_t j, i;

    for (i = 0; (int16_t)i <= 1; i++) {
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0);
        oled_cmd_byte(i + 176);
        oled_cmd_byte(4);
        oled_cmd_byte(0x10);
        i2c2_stop();
        i2c2_idle();
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0x40);
        for (j = 0; (int16_t)j <= 7; j++) {
            oled_data_byte(0x0f);
        }
        i2c2_stop();
    }
}

/* 0x01ea68 -- unbenutzt */
void oled_test_pattern_i2c1(void)
{
    uint16_t j, i;

    for (i = 0; (int16_t)i <= 0; i++) {
        i2c1_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0);
        oled_cmd_byte(i + 176);
        oled_cmd_byte(0);
        oled_cmd_byte(0x10);
        oled_cmd_byte(0xd3);
        oled_cmd_byte(0x3f);
        i2c2_stop();
        i2c2_idle();
        i2c2_start();
        oled_cmd_byte(0x78);
        oled_cmd_byte(0x40);
        for (j = 0; (int16_t)j <= 13; j++) {
            oled_data_byte(0xff);
        }
        i2c2_stop();
    }
}

/* 0x01ead0 */
void oled_draw_char(uint8_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4)
{
    uint8_t v7;
    uint16_t w1, v0, j, i, t0, t1, t2, t3;

    w1 = arg1;
    v7 = w1;
    if (g_ui_page != PAGE_STANDBY) {
        if (g8_3829 == 0) {
            v0 = (arg0 << 4) + 8230u;
        } else {
            t0 = arg0;
            extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
            v0 = 0x38be;
        }
        for (i = 0; (int16_t)i <= 1; i++) {
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0);
            oled_cmd_byte(i + 177);
            oled_cmd_byte((v7 + 4u) & 0x0f);
            oled_cmd_byte(((int16_t)((v7 + 4u) & 0xf0) >> 4) | 0x10u);
            i2c2_stop();
            i2c2_idle();
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0x40);
            for (j = 0; arg3 > (int16_t)j; j++) {
                t1 = v7 + j;
                w1 = t1;
                if ((int16_t)t1 > 131) {
                    break;
                }
                switch (i) {
                case 0:
                    if (arg4 != 0) {
                        t2 = v0;
                        oled_data_byte(~JOIN8(t2, MEM8(t2)));
                    } else {
                        oled_data_byte(MEM8(v0));
                    }
                    v0++;
                    break;
                case 1:
                    if (arg4 != 0) {
                        t3 = v0;
                        oled_data_byte(~JOIN8(t3, MEM8(t3)));
                    } else {
                        oled_data_byte(MEM8(v0));
                    }
                    v0++;
                    break;
                default:
                    break;
                }
            }
            i2c2_stop();
        }
    }
}

/* 0x01ebe2 -- Zwei Zeilen zu 8 Punkten */
void oled_draw_bitmap16_invert(uint16_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4)
{
    uint16_t v0, j, i;

    if (g_ui_page != PAGE_STANDBY) {
        for (i = 0; (int16_t)i <= 1; i++) {
            v0 = arg0;
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0);
            oled_cmd_byte(i + 177);
            oled_cmd_byte((arg4 + 4u) & 0x0f);
            oled_cmd_byte(((int16_t)((arg4 + 4u) & 0xf0) >> 4) | 0x10u);
            i2c2_stop();
            i2c2_idle();
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0x40);
            for (j = arg4; arg1 + arg3 > (int16_t)j; j++) {
                if (i == 0) {
                    if (arg1 <= (int16_t)j && arg1 + arg3 >= (int16_t)j) {
                        oled_data_byte(MEM16(v0));
                    } else {
                        oled_data_byte(0);
                    }
                } else if (arg1 <= (int16_t)j && arg1 + arg3 >= (int16_t)j) {
                    oled_data_byte((MEM16(v0) & 0xff00u) >> 8);
                } else {
                    oled_data_byte(0);
                }
                if (arg1 <= (int16_t)j && arg1 + arg3 >= (int16_t)j) {
                    v0 += 2;
                }
            }
            i2c2_stop();
        }
    }
}

/* 0x01ecea -- Eine Zeile zu 8 Punkten */
void oled_draw_bitmap8(uint16_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3)
{
    uint16_t v0, j, i;

    if (g_ui_page != PAGE_STANDBY) {
        for (i = 0; (int16_t)i <= 0; i++) {
            v0 = arg0;
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0);
            oled_cmd_byte(i + 176);
            oled_cmd_byte((arg1 + 4u) & 0x0f);
            oled_cmd_byte(((int16_t)((arg1 + 4u) & 0xf0) >> 4) | 0x10u);
            i2c2_stop();
            i2c2_idle();
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0x40);
            for (j = 0; arg3 > (int16_t)j; j++) {
                if ((int16_t)(arg1 + j) > 131) {
                    break;
                }
                oled_data_byte(MEM8(v0));
                v0++;
            }
            i2c2_stop();
        }
    }
}

/* 0x01ed88 -- Zwei Zeilen zu 8 Punkten */
void oled_draw_bitmap16(uint16_t arg0, uint8_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4)
{
    uint16_t v0, v2, j, i;

    if (arg2 != 0) {
        v0 = arg1 + arg3;
    } else {
        v0 = 128;
    }
    if (g_ui_page != PAGE_STANDBY) {
        for (i = 0; (int16_t)i <= 1; i++) {
            v2 = arg0;
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0);
            oled_cmd_byte(i + 177);
            oled_cmd_byte((arg4 + 4u) & 0x0f);
            oled_cmd_byte(((int16_t)((arg4 + 4u) & 0xf0) >> 4) | 0x10u);
            i2c2_stop();
            i2c2_idle();
            i2c2_start();
            oled_cmd_byte(0x78);
            oled_cmd_byte(0x40);
            for (j = arg4; j < v0; j++) {
                if (i == 0) {
                    if (arg1 <= (int16_t)j && arg1 + arg3 >= (int16_t)j) {
                        oled_data_byte(MEM16(v2));
                    } else {
                        oled_data_byte(0);
                    }
                } else if (arg1 <= (int16_t)j && arg1 + arg3 >= (int16_t)j) {
                    oled_data_byte((MEM16(v2) & 0xff00u) >> 8);
                } else {
                    oled_data_byte(0);
                }
                if (arg1 <= (int16_t)j && arg1 + arg3 >= (int16_t)j) {
                    v2 += 2;
                }
            }
            i2c2_stop();
        }
    }
}

/* 0x01eea2 */
void oled_contrast(uint8_t level)
{
    i2c2_start();
    oled_cmd_byte(0x78);
    oled_cmd_byte(0);
    oled_cmd_byte(0x81);
    oled_cmd_byte(level);
    i2c2_stop();
    i2c2_idle();
}

/* 0x01eec6 */
void oled_draw_ascii(uint16_t arg0, uint16_t arg1, uint8_t arg2, uint8_t arg3, uint8_t arg4, uint8_t arg5)
{
    uint16_t i;

    switch (arg5) {
    case 1:
        if (oled_text_width(WTXT_GOODBYE + g_language * 26u) != 128) {
            g_text_x = 128 - oled_text_width(WTXT_GOODBYE + g_language * 26u) >> 1;
        } else {
            g_text_x = 0;
        }
        if (oled_text_width(WTXT_GOODBYE + g_language * 26u) > 128) {
            oled_draw_text(wstrlen(WTXT_GOODBYE + g_language * 26u), WTXT_GOODBYE + g_language * 26u, 0, 0, 0, 0);
        } else {
            oled_draw_text(wstrlen(WTXT_GOODBYE + g_language * 26u), WTXT_GOODBYE + g_language * 26u, g_text_x, 0,
                           0, 0);
        }
        break;
    case 0:
        oled_draw_text_ram(arg0, arg1, arg2, arg3, 0, 0);
        break;
    default:
        break;
    }
    if (arg4 != 0) {
        oled_contrast(0);
        for (i = 0; (int16_t)i <= 9; i++) {
            delay(50000u);
            switch (i) {
            case 0:
                oled_contrast(1);
                break;
            case 1:
                oled_contrast(0x14);
                break;
            case 2:
                oled_contrast(0x32);
                break;
            case 3:
                oled_contrast(0x50);
                break;
            case 4:
                oled_contrast(g_contrast);
                break;
            default:
                break;
            }
        }
    } else {
        for (i = 0; (int16_t)i <= 4; i++) {
            delay(50000u);
            switch (i) {
            case 0:
                oled_contrast(g_contrast);
                break;
            case 1:
                oled_contrast(0x50);
                break;
            case 2:
                oled_contrast(0x32);
                break;
            case 3:
                oled_contrast(0x14);
                break;
            case 4:
                oled_contrast(1);
                break;
            default:
                break;
            }
        }
        if (arg5 != 2) {
            oled_clear();
        }
    }
}

/* 0x01f056 */
void oled_draw_text_ram(uint16_t len, uint16_t text, uint8_t x, uint8_t y, uint16_t scroll, uint8_t clear_to)
{
    uint8_t v0;
    uint16_t v2, v4, v6, v8, j, k, i, t0, t1, t2;
    volatile struct { uint8_t buf22[256], buf278[30]; } loc __attribute__((aligned(2)));

    v8 = 0;
    v6 = 0;
    v4 = text;
    v2 = 8742;
    fill_bytes(ADDR(loc.buf22), 0, 256);
    if ((int16_t)scroll <= 14) {
        scroll = 0;
    } else {
        scroll -= 15;
    }
    for (i = 0; i < len; i++) {
        fill_bytes(ADDR(loc.buf278), 0, 20);
        v0 = 0;
        if (g8_3829 == 0) {
            v2 = (MEM8(v4) << 4) + 8230u;
        } else {
            t0 = MEM8(v4);
            extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
            v2 = 0x38be;
        }
        for (j = 7; (int16_t)j > 0; j--) {
            if (MEM8(j + v2) != 0) {
                break;
            }
            if (MEM8(j + v2 + 8) != 0) {
                break;
            }
        }
        if (MEM8(v4) == 0x20) {
            v0 = 4;
        } else {
            v0 = j + 1;
        }
        v0 += 2;
        if ((int16_t)scroll > 0) {
            scroll -= v0;
            if (scroll == 0) {
                v6 = 1;
            }
        } else {
            if (v6 != 0) {
                v6 = 0;
            }
            for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                t1 = v8 + k;
                MEM16(t1 + t1 + ADDR(loc.buf22)) = MEM8(k + v2) | (MEM8(k + v2 + 8) << 8);
            }
            v8 += v0;
        }
        if ((int16_t)scroll < 0 || v6 == 1) {
            if (v6 == 1) {
                scroll = v0;
            } else {
                scroll += v0;
            }
            for (k = 0; (int16_t)(v0 - scroll - 2) > (int16_t)k; k++) {
                t2 = v8 + k;
                MEM16(t2 + t2 + ADDR(loc.buf22)) = MEM8(k + scroll + v2) | (MEM8(k + scroll + v2 + 8) << 8);
            }
            v8 += v0 - scroll;
            scroll = 0;
            v6 = 0;
        }
        v4++;
        if ((int16_t)v8 > 130) {
            break;
        }
    }
    oled_draw_bitmap16(ADDR(loc.buf22), x, y, v8, clear_to);
}
