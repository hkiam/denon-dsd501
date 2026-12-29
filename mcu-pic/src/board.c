/*
 * board.c -- Takt, Ports, Pin-Zuordnung.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x007cde -- Empfang der Update-Daten ueber UART2 vorbereiten */
void update_download_start(uint16_t arg0, uint16_t arg1)
{
    uint16_t i, v8, v10, v12, v14, v16, v28, v30, t0, t1;
    uint16_t t8, t9;
    uint32_t t3, t5, t7, t11, t13, t15, t18;
    volatile struct { uint8_t buf[14]; } loc __attribute__((aligned(2)));

    v14 = 0;
    v16 = 0;
    v10 = 0;
    v12 = 0;
    v8 = 0;
    uart2_init();
    for (i = 0; (int16_t)i <= 7; i++) {
        t0 = v14;
        t1 = (v16 << 4) | (t0 >> 12);
        v14 = t0 << 4;
        v16 = t1;
        v30 = MEM8(334 + i + 0x2fbd);
        if ((int16_t)v30 <= 70) {
            if ((int16_t)v30 >= 65) {
                goto L_007d8c;
            }
            if (v30 - 48 > 9) {
                goto L_007dac;
            }
            t3 = (uint32_t)(int16_t)(MEM8(334 + i + 0x2fbd) + 0xffd0u) * (uint32_t)1u + U32(v14, v16);
            v14 = t3;
            v16 = t3 >> 16;
            goto L_007dac;
        }
        if (v30 - 97 > 5) {
            goto L_007dac;
        }
        t5 = (uint32_t)(int16_t)(MEM8(334 + i + 0x2fbd) + 0xffa9u) * (uint32_t)1u + U32(v14, v16);
        v14 = t5;
        v16 = t5 >> 16;
        goto L_007dac;
L_007d8c: ;
        t7 = (uint32_t)(int16_t)(MEM8(334 + i + 0x2fbd) + 0xffc9u) * (uint32_t)1u + U32(v14, v16);
        v14 = t7;
        v16 = t7 >> 16;
L_007dac: ;
    }
    for (i = 0; (int16_t)i <= 7; i++) {
        t8 = v10;
        t9 = (v12 << 4) | (t8 >> 12);
        v10 = t8 << 4;
        v12 = t9;
        v28 = MEM8(344 + i + 0x2fbd);
        if ((int16_t)v28 <= 70) {
            if ((int16_t)v28 >= 65) {
                goto L_007e4a;
            }
            if (v28 - 48 > 9) {
                goto L_007e6a;
            }
            t11 = (uint32_t)(int16_t)(MEM8(344 + i + 0x2fbd) + 0xffd0u) * (uint32_t)1u + U32(v10, v12);
            v10 = t11;
            v12 = t11 >> 16;
            goto L_007e6a;
        }
        if (v28 - 97 > 5) {
            goto L_007e6a;
        }
        t13 = (uint32_t)(int16_t)(MEM8(344 + i + 0x2fbd) + 0xffa9u) * (uint32_t)1u + U32(v10, v12);
        v10 = t13;
        v12 = t13 >> 16;
        goto L_007e6a;
L_007e4a: ;
        t15 = (uint32_t)(int16_t)(MEM8(344 + i + 0x2fbd) + 0xffc9u) * (uint32_t)1u + U32(v10, v12);
        v10 = t15;
        v12 = t15 >> 16;
L_007e6a: ;
    }
    t18 = (uint32_t)arg0 * (uint32_t)(arg1 - 1);
    if (U32(v10, v12) > U32((uint16_t)t18, (uint16_t)(t18 >> 16))) {
        v8 = arg0;
        loc.buf[0] = v8;
        loc.buf[1] = v8 >> 8;
        loc.buf[2] = arg1;
        loc.buf[3] = arg1 >> 8;
        loc.buf[4] = 0;
        loc.buf[5] = 0;
        link_send_long(0x9f, 6, ADDR(loc.buf));
        g16_3c76 = 5000;
        if (OSCTUN == 0) {
            OSCTUN = 0x0a;
            delay(200);
        }
    }
}

/* 0x007efe -- Peripheral Pin Select */
void pps_init(void)
{
    SFR8(0x6a8) = (SFR8(0x6a8) & 0xc0u) | 0x16;
    SFR8(0x6d7) = (SFR8(0x6d7) & 0xc0u) | 7;
    SFR8(0x6d8) = (SFR8(0x6d8) & 0xc0u) | 8;
    SFR8(0x6a4) = (SFR8(0x6a4) & 0xc0u) | 0x1d;
    SFR8(0x6ce) = (SFR8(0x6ce) & 0xc0u) | 3;
    SFR8(0x6a6) = (SFR8(0x6a6) & 0xc0u) | 0x15;
    SFR8(0x6da) = (SFR8(0x6da) & 0xc0u) | 5;
    SFR8(0x681) = (SFR8(0x681) & 0xc0u) | 0x0b;
}

/* 0x007f64 -- Takt und Portrichtungen und Rails */
void board_init(void)
{
    CLKDIV = 0;
    AD1PCFGL = 0xffffu;
    BIT_SET(TRISB, 12);
    BIT_CLR(TRISC, 13);
    BIT_CLR(TRISE, 0);
    BIT_CLR(TRISF, 0);
    BIT_CLR(TRISE, 4);
    BIT_CLR(TRISG, 9);
    BIT_CLR(TRISG, 8);
    BIT_SET(TRISD, 5);
    BIT_SET(TRISF, 6);
    BIT_CLR(TRISE, 6);
    PIN_HIGH(USB_TO_HOST);
    BIT_CLR(TRISF, 1);
    PIN_HIGH(RAIL_F1);
    BIT_CLR(TRISE, 2);
    BIT_CLR(TRISB, 13);
    BIT_CLR(TRISB, 11);
    BIT_SET(LATC, 13);
    PIN_HIGH(RAIL_E0);
    PIN_HIGH(RAIL_E4);
    PIN_LOW(MODULE_RESET);
    PIN_HIGH(OLED_RESET);
    delay(2000);
    PIN_HIGH(RAIL_E2);
    PIN_HIGH(RAIL_B13);
    delay(60000u);
    delay(60000u);
    delay(5000);
    BIT_SET(TRISB, 8);
    BIT_CLR(TRISC, 14);
    PIN_LOW(AMP_RESET);
    BIT_CLR(TRISB, 7);
    PIN_LOW(AMP_ENABLE);
    BIT_CLR(TRISD, 9);
    PIN_LOW(DSP_RESET);
    BIT_CLR(TRISD, 10);
    BIT_SET(LATD, 10);
    BIT_SET(TRISE, 7);
    BIT_SET(TRISD, 6);
    BIT_SET(TRISB, 5);
    BIT_SET(TRISB, 4);
    BIT_SET(TRISB, 3);
    BIT_SET(TRISD, 7);
    BIT_SET(TRISE, 3);
    BIT_SET(TRISD, 11);
    BIT_SET(TRISB, 6);
}

/* 0x007fdc */
void pps_lock(void)
{
    SFR8(0x742) = 70;
    SFR8(0x742) = 87;
    BIT_SET(OSCCON, 6);
}

/* 0x007fee */
void pps_unlock(void)
{
    SFR8(0x742) = 70;
    SFR8(0x742) = 87;
    BIT_CLR(OSCCON, 6);
}
