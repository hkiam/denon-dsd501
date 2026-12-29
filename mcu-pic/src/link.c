/*
 * link.c -- SPI-Protokoll zum CX870-Modul.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x01601a */
void link_req_poll(void)
{
    if ((g_link_flags & 0x80) == 0) {
        if ((PORTD & 0x20) != 0 || (g_link_flags & 8) != 0) {
            if (g_link_timer > 199 && (g_link_flags & 4) != 0) {
                g_link_timer = 0;
                g_link_flags &= ~8u;
            }
            if ((g_link_flags & 8) == 0) {
                g_link_flags |= 8;
                reg_read_req(0);
            }
            if ((g_link_flags & 8) == 0) {
                return;
            }
            g_rx_type = 0;
            link_receive();
            link_dispatch();
            return;
        }
        if ((PORTD & 0x20) != 0 || (g_link_flags & 8) != 0) {
            return;
        }
        g_link_flags &= ~8u;
        g_rx_type = 0;
        g_rx_reg = 0;
        g_rx_v1 = 0;
        g_rx_v2 = 0;
    } else if (g_link_timer > 600) {
        g_link_timer = 0;
        g_link_flags |= 4;
        g_link_flags &= ~0x80u;
    }
}

/* 0x0160c2 -- Frame FF 00 reg v1 v2 */
void reg_write(uint8_t reg, uint8_t v1, uint8_t v2)
{
    PIN_LOW(MODULE_CS);
    link_begin(0);
    link_send(reg);
    link_send(v1);
    link_send(v2);
    PIN_HIGH(MODULE_CS);
    if (reg == 40 && v1 == 36 && v2 == 32) {
        g_module_ready = 0;
    }
}

/* 0x0161f0 -- Frame FF 01 reg 00 00 */
void reg_read_req(uint16_t reg)
{
    PIN_LOW(MODULE_CS);
    link_begin(1);
    link_send(reg);
    spi1_send(0);
    spi1_send(0);
    PIN_HIGH(MODULE_CS);
}

/* 0x016278 -- Register lesen und auf Antwort warten */
void reg_read16(uint16_t reg)
{
    uint16_t v0;

    v0 = 0;
    PIN_LOW(MODULE_CS);
    link_begin(1);
    spi1_send(reg);
    spi1_send(0);
    spi1_send(0);
    PIN_HIGH(MODULE_CS);
    PIN_LOW(MODULE_CS);
    g8_0930 = spi1_exchange(0xff);
    while (g8_0930 == 255) {
        g8_0930 = spi1_exchange(0xff);
        v0++;
        if ((int16_t)v0 > 1000) {
            return;
        }
    }
    if (g8_0930 != 1) {
        while (g8_0930 != 255) {
            g8_0930 = spi1_exchange(0xff);
        }
    } else {
        g8_0931 = spi1_exchange(0xff);
        g8_0932 = spi1_exchange(0xff);
        g8_0933 = spi1_exchange(0xff);
        PIN_HIGH(MODULE_CS);
    }
}

/* 0x016392 -- Frame FF 02 reg len 00 daten */
void reg_write_block(uint16_t reg, uint16_t len, uint16_t src)
{
    uint16_t i;

    PIN_LOW(MODULE_CS);
    link_begin(2);
    link_send(reg);
    link_send(len);
    spi1_send(0);
    for (i = 0; i < len; i++) {
        link_send(MEM8(src));
        src++;
    }
    PIN_HIGH(MODULE_CS);
}

/* 0x0164d6 */
void cne_write(uint16_t reg)
{
    uint8_t v2 = 0;
    uint16_t i;
    volatile struct { uint8_t buf[6]; } loc __attribute__((aligned(2)));

    if (g_source == SRC_AIRPLAY) {
        v2 = 3;
    } else if (g_source == SRC_IPOD || g_source == 81) {
        v2 = 4;
    } else if (g_source == 7) {
        v2 = 1;
    }
    PIN_LOW(MODULE_CS);
    link_begin(2);
    link_send(reg);
    switch (reg) {
    case 0x40:
        spi1_send(4);
        spi1_send(0);
        spi1_send(v2);
        spi1_send(3);
        spi1_send(1);
        if (g_source == SRC_AIRPLAY) {
            link_send(g8_3a54);
        } else if (g_source == SRC_IPOD || g_source == 81) {
            link_send(g8_3a55);
        } else if (g_source == 7) {
            link_send(g8_3a6a);
        }
        break;
    case 0x58:
        for (i = 0; MEM8(i + 0x3677) != 0; i++) {
        }
        loc.buf[0] = 0;
        loc.buf[1] = 0;
        loc.buf[1] = (int16_t)i / (int16_t)0x109u;
        loc.buf[0] = i - loc.buf[1] * 265u;
        spi1_send(loc.buf[0]);
        spi1_send(loc.buf[1]);
        for (i = 0; MEM8(i + 0x3677) != 0; i++) {
            spi1_send(MEM8(i + 0x3677));
        }
        break;
    case 0x6c:
        spi1_send(4);
        spi1_send(0);
        spi1_send(1);
        spi1_send(0x50);
        spi1_send(0x42);
        spi1_send(0x43);
        break;
    case 0x68:
        spi1_send(2);
        spi1_send(0);
        spi1_send(0);
        spi1_send(0);
        break;
    default:
        break;
    }
    PIN_HIGH(MODULE_CS);
}

