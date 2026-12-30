/*
 * periph.c -- UART-, I2C-, Timer- und CN-Grundfunktionen.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* Statusbit abfragen, 3 Takte je Abfrage wie in der Bibliothek des Originals. */
#define POLL(reg, mask) ({ Nop(); ((reg) & (mask)) != 0; })
#define PAUSE6()        do { Nop(); Nop(); Nop(); Nop(); Nop(); Nop(); } while (0)

/* 0x005e78 -- String auf der Debug-Konsole UART1 ausgeben */
void uart1_puts(uint16_t arg0)
{
    uint8_t t2;
    uint16_t w1 = 0, w2 = 0, t0, t1;

    t0 = (U1MODE & 6) != 6;
    w1 = arg0;
    w2 = arg0;
    if (!t0) {
        goto L_005e90;
L_005e86: ;
        do {
            if (((U1STA >> 8) & 2) != 0) {
                goto L_005e86;
            }
            U1TXREG = w2;
            w1 += 2;
L_005e90: ;
            t1 = MEM16(w1);
            w2 = t1;
        } while (t1 != 0);
        return;
L_005e98: ;
        while (((U1STA >> 8) & 2) != 0) {
        }
        U1TXREG = (int8_t)w1;
        w2++;
    }
    t2 = MEM8(w2);
    w1 = t2;
    if (t2 != 0) {
        goto L_005e98;
    }
}

/* 0x005eac */
void timer1_stop(void)
{
    BIT_CLR(IEC0, 3);
    BIT_CLR(T1CON, 15);
    BIT_CLR(IFS0, 3);
}

/* 0x005eb4 */
void timer2_stop(void)
{
    BIT_CLR(IEC0, 7);
    BIT_CLR(T2CON, 15);
    BIT_CLR(IFS0, 7);
}

/* 0x005ebc */
void timer3_stop(void)
{
    BIT_CLR(IEC0, 8);
    BIT_CLR(T3CON, 15);
    BIT_CLR(IFS0, 8);
}

/* 0x005ec4 */
void timer4_stop(void)
{
    BIT_CLR(IEC1, 11);
    BIT_CLR(T4CON, 15);
    BIT_CLR(IFS1, 11);
}

/* 0x005ecc */
void timer5_stop(void)
{
    BIT_CLR(IEC1, 12);
    BIT_CLR(T5CON, 15);
    BIT_CLR(IFS1, 12);
}

/* 0x005ed4 */
void uart1_close(void)
{
    BIT_CLR(U1MODE, 15);
    BIT_CLR(IEC0, 11);
    BIT_CLR(IEC0, 12);
    BIT_CLR(IFS0, 11);
    BIT_CLR(IFS0, 12);
}

/* 0x005ee0 */
void uart2_close(void)
{
    BIT_CLR(U2MODE, 15);
    BIT_CLR(IEC1, 14);
    BIT_CLR(IEC1, 15);
    BIT_CLR(IFS1, 14);
    BIT_CLR(IFS1, 15);
}

/* 0x005eec */
void timer4_open(uint16_t arg0, uint16_t arg1)
{
    TMR4 = 0;
    PR4 = arg1;
    T4CON = arg0;
    BIT_CLR(T4CON, 3);
}

/* 0x005ef6 */
void timer4_int_config(uint16_t arg0)
{
    uint16_t w3 = 0, t0;

    BIT_CLR(IFS1, 11);
    t0 = JOIN8(0xb1, (uint8_t)((SFR8(0xb1) & 0x8fu) | (JOIN8(w3, arg0 & 7) << 4)));
    SFR8(0xb1) = t0;
    SFR8(0x97) = JOIN8(0x97, (uint8_t)(((IEC1 >> 8) & 0xf7) | ((arg0 & 8) >> 3 << 3)));
}

/* 0x005f20 */
void timer2_open(uint16_t arg0, uint16_t arg1)
{
    TMR2 = 0;
    PR2 = arg1;
    T2CON = arg0;
    BIT_CLR(T2CON, 3);
}

