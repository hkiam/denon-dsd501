/*
 * dsp.c -- UART2, ADSP-21489.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* Wartezeiten beim DSP-Zugriff.  Das Original kehrt die Bits sehr umstaendlich um; der DSP sieht dadurch lange Pausen
 * zwischen den Bytes (rund 480 Takte ohne Interrupts, im Betrieb 0,65 ms) und haelt CS nach dem letzten Byte noch lange low.
 * Die Zahlen sind mit tools/decomp/doppellauf.py und timing.py am Original eingemessen. */
#define DSP_WAIT(n)    __asm__ volatile ("repeat #" #n "\n\tnop")
#define DSP_BYTE_GAP() DSP_WAIT(366)

/* Bitreihenfolge eines Bytes umkehren (der DSP erwartet das niederwertigste Bit zuerst). */
static inline __attribute__((always_inline)) uint8_t reverse_bits(uint8_t b)
{
    b = (uint8_t)((b << 4) | (b >> 4));
    b = (uint8_t)(((b & 0x33) << 2) | ((b >> 2) & 0x33));
    return (uint8_t)(((b & 0x55) << 1) | ((b >> 1) & 0x55));
}

static inline __attribute__((always_inline)) uint8_t dsp_exchange(uint8_t b)
{
    uint8_t r;

    DSP_BYTE_GAP();
    r = spi1_exchange(reverse_bits(b));
    return reverse_bits(r);
}

/* 0x0257b8 */
void ISR_ATTR isr_uart2_rx(void)
{
    BIT_CLR(IFS1, 14);
    if (g_u2_packet_ready == 0) {
        while ((U2STA & 1) != 0) {
            g8_27ba = U2RXREG;
            MEM8(u2_packet + g_u2_count) = g8_27ba;
            switch (g_u2_count) {
            case 0:
                if (g8_0a68 == 1) {
                    g16_3c78 = 200;
                }
                break;
            case 6:
                g_u2_expected = (g8_27c1 << 8) + g8_27c0 + 10u;
                if (g_u2_expected > 1034) {
                    g_u2_expected = 1034;
                }
                break;
            default:
                break;
            }
            g_u2_count++;
            if (g_u2_count == g_u2_expected) {
                g16_3c78 = 0;
                g_u2_packet_ready = 1;
                g_u2_count = 0;
                g_u2_expected = 0;
            }
        }
        if ((U2STA & 2) != 0) {
            BIT_CLR(U2STA, 1);
        }
        (void)(uint8_t)U2STA;
        (void)(uint8_t)U2STA;
    }
}

/* 0x025858 */
void uart2_putc(uint8_t arg0)
{
    while (((U2STA >> 8) & 2) != 0) {
    }
    U2TXREG = arg0;
}

/* 0x02586c */
void uart2_init(void)
{
    uart2_close();
    uart2_int_config(0xff2fu);
    uart2_open(0xcc08u, 0x875du, 8);
    g_u2_count = 0;
    g16_2bce = 0xffffu;
    g_u2_expected = 0;
    g8_36bf = 0;
    g16_3c78 = 0;
    g_u2_packet_ready = 0;
}

/* 0x0258ac */
void dsp_pins_init(void)
{
    PIN_HIGH(DSP_CS);
    BIT_CLR(TRISF, 3);
    BIT_CLR(TRISD, 1);
    BIT_CLR(LATD, 1);
    BIT_CLR(TRISD, 2);
    BIT_CLR(LATD, 2);
    BIT_SET(TRISD, 3);
}

/* 0x0258c0 -- Kommando an den ADSP-21489: 32 Bit senden (Wert, Register, Schreibkennung 0x20),
 * gleichzeitig 32 Bit Antwort empfangen. */
