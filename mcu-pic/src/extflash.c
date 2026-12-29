/*
 * extflash.c -- Externes SPI-Flash, Einstellungen.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* Puffer fuer gelesene Daten */
#define FLASH_BUF  0x38be

/* 24-Bit-Adresse senden, hoechstes Byte zuerst. */
static inline __attribute__((always_inline)) void send_address(uint16_t lo, uint16_t hi)
{
    extflash_xfer(hi);
    extflash_xfer(lo >> 8);
    extflash_xfer(lo);
}

/* 0x0281ca */
void extflash_pins_init(void)
{
    PIN_HIGH(EXTFLASH_CS);
    BIT_CLR(TRISF, 2);
    BIT_CLR(TRISD, 1);
    BIT_CLR(TRISD, 2);
    BIT_SET(TRISD, 3);
}

/* 0x0281da */
uint16_t extflash_xfer(uint8_t b)
{
    spi1_put(b);
    spi1_wait();
    return (uint16_t)(uint8_t)SPI1BUF;
}

/* 0x0281f0 -- Kommando 0x90 */
void extflash_read_id(uint8_t arg0)
{
    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x90);
    extflash_xfer(0);
    extflash_xfer(0);
    extflash_xfer(arg0);
    extflash_xfer(0xff);
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x028214 -- Kommando 0x9F */
void extflash_read_jedec_id(void)
{
    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x9f);
    extflash_xfer(0xff);
    extflash_xfer(0xff);
    extflash_xfer(0xff);
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x028264 -- Kommando 0x03 */
void extflash_read_to(uint16_t addr_lo, uint16_t addr_hi, uint16_t len_lo, uint16_t len_hi)
{
    uint32_t len = U32(len_lo, len_hi), i;

    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x03);
    send_address(addr_lo, addr_hi);
    for (i = 0; i < len; i++) {
        MEM8(FLASH_BUF + (uint16_t)i) = extflash_xfer(0xff);
    }
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x02832c -- liest nach 0x38BE */
void extflash_read(uint16_t addr_lo, uint16_t addr_hi, uint16_t len_lo, uint16_t len_hi)
{
    uint32_t len = U32(len_lo, len_hi), i;

    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x0b);
    send_address(addr_lo, addr_hi);
    extflash_xfer(0xff);                    /* Wartebyte bei Fast Read */
    for (i = 0; i < len; i++) {
        MEM8(FLASH_BUF + (uint16_t)i) = extflash_xfer(0xff);
    }
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x0283f8 -- Kommando 0x02 (256 Bytes) */
void extflash_program_page(uint16_t addr_lo, uint16_t addr_hi, uint16_t src)
{
    uint16_t i;

    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x02);
    send_address(addr_lo, addr_hi);
    for (i = 0; i < 256; i++) {
        extflash_xfer(MEM8(src + i));
    }
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x0284b0 */
void extflash_write_enable(void)
{
    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(6);
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x0284be */
void extflash_write_disable(void)
{
    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(4);
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x0284cc */
void extflash_write_status(uint8_t status)
{
    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(1);
    extflash_xfer(status);
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x0284e0 */
uint16_t extflash_read_status(void)
{
    uint8_t v0;

    v0 = 0;
    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(5);
    v0 = extflash_xfer(0xff);
    PIN_HIGH(EXTFLASH_CS);
    return (uint16_t)v0;
}

/* 0x0284fa */
void extflash_erase_sector(uint16_t addr_lo, uint16_t addr_hi)
{
    uint16_t v4, v6, v8, v10, t0, t1, t3, t4, t5, t6;
    uint16_t t7;

    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0xd8);
    t0 = addr_lo;
    v4 = addr_hi & 0xff;
    v6 = 0;
    t1 = v4;
    v4 = 0;
    v6 = t1;
    t3 = v6;
    v4 = t0;
    v6 = 0;
    extflash_xfer(t3 | v6);
    t4 = addr_lo;
    v8 = addr_hi & 0;
    v10 = 0;
    t5 = v8;
    v8 = 0;
    v10 = t5;
    t6 = v8;
    t7 = v10;
    v8 = t4;
    v10 = 0;
    extflash_xfer(((t7 | v10) << 8) | ((t6 | v8) >> 8));
    extflash_xfer(addr_lo);
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x028586 */
uint16_t extflash_is_busy(void)
{
    uint16_t v2;

    if ((extflash_read_status() & 1) != 0) {
        v2 = 1;
    } else {
        v2 = 0;
    }
    return v2;
}

/* 0x0285a4 */
void extflash_program(uint16_t addr_lo, uint16_t addr_hi, uint16_t src, uint16_t len)
{
    uint16_t i;

    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x02);
    send_address(addr_lo, addr_hi);
    for (i = 0; i < len; i++) {
        extflash_xfer(MEM8(src + i));
    }
    PIN_HIGH(EXTFLASH_CS);
}

/* 0x02865e */
uint32_t extflash_write(uint16_t addr_lo, uint16_t addr_hi, uint16_t src, uint16_t len)
{
    uint32_t addr = U32(addr_lo, addr_hi);
    uint16_t left = len, n;

    while ((uint8_t)extflash_is_busy() != 0) {
    }
    while (left != 0) {
        extflash_write_enable();
        n = left > 256 ? 256 : left;
        extflash_program((uint16_t)addr, (uint16_t)(addr >> 16), src, n);
        while ((uint8_t)extflash_is_busy() != 0) {
        }
        left -= n;
        addr += n;
        src += n;
    }
    return len;
}

/* 0x0286e6 */
void extflash_write_block(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3)
{
    uint16_t v0, v2, v4, t0, t1;
    uint32_t t7, v10l;

    v10l = U32(arg2, arg3);
    v4 = 0;
    t0 = arg0;
    t1 = arg1;
    v0 = t0;
    v2 = t1;
    v4 = 300;
    while ((uint8_t)extflash_is_busy() != 0) {
        v4--;
        if (v4 == 0xffffu) {
            copy_bytes(text_buf, TXT_WRITE_TIMEOUT_1, 21);
            uart1_puts(text_buf);
            goto L_0287a0;
        }
        delay(50000u);
        delay(50000u);
        delay(50000u);
    }
L_0287a0: ;
    while (U32(v0, v2) < v10l) {
        extflash_write_enable();
        sprintf_ram(text_buf, TXT_ERASE_ADDRESS_0X_04X_04X, v2, v0);
        uart1_puts(text_buf);
        extflash_erase_sector(v0, v2);
        v4 = 6;
        while ((uint8_t)extflash_is_busy() != 0) {
            v4--;
            if (v4 == 0xffffu) {
                copy_bytes(text_buf, TXT_WRITE_TIMEOUT_2, 21);
                uart1_puts(text_buf);
                break;
            }
            delay(50000u);
            delay(50000u);
            delay(50000u);
        }
        t7 = 0x10000ul + U32(v0, v2);
        v0 = t7;
        v2 = t7 >> 16;
    }
}

/* 0x0287ae */
uint32_t extflash_verify(uint16_t addr_lo, uint16_t addr_hi, uint16_t ref, uint16_t len)
{
    uint32_t addr = U32(addr_lo, addr_hi), i, at;
    uint8_t b, different = 0;

    PIN_LOW(EXTFLASH_CS);
    extflash_xfer(0x0b);
    send_address(addr_lo, addr_hi);
    extflash_xfer(0xff);
    sprintf_ram(text_buf, TXT_VERIFY_ADDRESS_0X_04X_04X, addr_hi, addr_lo);
    uart1_puts(text_buf);
    for (i = 0; i < len; i++) {
        b = extflash_xfer(0xff);
        g32_39be += b;                      /* Pruefsumme */
        if (MEM8(ref + (uint16_t)i) != b) {
            different = 1;
            at = addr + i;
            sprintf_ram(text_buf, TXT_ADDRESS_0X_04X_04X_IS_DIFFERENT_0X_0, (uint16_t)(at >> 16), (uint16_t)at, b, MEM8(ref + (uint16_t)i));
            uart1_puts(text_buf);
        }
    }
    PIN_HIGH(EXTFLASH_CS);
    if (!different) {
        sprintf_ram(text_buf, TXT_VERIFID_OK_CHECKSUM_0X_04X_04X, g16_39c0, g16_39be);
        uart1_puts(text_buf);
    }
    return len;
}

/* 0x028940 */
void settings_write(uint16_t arg0, uint16_t arg1, uint16_t arg2)
{
    extflash_write_enable();
    extflash_program(arg0, arg1, arg2, 1);
    while ((uint8_t)extflash_is_busy() != 0) {
    }
    extflash_write_disable();
}

/* 0x02895c */
void settings_read(uint16_t arg0, uint16_t arg1)
{
    extflash_read(arg0, arg1, 6, 0);
}