/* 0x01681c */
void cne_write_ssid(uint16_t reg)
{
    uint16_t i;
    volatile struct { uint8_t buf[40]; } loc __attribute__((aligned(2)));

    copy_bytes(ADDR(loc.buf), TXT_NETWORKING_JBCONNECT_JBCSSIDMA1SETUP, 37);
    PIN_LOW(MODULE_CS);
    link_begin(2);
    link_send(reg);
    if (reg == 69) {
        spi1_send(0x2a);
        spi1_send(0);
        spi1_send(0x57);
        spi1_send(0x1c);
        for (i = 0; (int16_t)i <= 36; i++) {
            spi1_send(loc.buf[i]);
        }
        spi1_send(g8_3a4c);
        spi1_send(g8_3a4e);
        spi1_send(g8_3a4f);
    }
}

/* 0x016922 */
void link_send_long(uint8_t reg, uint16_t len, uint16_t src)
{
    uint8_t v2;
    uint16_t i;

    PIN_LOW(MODULE_CS);
    link_begin(2);
    link_send(reg);
    v2 = len & 0xff;
    link_send(v2);
    v2 = ((int16_t)len >> 8) & 0xffu;
    link_send(v2);
    i = 0;
    for (i = 0; (int16_t)i < (int16_t)len; i++) {
        v2 = MEM8(i + src);
        switch (v2) {
        case 0x27:
            spi1_send(v2);
            break;
        case 0xff:
            spi1_send(0x27);
            v2 = 1;
            break;
        default:
            break;
        }
        spi1_send(v2);
    }
    PIN_HIGH(MODULE_CS);
}

/* 0x016aaa -- Frame FF 03 reg 00 00 */
void block_read_req(uint16_t reg)
{
    PIN_LOW(MODULE_CS);
    link_begin(3);
    link_send(reg);
    spi1_send(0);
    spi1_send(0);
    PIN_HIGH(MODULE_CS);
}

/* 0x016b32 -- Modul ueber RF0 neu starten und langsames SPI */
void module_power_cycle(void)
{
    uart1_puts(TXT_POWERONFORSURETIMER_UP);
    PIN_LOW(MODULE_RESET);
    BIT_CLR(SPI1STAT, 15);
    delay(65530u);
    delay(65530u);
    delay(65530u);
    SPI1STAT = 0;
    SPI1CON1 = 4;
    BIT_SET(SPI1CON1, 5);
    SPI1CON2 = 0;
    BIT_CLR(SPI1CON1, 10);
    BIT_CLR(SPI1CON1, 8);
    BIT_SET(SPI1CON1, 6);
    BIT_SET(SPI1CON1, 9);
    BIT_CLR(IEC0, 10);
    BIT_CLR(IFS0, 10);
    BIT_SET(SPI1STAT, 15);
    link_pins_init();
    delay(50000u);
    delay(50000u);
    delay(50000u);
    delay(50000u);
    delay(5000);
    PIN_HIGH(RAIL_E0);
    PIN_HIGH(MODULE_RESET);
    delay(500);
    delay(50000u);
    delay(50000u);
    delay(50000u);
    delay(50000u);
    delay(50000u);
}