uint32_t dsp_command(uint8_t write, uint16_t reg, uint16_t value)
{
    uint8_t b0, b1, b2, b3;

    PIN_LOW(DSP_CS);
    DSP_WAIT(48);
    b0 = dsp_exchange(value & 0xff);
    b1 = dsp_exchange(value >> 8);
    b2 = dsp_exchange(reg & 0xff);
    b3 = dsp_exchange((reg >> 8) | (write == 1 ? 0x20 : 0));
    DSP_WAIT(592);
    PIN_HIGH(DSP_CS);
    DSP_WAIT(8);
    return U32(b0 | (uint16_t)b1 << 8, b2 | (uint16_t)b3 << 8);
}

/* 0x025cf6 -- ADSP-21489 Reset (RD9) und Start */
void dsp_init(void)
{
    uint16_t v0;
    uint32_t t0, t1, t2;

    if (g_dsp_absent == 0) {
        uart1_puts(TXT_INITIALIZE_ADSP21489);
        PIN_LOW(DSP_RESET);
        delay(65535u);
        PIN_HIGH(DSP_RESET);
        delay(65535u);
        delay(65535u);
        t0 = dsp_command(1, 0x106, 0xa5);
        v0 = t0;
        while ((PORTE & 0x80) == 0) {
        }
        do {
            t1 = dsp_command(0, 0x3f, 0);
            v0 = t1;
            t2 = dsp_command(0, 0, 0);
            v0 = t2;
        } while (((v0 ^ 1) & 1) != 0);
        uart1_puts(TXT_DONE_F9F2);
    }
}

/* 0x025d58 */
void dsp_source(uint8_t arg0)
{
    uint8_t v4;
    uint32_t v0l;

    if (g_dsp_absent == 0) {
        v4 = 0;
        if (arg0 != 0) {
            v0l = dsp_command(1, 1, 0x8000u);
        } else {
            v0l = dsp_command(1, 1, 0);
        }
        if (g_source == SRC_AUX) {
            v0l = dsp_command(1, 2, (uint8_t)(v4 | 1u));
        } else {
            v0l = dsp_command(1, 2, v4);
        }
        v0l = dsp_command(1, 3, 0x3800);
        v0l = dsp_command(1, 0, 0x10);
        dsp_command(0, 0, 0);
        do {
            v0l = dsp_command(0, 0, 0);
        } while (v0l != 0ul);
    }
}

/* 0x025dda */
void dsp_testmode(uint8_t arg0, uint8_t arg1)
{
    uint8_t v0;
    uint32_t v2l;

    if (g_dsp_absent == 0) {
        v2l = dsp_command(1, 0, 4);
        dsp_command(0, 0, 0);
        do {
            v2l = dsp_command(0, 0, 0);
        } while (v2l != 0ul);
        v0 = 0;
        if (((PORTB >> 8) & 0x10) != 0) {
            v2l = dsp_command(1, 1, 0x8000u);
        } else {
            v2l = dsp_command(1, 1, 0);
        }
        if (arg0 != 0) {
            v2l = dsp_command(1, 2, (uint8_t)(v0 | 1u));
        } else {
            v2l = dsp_command(1, 2, v0);
        }
        switch ((uint16_t)arg1) {
        case 0:
            v2l = dsp_command(1, 3, 0x3800);
            break;
        case 1:
            v2l = dsp_command(1, 3, 0);
            uart1_puts(TXT_TEST_MODE_1_F9F9);
            break;
        case 2:
            v2l = dsp_command(1, 3, 0x2000);
            uart1_puts(TXT_TEST_MODE_2);
            break;
        case 3:
            v2l = dsp_command(1, 3, 0x800);
            uart1_puts(TXT_TEST_MODE_3);
            break;
        case 4:
            v2l = dsp_command(1, 3, 0x1000);
            uart1_puts(TXT_TEST_MODE_4);
            break;
        default:
            break;
        }
        v2l = dsp_command(1, 0, 0x10);
        dsp_command(0, 0, 0);
        do {
            v2l = dsp_command(0, 0, 0);
        } while (v2l != 0ul);
        v2l = dsp_command(1, 0, 6);
        dsp_command(0, 0, 0);
        do {
            v2l = dsp_command(0, 0, 0);
        } while (v2l != 0ul);
        v2l = dsp_command(1, 0, 5);
        dsp_command(0, 0, 0);
        do {
            v2l = dsp_command(0, 0, 0);
        } while (v2l != 0ul);
        v2l = dsp_command(1, 0, 2);
        dsp_command(0, 0, 0);
        do {
            v2l = dsp_command(0, 0, 0);
        } while (v2l != 0ul);
    }
}

