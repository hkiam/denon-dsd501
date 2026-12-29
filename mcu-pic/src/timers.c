/*
 * timers.c -- Timer, Verzoegerung, SPI1-Grundfunktionen.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x02896c -- Umlaufender Einstellungsspeicher */
void settings_append(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3)
{
    uint16_t i;
    uint32_t t0, t1;

    for (i = 0; i <= 6999; i += 7) {
        t0 = U32(arg0, arg1) + (uint32_t)i;
        extflash_read((uint16_t)t0, (uint16_t)(t0 >> 16), 1, 0);
        if (g8_38be == 255) {
            break;
        }
    }
    if (i <= 6999) {
        extflash_write_enable();
        t1 = U32(arg0, arg1) + (uint32_t)i;
        extflash_program((uint16_t)t1, (uint16_t)(t1 >> 16), arg2, arg3);
        while ((uint8_t)extflash_is_busy() != 0) {
        }
        extflash_write_disable();
    } else {
        extflash_write_enable();
        extflash_erase_sector(arg0, arg1);
        while ((uint8_t)extflash_is_busy() != 0) {
        }
        extflash_write_enable();
        extflash_program(arg0, arg1, arg2, arg3);
        while ((uint8_t)extflash_is_busy() != 0) {
        }
        extflash_write_disable();
    }
}

/* 0x0289ea */
void settings_load_last(uint16_t arg0, uint16_t arg1)
{
    uint16_t i;
    uint32_t t0, t2, v2l;

    v2l = U32(arg0, arg1);
    for (i = 0; i <= 6999; i += 7) {
        t0 = v2l + (uint32_t)i;
        extflash_read((uint16_t)t0, (uint16_t)(t0 >> 16), 1, 0);
        if (g8_38be == 255) {
            break;
        }
    }
    if (i == 0) {
        g8_38be = 0;
        g8_38bf = 0;
        g8_38c0 = 0;
        g8_38c1 = 0;
        g8_38c2 = 0;
        g8_38c3 = 0;
        g8_38c4 = 0;
    } else if (i <= 7000) {
        t2 = v2l + (uint32_t)i - 7ul;
        extflash_read((uint16_t)t2, (uint16_t)(t2 >> 16), 7, 0);
    }
}

/* 0x028a6a */
void timers_init(void)
{
    uint16_t v0, v2;

    v2 = 0xffa5u;
    v0 = 312;
    timer4_open(v2, v0);
    v2 = 0xfffau;
    timer4_int_config(v2);
    v2 = 0xff85u;
    v0 = 32;
    timer2_open(v2, v0);
    v2 = 0xfffeu;
    timer2_int_config(v2);
    v2 = 0xffadu;
    v0 = 312;
    timer3_open(v2, v0);
    v2 = 0xfffau;
    timer3_int_config(v2);
}

/* 0x028abe */
void ISR_ATTR isr_timer4(void)
{
    BIT_CLR(IFS1, 11);
    g_tick_flags |= 8;
    if (g8_3ccd > 89) {
        g_tick_flags |= 0x40;
        g8_3ccd = 0;
    } else {
        g8_3ccd++;
    }
    if (g8_3cce > 199) {
        g_tick_flags |= 0x80;
        g8_3cce = 0;
    } else {
        g8_3cce++;
    }
    if (g8_3ccf > 9) {
        g_tick_flags |= 0x100;
        g8_3ccf = 0;
    } else {
        g8_3ccf++;
    }
    if (g8_3a57 != 0) {
        g16_3cd6++;
    }
    g_link_timer++;
    if (g_module_ready != 0 && g_i2c1_busy == 0 && g_dl_retries == 0) {
        touch_poll();
    }
    if (g16_3c78 != 0) {
        g16_3c78--;
        if (g16_3c78 == 0) {
            uart1_puts(TXT_UART2_STATUS_TRIGGER_1_TIMMER);
            g_u2_packet_ready = 1;
        }
    }
}

/* 0x028b8c */
void ISR_ATTR isr_timer2(void)
{
    BIT_CLR(IFS0, 7);
    g_ir_ticks++;
    if (g_ir_ticks > 0x3a97) {
        g_ir_ticks = 0;
        g_ir_flags &= ~4u;
        if ((g_ir_flags & 2) != 0) {
            g_ir_flags |= 8;
            g_ir_code0 = g8_3ce0;
            g_ir_code1 = g8_3ce1;
            g_ir_code2 = g8_3ce2;
            g_ir_code3 = g8_3ce3;
            g_ir_code4 = g8_3ce4;
            g_ir_code5 = g8_3ce5;
        }
        g8_3ce0 = 0;
        g8_3ce1 = 0;
        g8_3ce2 = 0;
        g8_3ce3 = 0;
        g8_3ce4 = 0;
        g8_3ce5 = 0;
    }
    g_tick_flags |= 0x10;
}