/* 0x016bb8 -- Frame vom Modul empfangen (Typ 1 und 3) */
void link_receive(void)
{
    uint8_t v6;
    uint16_t i, v2, v4, v8;

    v8 = 0;
    v6 = 0;
    PIN_LOW(MODULE_CS);
    g_link_flags |= 0x10;
    while ((g_link_flags & 0x10) != 0) {
        g_rx_type = spi1_exchange(0xff);
        while (g_rx_type == 255) {
            g_rx_type = spi1_exchange(0xff);
            v8++;
            if (v8 > 0xfde8u) {
                uart1_puts(TXT_SPI_TIMEOUT);
                break;
            }
        }
        if (g_rx_type == 1) {
            g_rx_reg = spi1_exchange(0xff);
            if (g_rx_reg == 0x27) {
                g_rx_reg = spi1_exchange(0xff);
                if (g_rx_reg == 1) {
                    g_rx_reg = 0xff;
                } else if (g_rx_reg == 0x27) {
                    g_rx_reg = 0x27;
                }
            }
            g_rx_v1 = spi1_exchange(0xff);
            if (g_rx_v1 == 0x27) {
                g_rx_v1 = spi1_exchange(0xff);
                if (g_rx_v1 == 1) {
                    g_rx_v1 = 0xff;
                } else if (g_rx_v1 == 0x27) {
                    g_rx_v1 = 0x27;
                }
            }
            g_rx_v2 = spi1_exchange(0xff);
            if (g_rx_v2 == 0x27) {
                g_rx_v2 = spi1_exchange(0xff);
                if (g_rx_v2 == 1) {
                    g_rx_v2 = 0xff;
                } else if (g_rx_v2 == 0x27) {
                    g_rx_v2 = 0x27;
                }
            }
            g_link_flags &= ~0x10u;
            g_link_flags &= ~8u;
        } else if (g_rx_type == 3) {
            g_rx_reg = spi1_exchange(0xff);
            if (g_rx_reg == 0x27) {
                g_rx_reg = spi1_exchange(0xff);
                if (g_rx_reg == 1) {
                    g_rx_reg = 0xff;
                } else if (g_rx_reg == 0x27) {
                    g_rx_reg = 0x27;
                }
            }
            g_rx_v1 = spi1_exchange(0xff);
            if (g_rx_v1 == 0x27) {
                g_rx_v1 = spi1_exchange(0xff);
                if (g_rx_v1 == 1) {
                    g_rx_v1 = 0xff;
                } else if (g_rx_v1 == 0x27) {
                    g_rx_v1 = 0x27;
                }
            }
            g_rx_v2 = spi1_exchange(0xff);
            if (g_rx_v2 == 0x27) {
                g_rx_v2 = spi1_exchange(0xff);
                if (g_rx_v2 == 1) {
                    g_rx_v2 = 0xff;
                } else if (g_rx_v2 == 0x27) {
                    g_rx_v2 = 0x27;
                }
            }
            v4 = 0;
            v4 = (g_rx_v2 << 8) + g_rx_v1;
            v2 = 3;
            i = 0;
            for (i = 0; (int16_t)i < (int16_t)v4; i++) {
                v2++;
                v6 = spi1_exchange(0xff);
                if (v6 == 39) {
                    v6 = spi1_exchange(0xff);
                    if (v6 == 1) {
                        v6 = 255;
                    }
                }
                MEM8(v2 + 6474) = v6;
            }
            g_link_flags &= ~0x10u;
            g_link_flags &= ~8u;
        } else if (g_rx_type == 255) {
            g_link_flags &= ~0x10u;
            if (g16_3844 == 0 && g_module_ready == 0) {
                g16_3844 = 0xffffu;
                PIN_HIGH(MODULE_CS);
                module_power_cycle();
                return;
            }
        }
    }
    PIN_HIGH(MODULE_CS);
}

/* 0x016eac -- Register anfordern und Antwort verteilen */
void link_request_and_dispatch(uint8_t type, uint16_t reg)
{
    if (type == 0) {
        reg_read_req(reg);
    } else {
        block_read_req(reg);
    }
    g_rx_type = 0;
    link_receive();
    link_dispatch();
}

/* 0x016ece -- CnE-Konfiguration R/W (Register 0x45) */
void cne_command(uint16_t key, uint16_t read, uint16_t value)
{
    uint8_t v4, v5;
    uint16_t v2, j, i;
    volatile struct { uint8_t buf[8]; } loc __attribute__((aligned(2)));

    for (i = 0; MEM8(i + key) != 0; i++) {
    }
    j = 0;
    if (read == 0) {
        while (MEM8(j + value) != 0) {
            j++;
        }
    }
    if (read == 0) {
        v5 = 87;
    } else {
        v5 = 82;
    }
    v4 = i;
    v2 = i + j + 2;
    loc.buf[0] = 0;
    loc.buf[1] = 0;
    loc.buf[1] = v2 / 265;
    loc.buf[0] = v2 - loc.buf[1] * 265u;
    PIN_LOW(MODULE_CS);
    link_begin(2);
    spi1_send(0x45);
    spi1_send(loc.buf[0]);
    if (loc.buf[0] == 0x27) {
        spi1_send(loc.buf[0]);
    } else if (loc.buf[0] == 0xff) {
        spi1_send(1);
    }
    spi1_send(loc.buf[1]);
    spi1_send(v5);
    spi1_send(v4);
    for (i = 0; MEM8(i + key) != 0; i++) {
        link_send(MEM8(i + key));
    }
    if (read == 0) {
        for (j = 0; MEM8(j + value) != 0; j++) {
            link_send(MEM8(j + value));
        }
    }
    PIN_HIGH(MODULE_CS);
}