/* 0x025f92 */
void dsp_init_flash(void)
{
    uint16_t v12, v18;

    v18 = 0;
    uart1_puts(TXT_INITIALIZE_ADSP21489_IN_FLASH_RE_WRI);
    PIN_LOW(DSP_RESET);
    delay_poll(65535u);
    PIN_HIGH(DSP_RESET);
    delay_poll(65535u);
    delay_poll(65535u);
    v12 = dsp_command(1, 6, 0xa5);
    while ((PORTE & 0x80) == 0) {
        v18++;
    }
    do {
        if (g_start_progress <= 98) {
            buffer_service();
        }
        v12 = dsp_command(0, 0x3f, 0);
        v12 = dsp_command(0, 0, 0);
    } while (((v12 ^ 1) & 1) != 0);
}

/* 0x026010 -- unbenutzt */
void dsp_flash_erase_all(void)
{
    uint32_t v0l;

    v0l = dsp_command(1, 1, 0);
    v0l = dsp_command(1, 2, 0);
    v0l = dsp_command(1, 3, 0xfff);
    v0l = dsp_command(1, 4, 0xff00u);
    v0l = dsp_command(1, 0, 0xbd);
    dsp_command(0, 0, 0);
    do {
        v0l = dsp_command(0, 0, 0);
    } while (v0l != 0ul);
    v0l = dsp_command(0, 0x33, 0);
    v0l = dsp_command(0, 0, 0);
}

/* 0x026078 -- unbenutzt */
void dsp_flash_erase_all_wait(void)
{
    uint16_t v0, v2, t9;
    uint32_t t0, t1, t2, t3, t4, t5, t8, t10;

    t0 = dsp_command(1, 1, 0);
    v0 = t0;
    v2 = t0 >> 16;
    t1 = dsp_command(1, 2, 0);
    v0 = t1;
    v2 = t1 >> 16;
    t2 = dsp_command(1, 3, 0xfff);
    v0 = t2;
    v2 = t2 >> 16;
    t3 = dsp_command(1, 4, 0xff00u);
    v0 = t3;
    v2 = t3 >> 16;
    t4 = dsp_command(1, 0, 0xb4);
    v0 = t4;
    v2 = t4 >> 16;
    dsp_command(0, 0, 0);
    do {
        t5 = dsp_command(0, 0, 0);
        v0 = t5;
        v2 = t5 >> 16;
    } while (U32(v0, v2) != 0ul);
    v0 = 0;
    v2 = 0;
    t8 = dsp_command(0, 0x34, 0);
    v0 = t8;
    v2 = t8 >> 16;
    t9 = dsp_command(0, 0x35, 0);
    v0 = v0;
    v2 = t9 | v0;
    t10 = dsp_command(0, 0, 0);
    v0 = (uint16_t)t10 | v0;
    v2 = (uint16_t)(t10 >> 16) | v0;
}

/* 0x0260f6 */
void dsp_boot_start(void)
{
    uint32_t v0l;

    v0l = 0ul;
    v0l = dsp_command(1, 1, 0);
    v0l = dsp_command(1, 2, 0);
    v0l = dsp_command(1, 3, 0xfff);
    v0l = dsp_command(1, 4, 0xff00u);
    v0l = dsp_command(1, 0, 0xbd);
    dsp_command(0, 0, 0);
    do {
        v0l = dsp_command(0, 0, 0);
    } while (v0l != 0ul);
    v0l = dsp_command(0, 0x33, 0);
    v0l = dsp_command(0, 0, 0);
}