/* 0x028c18 */
void ISR_ATTR isr_timer3(void)
{
    BIT_CLR(IFS0, 8);
    if ((int16_t)g16_36f6 > 0) {
        g16_36f6--;
        if (g16_36f6 == 0) {
            if (g_display_text_shown == 0) {
                g_redraw_home = 1;
            }
            if (g8_372b != 0) {
                g8_372d = 1;
            }
        }
    }
    if (g_screen_timer != 0 && g8_36ba == 0) {
        g_screen_timer--;
    }
    if ((int16_t)g16_3844 > 0) {
        g16_3844--;
    }
    if ((int16_t)g16_3c6a > 0) {
        g16_3c6a--;
    }
    if ((int16_t)g16_386a > 0) {
        g16_386a--;
    }
    if ((int16_t)g_wps_button_timer > 0) {
        g_wps_button_timer--;
    }
    if ((int16_t)g16_3cb2 > 0) {
        g16_3cb2--;
    }
    if ((int16_t)g16_3cb8 > 0) {
        g16_3cb8--;
    }
    if (g16_37ea != 0) {
        g16_37ea--;
    }
    if (g16_37ee != 0) {
        g16_37ee--;
    }
    if (g16_37f4 != 0) {
        g16_37f4--;
    }
    if (g16_37f6 != 0) {
        g16_37f6--;
    }
    if (g16_37f8 != 0) {
        g16_37f8--;
    }
    if (g_ui_timeout > 0) {
        g_ui_timeout--;
    }
    if ((int16_t)g16_3810 > 0) {
        g16_3810--;
    }
    if ((int16_t)g16_380e > 0) {
        g16_380e--;
    }
    if (g_anim_timer != 0) {
        g_anim_timer--;
    }
    if ((int32_t)g_sleep_countdown > 0) {
        g_sleep_countdown--;
    }
    if ((int16_t)g16_0a6c > 0) {
        g16_0a6c--;
    }
    if ((int16_t)g16_3632 > 0) {
        g16_3632--;
    }
    if (g32_3814 != 0ul && g32_3814 != 0xfffffffful && g_auto_adjust == 1) {
        g32_3814--;
    }
    if ((int16_t)g16_3b5a > 0) {
        g16_3b5a--;
    }
    if ((int16_t)g16_382a > 0) {
        g16_382a--;
    }
    if ((int16_t)g16_3ab6 > 0) {
        g16_3ab6--;
    }
    if ((int16_t)g_wps_timer > 0) {
        g_wps_timer--;
    }
    if ((int16_t)g16_382c > 0) {
        g16_382c--;
    }
    if ((int16_t)g16_382e > 0) {
        g16_382e--;
    }
    if ((int16_t)g_power_off_timer > 0) {
        g_power_off_timer--;
    }
    if (g_standby_countdown > 0) {
        g_standby_countdown--;
    }
    if ((int16_t)g16_3840 > 0) {
        g16_3840--;
    }
    if ((int16_t)g16_3ca6 > 0) {
        g16_3ca6--;
    }
    if ((int16_t)g16_385c > 0) {
        g16_385c--;
    }
    if ((int16_t)g16_3858 > 0) {
        g16_3858--;
    }
    if (g32_3848 != 0ul && g_cne_step > 29 && g8_18e9 == 0) {
        g32_3848--;
    }
    if (g16_387c != 0) {
        g16_387c--;
    }
}

/* 0x028e44 -- Modul ueber RF0 aus dem Reset */
void module_reset(void)
{
    BIT_SET(LATC, 13);
    delay(5000);
    PIN_HIGH(RAIL_E0);
    PIN_HIGH(MODULE_RESET);
    delay(500);
    delay(50000u);
    delay(50000u);
    delay(50000u);
    delay(50000u);
    delay(50000u);
    BIT_CLR(LATC, 13);
}

/* 0x028e6e */
/* Zeitbasis der Firmware: w0/4 Durchlaeufe zu genau 8 Takten wie im Original
 * (dec 1, 4x nop, cp0 1, bra 2), also rund w0 * 0,5 us bei Fcy = 4 MHz. */
void delay(uint16_t w0)
{
    w0 >>= 2;
    if (w0 != 0u) {
        __asm__ volatile ("1: dec %0,%0\n\t.rept 4\n\tnop\n\t.endr\n\tcp0 %0\n\tbra nz,1b" : "+r" (w0));
    }
}

/* 0x028e8c -- delay mit Bedienung des UART-Puffers */
void delay_poll(uint16_t count)
{
    count >>= 2;
    while (count != 0) {
        count--;
        Nop();   /* taktgleich zum Original: 16 Takte je Durchlauf */
        Nop();
        Nop();
        Nop();
        Nop();
        Nop();
        if (g_start_progress <= 98 && g16_3836 != 0) {
            buffer_service();
        }
    }
}

/* 0x028eba */
void buffer_service(void)
{
    if (g16_3836 != 0) {
        if (g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if ((g_tick_flags & 0x40) != 0) {
            g_start_progress++;
            if (g_start_progress <= 9) {
                sprintf_ram(text_buf, TXT_STARTING, g_start_progress);
            } else {
                sprintf_ram(text_buf, TXT_STARTING_FDAA, g_start_progress);
            }
            oled_draw_text_ram(0x0e, text_buf, 0x0f, 0xff, 0, 0);
            oled_draw_text_ram(2, 0xfdb9u, 0x64, 0, 0, 0x64);
            g_tick_flags &= ~0x40u;
        }
    }
}

/* 0x028f44 */
void spi1_init_fast(void)
{
    SPI1STAT = 0;
    SPI1CON1 = 0x1f;
    BIT_SET(SPI1CON1, 5);
    SPI1CON2 = 0;
    BIT_CLR(SPI1CON1, 10);
    BIT_CLR(SPI1CON1, 8);
    BIT_SET(SPI1CON1, 6);
    BIT_SET(SPI1CON1, 9);
    BIT_CLR(IEC0, 10);
    BIT_CLR(IFS0, 10);
    BIT_SET(SPI1STAT, 15);
}

/* 0x028f66 */
KEEP_TIMING
void spi1_put(uint16_t arg0)
{
    while ((SPI1STAT & 2) != 0) {
    }
    SPI1BUF = arg0;
}

/* 0x028f7c */
KEEP_TIMING
void spi1_wait(void)
{
    while ((SPI1STAT & 1) == 0) {
    }
}

/* 0x028f8c */
void fn_028f8c(void)
{
}

/* 0x028f92 */
void fn_028f92(void)
{
}

/* 0x028f98 */
void fn_028f98(void)
{
}