/* 0x005f2a */
void timer2_int_config(uint16_t arg0)
{
    uint16_t w3 = 0, t0;

    BIT_CLR(IFS0, 7);
    t0 = JOIN8(0xa7, (uint8_t)((SFR8(0xa7) & 0x8fu) | (JOIN8(w3, arg0 & 7) << 4)));
    SFR8(0xa7) = t0;
    SFR8(0x94) = JOIN8(0x94, (uint8_t)((IEC0 & 0x7f) | ((arg0 & 8) >> 3 << 7)));
}

/* 0x005f54 */
void timer3_open(uint16_t arg0, uint16_t arg1)
{
    TMR3 = 0;
    PR3 = arg1;
    T3CON = arg0;
}

/* 0x005f5c */
void timer3_int_config(uint16_t arg0)
{
    uint16_t t0;

    BIT_CLR(IFS0, 8);
    t0 = JOIN8(0xa8, (uint8_t)((SFR8(0xa8) & 0xf8u) | (arg0 & 7)));
    SFR8(0xa8) = t0;
    SFR8(0x95) = JOIN8(0x95, (uint8_t)(((IEC0 >> 8) & 0xfe) | ((arg0 & 8) >> 3)));
}

/* 0x005f82 */
void uart1_int_config(uint16_t arg0)
{
    uint16_t w3 = 0, t0, t1, t2;

    BIT_CLR(IFS0, 11);
    BIT_CLR(IFS0, 12);
    t0 = JOIN8(0xa9, (uint8_t)((SFR8(0xa9) & 0x8fu) | (JOIN8(w3, arg0 & 7) << 4)));
    SFR8(0xa9) = t0;
    t1 = JOIN8(0xaa, (uint8_t)((SFR8(0xaa) & 0xf8u) | ((arg0 & 0x70) >> 4)));
    SFR8(0xaa) = t1;
    t2 = JOIN8(0x95, (uint8_t)(((IEC0 >> 8) & 0xf7) | ((arg0 & 8) >> 3 << 3)));
    SFR8(0x95) = t2;
    SFR8(0x95) = JOIN8(0x95, (uint8_t)(((IEC0 >> 8) & 0xef) | ((arg0 & 0x80) >> 7 << 4)));
}

/* 0x005fd8 */
void uart1_open(uint16_t arg0, uint16_t arg1, uint16_t arg2)
{
    U1BRG = arg2;
    U1MODE = arg0;
    U1STA = arg1;
    while ((U1STA & 1) != 0) {
        (void)U1RXREG;
    }
    BIT_CLR(IFS0, 11);
}

/* 0x005fec */
uint16_t uart1_getc(void)
{
    if ((U1MODE & 6) == 6) {
        return U1RXREG;
    }
    return U1RXREG & 0xff;
}

/* 0x005ffe */
void uart1_putc_raw(uint16_t arg0)
{
    uint16_t w1 = 0, t0;

    t0 = (U1MODE & 6) == 6;
    w1 = arg0;
    if (!t0) {
        w1 &= 0xff;
    }
    U1TXREG = w1;
}

/* 0x00600e */
void uart2_int_config(uint16_t arg0)
{
    uint16_t t0, t1, t2;

    BIT_CLR(IFS1, 14);
    BIT_CLR(IFS1, 15);
    t0 = JOIN8(0xb3, (uint8_t)((SFR8(0xb3) & 0xf8u) | (arg0 & 7)));
    SFR8(0xb3) = t0;
    t1 = JOIN8(0xb3, (uint8_t)((SFR8(0xb3) & 0x8fu) | (arg0 & 0x70)));
    SFR8(0xb3) = t1;
    t2 = JOIN8(0x97, (uint8_t)(((IEC1 >> 8) & 0xbf) | ((arg0 & 8) >> 3 << 6)));
    SFR8(0x97) = t2;
    SFR8(0x97) = JOIN8(0x97, (uint8_t)(((IEC1 >> 8) & 0x7f) | ((arg0 & 0x80) >> 7 << 7)));
}