/* 0x026162 */
void dsp_boot_check(void)
{
    uint16_t v4, v6, v8, v10, t11, t12;
    uint32_t v0l;

    v0l = dsp_command(1, 0, 0xb5);
    v0l = dsp_command(0, 0, 0);
    do {
        v0l = dsp_command(0, 0, 0);
    } while (v0l != 0ul);
    v4 = dsp_command(0, 0x36, 0);
    v6 = dsp_command(0, 0x37, 0);
    v8 = dsp_command(0, 0x38, 0);
    v10 = dsp_command(0, 0x39, 0);
    v0l = dsp_command(0, 0, 0);
    sprintf_ram(text_buf, TXT_VERSION_INFORMATION_0X_04X_04X_04X_0, v4, v6, v8, v10);
    uart1_puts(text_buf);
    sprintf_ram(text_buf, TXT_2X, v6 >> 8);
    strcpy_(0x3cec, text_buf);
    t11 = strlen_(0x3cec) + 0x3cec;
    MEM8(t11) = 0x2e;
    MEM8(t11 + 1) = 0;
    if ((v6 & 0xff) <= 9) {
        t12 = strlen_(0x3cec) + 0x3cec;
        MEM8(t12) = 0x30;
        MEM8(t12 + 1) = 0;
    }
    sprintf_ram(text_buf, TXT_X, v6 & 0xff);
    strcat_(0x3cec, text_buf);
    g16_3cf6 = 0;
    g8_3cf8 = v6 >> 8;
    g8_3cf9 = v6;
    if (g8_3cf8 == 255 && g8_3cf9 == 255) {
        g_dsp_absent = 1;
        uart1_puts(TXT_ADSP_BOOTUP_FAIL);
    } else {
        g_dsp_absent = 0;
    }
}

/* 0x026286 */
void dsp_flash_erase(void)
{
    uint32_t v0l;

    v0l = 0ul;
    dsp_boot_check();
    v0l = dsp_command(1, 1, 0);
    v0l = dsp_command(1, 0, 0xb0);
    dsp_command(0, 0, 0);
    do {
        v0l = dsp_command(0, 0, 0);
    } while (v0l != 0ul);
    uart1_puts(TXT_FLASH_ERASE);
    v0l = dsp_command(1, 1, 0x416);
    v0l = dsp_command(1, 0, 0xb1);
    dsp_command(0, 0, 0);
    do {
        v0l = dsp_command(0, 0, 0);
    } while (v0l != 0ul);
    uart1_puts(TXT_FINISH);
}

/* 0x0262fa */
uint32_t dsp_flash_write(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3)
{
    uint8_t v6;
    uint16_t i, v8, v10, v12, v14, v16, j, v20, t0;
    uint32_t t7, v34l, v22l;

    v22l = 0ul;
    v16 = 0;
    v14 = 0;
    v12 = arg2;
    t0 = arg1;
    v8 = arg0;
    v10 = t0;
    v6 = 1;
    i = 0;
    if (arg2 == 0 || arg3 == 0) {
        v34l = 0ul;
        return v34l;
    }
    v14 = arg3;
    while (v14 != 0) {
        if (v14 > 128) {
            v16 = 128;
            v14 -= 128;
        } else {
            v16 = v14;
            v14 = 0;
        }
        v6 = 0;
        for (i = 0; i < v16; i++) {
            if (MEM8(i + v12) != 0xff) {
                v6 = 1;
                break;
            }
        }
        if (v6 != 0) {
            for (j = 0; j < v16; j += 2) {
                v20 = MEM8(v12);
                v12++;
                v20 = (v20 << 8) | MEM8(v12);
                v12++;
                v22l = dsp_command(1, (j >> 1) + 4096, v20);
            }
            v22l = dsp_command(1, 1, (v10 << 8) | (v8 >> 8));
            v22l = dsp_command(1, 2, (v8 & 0xff) << 8);
            v22l = dsp_command(1, 0, 0xb2);
            dsp_command(0, 0, 0);
            do {
                v22l = dsp_command(0, 0, 0);
            } while (v22l != 0ul);
        } else {
            v12 += v16;
        }
        t7 = (uint32_t)v16 + U32(v8, v10);
        v8 = t7;
        v10 = t7 >> 16;
    }
    v34l = U32(v8, v10);
    return v34l;
}