/* 0x006060 */
void uart2_open(uint16_t arg0, uint16_t arg1, uint16_t arg2)
{
    U2BRG = arg2;
    U2MODE = arg0;
    U2STA = arg1;
    while ((U2STA & 1) != 0) {
        (void)U2RXREG;
    }
    BIT_CLR(IFS1, 14);
}

/* 0x006074 */
void i2c1_open(uint16_t arg0, uint16_t arg1)
{
    I2C1BRG = arg1;
    I2C1CON = arg0;
}

/* 0x00607a */
void i2c1_idle(void)
{
    while (POLL(I2C1CON, 0x01) || POLL(I2C1CON, 0x02) || POLL(I2C1CON, 0x04) || POLL(I2C1CON, 0x08) ||
           POLL(I2C1CON, 0x10) || POLL(I2C1STAT, 0x4000)) {
    }
}

/* 0x0060a0 */
void i2c1_start(void)
{
    BIT_SET(I2C1CON, 0);
}

/* 0x0060a4 */
void i2c1_putc(uint8_t arg0)
{
    I2C1TRN = arg0;
    (void)I2C1STAT;
    PAUSE6();                               /* Laufzeit wie im Original */
}

/* 0x0060b8 */
void i2c1_stop(void)
{
    BIT_SET(I2C1CON, 2);
}

/* 0x0060bc */
uint16_t i2c1_gets(uint16_t arg0, uint16_t arg1, uint16_t arg2)
{
    uint16_t w8 = 0, w9 = 0, w10 = 0, w11 = 0, w12 = 0, w13 = 0, t0;

    w9 = arg0;
    w10 = 0;
    w11 = arg0;
    w12 = arg2;
    w13 = arg1;
    while (w10 != w11) {
        BIT_SET(I2C1CON, 3);
        w8 = 0;
        while ((uint8_t)i2c1_restart() == 0) {
            if (w8 >= w12) {
                return w9;
            }
            w8++;
        }
        MEM8(w13 + w10) = I2C1RCV;
        t0 = w9 - 1;
        w9 = t0;
        if (t0 == 0) {
            BIT_SET(I2C1CON, 5);
        } else {
            BIT_CLR(I2C1CON, 5);
        }
        BIT_SET(I2C1CON, 4);
        while ((I2C1CON & 0x10) != 0) {
        }
        w10++;
    }
    w9 = 0;
    return w9;
}

/* 0x006108 */
void cn_int_config(uint16_t arg0)
{
    uint16_t w3 = 0, t0;

    BIT_CLR(IFS1, 3);
    t0 = JOIN8(0xad, (uint8_t)((SFR8(0xad) & 0x8fu) | (JOIN8(w3, arg0 & 7) << 4)));
    SFR8(0xad) = t0;
    SFR8(0x96) = JOIN8(0x96, (uint8_t)((IEC1 & 0xf7) | ((arg0 & 8) >> 3 << 3)));
}

/* 0x006132 */
void i2c2_open(uint16_t arg0, uint16_t arg1)
{
    I2C2BRG = arg1;
    I2C2CON = arg0;
}

/* 0x006138 */
void i2c2_idle(void)
{
    while (POLL(I2C2CON, 0x01) || POLL(I2C2CON, 0x02) || POLL(I2C2CON, 0x04) || POLL(I2C2CON, 0x08) ||
           POLL(I2C2CON, 0x10) || POLL(I2C2STAT, 0x4000)) {
    }
}

/* 0x00615e */
void i2c2_putc(uint8_t arg0)
{
    I2C2TRN = arg0;
    (void)I2C2STAT;
    Nop();                                  /* zusammen mit oled.c so lang wie im Original */
}

/* 0x006172 */
void i2c2_start(void)
{
    BIT_SET(I2C2CON, 0);
}

/* 0x006176 */
void i2c2_stop(void)
{
    BIT_SET(I2C2CON, 2);
}

/* 0x00617a */
uint16_t i2c1_restart(void)
{
    uint16_t w0 = 0;

    return (JOIN8(w0, (uint8_t)I2C1STAT) >> 1) & 1;
}
