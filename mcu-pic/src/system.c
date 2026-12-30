/*
 * system.c -- Boot, Standby, Hauptprogramm.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* Der optimierte Code braucht je Runde weniger Takte als das Original.  Einige Fristen zaehlen aber Runden, etwa die
 * Schutzabschaltung (g16_3842 > 1000) und das Weiterruecken der Anzeige (g_scroll_timer).  Die Pause gleicht das aus;
 * eingemessen mit tools/decomp/doppellauf.py. */
#define LOOP_PAUSE(n) __asm__ volatile ("repeat #" #n "\n\tnop")

/* 0x017cf2 -- Vollstaendige Hardware-Initialisierung */
void system_boot(void)
{
    volatile struct { uint8_t buf2[21], buf23[25]; } loc __attribute__((aligned(2)));

    g16_3836 = 1;
    g8_3c6c = 0;
    board_init();
    pps_init();
    pps_lock();
    touch_pin_init();
    timers_init();
    ir_touch_int_init();
    uart1_init();
    uart2_init();
    sprintf_ram(ADDR(loc.buf23), TXT_V_DSD500, FW_VERSION);
    uart1_puts(ADDR(loc.buf23));
    spi1_init_fast();
    i2c1_init();
    touch_read(0x56, 4);
    touch_write(0x56, 0xbb, 0x0f);
    oled_i2c_init();
    touch_read(0x56, 4);
    touch_write(0x56, 0xbb, 0x0f);
    touch_read(0x56, 4);
    sprintf_ram(text_buf, TXT_TPAD_0X_0X_0X, g_touch_keys, g8_3bfc, g8_3bfd);
    uart1_puts(text_buf);
    if (g_touch_keys == 1) {
        g8_381c = 2;
    } else if (g_touch_keys == 2) {
        g8_381c = 3;
    } else if (g_touch_keys == 0x0c) {
        g8_381c = 1;
    } else if (g_touch_keys == 4) {
        g8_381c = 4;
    } else if (g_touch_keys == 6) {
        g8_381c = 5;
    }
    extflash_pins_init();
    extflash_read(0, 0, 1, 0);
    g8_3829 = g8_38be;
    sprintf_ram(text_buf, TXT_FONTLOCATION, g8_3829);
    uart1_puts(text_buf);
    dsp_pins_init();
    copy_bytes(ADDR(loc.buf2), TXT_DRCPROTOCOL_INIT, 21);
    uart1_puts(ADDR(loc.buf2));
    link_pins_init();
    uart1_puts(TXT_SSD1305_INIT);
    delay(65000u);
    oled_init();
    uart1_puts(TXT_DONE);
    oled_draw_ascii(6, TXT_COCOON, 0x28, 4, 1, 0);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    oled_draw_ascii(6, TXT_COCOON, 0x28, 4, 0, 0);
    oled_contrast(g_contrast);
    delay(60000u);
    g_source = SRC_IPOD;
    module_reset();
    link_wait_req_low_high();
    g16_36fc = 0;
    g16_36dc = 0;
    g_link_flags &= ~0x100u;
    g_key_flags &= ~0x40u;
    uart1_puts(TXT_MAIN_LOOP);
    g8_3a54 = 240u - (int16_t)(g_volume * 240u) / g_volume_max;
    g8_3a55 = (int16_t)(g_volume * 255u) / g_volume_max;
    g8_3a6a = (int16_t)(g_volume * 100u) / g_volume_max;
    g8_36d5 = g_volume;
    g_stream_running = 0;
    g8_383e = 0;
    if (((PORTB >> 8) & 0x10) != 0) {
        g_dsp_input = 1;
    } else {
        g_dsp_input = 0;
    }
    g_model_flags = 0;
    if ((PORTB & 0x20) != 0) {
        g_model_flags |= 1;
    }
    if ((PORTB & 0x10) != 0) {
        g_model_flags |= 2;
    }
    if ((PORTB & 8) != 0) {
        g_model_flags |= 4;
    }
    sprintf_ram(text_buf, TXT_MODULEINFO, g_model_flags & 3u);
    uart1_puts(text_buf);
    update_url_build(g_model_flags);
    settings_read(0, 0x3e);
    g_protect_code1 = g8_38be;
    g_protect_code2 = g8_38bf;
    sprintf_ram(text_buf, TXT_PROTECTION_0X_0X, g_protect_code1, g_protect_code2);
    uart1_puts(text_buf);
    g_power_off_timer = 0xffffu;
    g_sleep_countdown = 0xfffffffful;
    g16_37fe = 0xffffu;
    g16_3800 = 0xffffu;
    g_module_ready = 0;
    g_dsp_absent = 0;
    g8_0a79 = 0;
    g16_3826 = 0;
    g8_3cfc = 255;
    g_netlink_item = 0;
    g_ui_page = PAGE_HOME;
    g16_3814 = 0xffffu;
    g16_3816 = 0xffffu;
    g8_093a = 0;
    g16_3844 = 1000;
    g8_3634 = 0;
    g_prev_source = 255;
    g_update_state = 255;
    g16_37fc = 0;
    g8_3846 = 0;
    g16_3848 = 0xac00u;
    g16_384a = 263;
    g8_3854 = 0;
    g_dl_minutes = 0;
}

/* 0x018058 -- Abschalten inkl. Rail-Sequenz */
void system_power_off(uint8_t arg0, uint8_t arg1)
{
    uint16_t i, t0;
    volatile struct { uint8_t buf[6]; } loc __attribute__((aligned(2)));

    t0 = ADDR(loc.buf);
    MEM16(t0) = 0;
    MEM8(t0 + 2) = 0;
    g8_3846 = 0;
    g16_3848 = 0xac00u;
    g16_384a = 263;
    g8_3854 = 0;
    if (g_amp_mute_flag == 0) {
        amp_mute();
    }
    if (arg1 == 0) {
        if (g_factory_reset_item != 2) {
            oled_draw_ascii(7, TXT_GOODBYE, 0x28, 0, 1, 1);
        }
        uart1_puts(TXT_POWER_OFF);
        g_standby_countdown = 0xfffffffful;
        g_power_off_timer = 0xffffu;
        g_sleep_countdown = 0xfffffffful;
        g16_37fe = 0xffffu;
        g16_3800 = 0xffffu;
        g_module_ready = 0;
        g8_372a = 0;
        g_unit_on = 0;
        g_cne_step = 0;
        g_display_text_shown = 0;
        g_net_link_a = 0;
        g_net_link_b = 0;
        g_dsp_absent = 0;
        g8_0a79 = 0;
        g8_381c = 0;
        g16_3826 = 0;
        g8_093a = 0;
        g16_3844 = 0xffffu;
        g8_3c6c = 0;
        g8_3634 = 0;
        g8_381b = 0;
        g_prev_source = 255;
        g_update_state = 255;
        g_dl_minutes = 0;
        g16_3834 = 1;
    } else {
        for (i = 0; i <= 9; i++) {
            delay(60000u);
        }
        if (g_factory_reset_item != 2) {
            oled_draw_ascii(7, TXT_GOODBYE, 0x28, 0, 1, 1);
            i = 5000;
            uart1_puts(0xe2d9u);
            while (i != 0) {
                system_poll();
                i--;
            }
            uart1_puts(0xe2d9u);
            oled_draw_ascii(7, TXT_GOODBYE, 0x28, 0, 0, 1);
        } else {
            oled_draw_text(wstrlen(0x15ea), 0x15ea, 0x0a, 0, 0, 0);
        }
        g_sleep_countdown = 0ul;
        if (g_sleep_countdown == 0ul && g_ui_page != PAGE_STANDBY) {
            g8_3ab3 = g_ui_page;
            ui_set_page(PAGE_STANDBY);
            standby_control(1);
            g_sleep_countdown = 0xfffffffful;
        }
        oled_contrast(g_contrast);
        uart1_puts(TXT_NC_SLEEP_MODE);
    }
    if (arg0 != 0) {
        if (g8_2eb0 != (uint8_t)g_source) {
            if (g_source > 8) {
                g_source = SRC_IPOD;
            }
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_source);
            cne_command(TXT_KEY_SOURCE_E2F8, 0, ADDR(loc.buf));
            g8_2eb0 = g_source;
        }
        if ((uint16_t)(int8_t)g_saved_start_volume != g_start_volume) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_start_volume);
            cne_command(TXT_KEY_STARVOLUME_E308, 0, ADDR(loc.buf));
            g_saved_start_volume = g_start_volume;
        }
        if (g_saved_volume != (uint8_t)g_volume) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_volume);
            cne_command(TXT_KEY_CURRENTVOLUME_E31C, 0, ADDR(loc.buf));
            g_saved_volume = g_volume;
        }
        if ((uint16_t)(int8_t)g_saved_contrast != (uint16_t)g_contrast) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_contrast);
            cne_command(TXT_KEY_CONTRAST_E333, 0, ADDR(loc.buf));
            g_saved_contrast = g_contrast;
        }
        if (g_saved_volume_max != (uint8_t)g_volume_max) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_volume_max);
            cne_command(TXT_KEY_MAXVOL_E345, 0, ADDR(loc.buf));
            g_saved_volume_max = g_volume_max;
        }
        if ((uint16_t)(int8_t)g_saved_auto_adjust != (uint16_t)g_auto_adjust) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_auto_adjust);
            cne_command(TXT_KEY_AUTOADJUST_E355, 0, ADDR(loc.buf));
            g_saved_auto_adjust = g_auto_adjust;
        }
        if ((uint16_t)(int8_t)g_saved_time_zone != (uint16_t)g_time_zone) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_time_zone);
            cne_command(TXT_KEY_TIMEZONE_E369, 0, ADDR(loc.buf));
            g_saved_time_zone = g_time_zone;
        }
        if ((uint16_t)(int8_t)g_saved_summer_time != (uint16_t)g_summer_time) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_summer_time);
            cne_command(TXT_KEY_SUMMERTIME_E37B, 0, ADDR(loc.buf));
            g_saved_summer_time = g_summer_time;
        }
        if ((uint16_t)(int8_t)g_saved_language != (uint16_t)g_language) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_language);
            cne_command(TXT_KEY_LANGUAGE_E38F, 0, ADDR(loc.buf));
            g_saved_language = g_language;
        }
        if (!STR_EQ(saved_friendly_name, friendly_name)) {
            cne_command(TXT_KEY_FRIENDYNAME_E3A1, 0, friendly_name);
            strcpy_(saved_friendly_name, friendly_name);
        }
        if (g_saved_auto_standby != g_auto_standby) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_auto_standby);
            cne_command(TXT_KEY_AUTOSTANDBY_E3B6, 0, ADDR(loc.buf));
            g_saved_auto_standby = g_auto_standby;
        }
        if (g_saved_network_control != g_network_control) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_network_control);
            cne_command(TXT_KEY_NETWORKSETUP_E3CB, 0, ADDR(loc.buf));
            g_saved_network_control = g_network_control;
        }
        if (g_saved_language_setup != g_language_setup) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_language_setup);
            cne_command(TXT_KEY_LANGUAGESETUP_E3E1, 0, ADDR(loc.buf));
            g_saved_language_setup = g_language_setup;
        }
        if (g_saved_clock_setup != g_clock_setup) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_clock_setup);
            cne_command(TXT_KEY_CLOCKSETUP_E3F8, 0, ADDR(loc.buf));
            g_saved_clock_setup = g_clock_setup;
        }
        if (!STR_EQ(saved_source_names, source_names)) {
            cne_command(TXT_KEY_SOURCENAME1_E40C, 0, source_names);
            strcpy_(saved_source_names, source_names);
        }
        if (!STR_EQ(0x2f0d, SOURCE_NAME(SRC_AUX))) {
            cne_command(TXT_KEY_SOURCENAME2_E421, 0, SOURCE_NAME(SRC_AUX));
            strcpy_(0x2f0d, SOURCE_NAME(SRC_AUX));
        }
        if (!STR_EQ(0x2f1e, SOURCE_NAME(8))) {
            cne_command(TXT_KEY_SOURCENAME3_E436, 0, SOURCE_NAME(8));
            strcpy_(0x2f1e, SOURCE_NAME(8));
        }
        if (!STR_EQ(0x2f2f, SOURCE_NAME(1))) {
            cne_command(TXT_KEY_SOURCENAME4_E44B, 0, SOURCE_NAME(1));
            strcpy_(0x2f2f, SOURCE_NAME(1));
        }
        if (!STR_EQ(0x2f40, SOURCE_NAME(2))) {
            cne_command(TXT_KEY_SOURCENAME5_E460, 0, SOURCE_NAME(2));
            strcpy_(0x2f40, SOURCE_NAME(2));
        }
        if (!STR_EQ(0x2f51, SOURCE_NAME(3))) {
            cne_command(TXT_KEY_SOURCENAME6_E475, 0, SOURCE_NAME(3));
            strcpy_(0x2f51, SOURCE_NAME(3));
        }
        if (!STR_EQ(0x2f95, SOURCE_NAME(7))) {
            cne_command(TXT_KEY_SOURCENAME10_E48A, 0, SOURCE_NAME(7));
            strcpy_(0x2f95, SOURCE_NAME(7));
        }
        if (!STR_EQ(0x2fa6, SOURCE_NAME(4))) {
            cne_command(TXT_KEY_SOURCENAME11_E4A0, 0, SOURCE_NAME(4));
            strcpy_(0x2fa6, SOURCE_NAME(4));
        }
    }
    if (arg1 == 0) {
        PIN_LOW(RAIL_B13);
        PIN_LOW(RAIL_F1);
        delay(65500u);
        delay(65500u);
        delay(65500u);
        delay(65500u);
        delay(65500u);
        delay(65500u);
        for (i = 0; i <= 9; i++) {
            delay(60000u);
        }
        if (g_factory_reset_item != 2) {
            oled_draw_ascii(7, TXT_GOODBYE, 0x28, 0, 0, 1);
            oled_clear();
        }
        if (g_factory_reset_item != 2) {
            oled_off();
        }
        touch_write(0x56, 0xbb, 0);
        touch_write(0x56, 0xbb, 0x80);
        delay(60000u);
        PIN_LOW(AMP_ENABLE);
        delay(65000u);
        delay(65000u);
        PIN_LOW(AMP_RESET);
        delay(65000u);
        delay(65000u);
        PIN_LOW(OLED_RESET);
        PIN_LOW(RAIL_F1);
        PIN_LOW(RAIL_E0);
        PIN_LOW(RAIL_E4);
        PIN_LOW(MODULE_RESET);
        PIN_LOW(RAIL_E2);
        PIN_HIGH(RAIL_B13);
        PIN_HIGH(USB_TO_HOST);
        PIN_LOW(RAIL_B11);
        PIN_LOW(OLED_POWER);
        PIN_LOW(AMP_ENABLE);
        BIT_CLR(LATB, 14);
        BIT_SET(TRISB, 14);
        BIT_CLR(SPI1STAT, 15);
    }
}

/* 0x018680 -- Standby betreten oder verlassen */
void standby_control(uint8_t arg0)
{
    if (arg0 != 0) {
        delay(60000u);
        PIN_LOW(AMP_ENABLE);
        delay(65000u);
        delay(65000u);
        PIN_LOW(AMP_RESET);
        delay(65000u);
        delay(65000u);
        g16_37fc = 0;
        g8_384e = 0;
        ui_refresh(0x64, 1);
        g16_3860 = playback_state();
        g16_385e = g_amp_mute_flag;
        uart1_put_hex(TXT_NOW_STATUS_IS, g16_3860);
        uart1_puts(TXT_ENTER_STANDBY_MODE);
        g16_385a = 0;
        if (SOURCE_IS_NETWORK()) {
            reg_write(REG_DRC, DRC_STOP, 0);
        } else {
            playback_control(1);
        }
        if (g_factory_reset_item != 2) {
            oled_clear();
        }
        if (g_factory_reset_item != 2) {
            oled_clear();
        }
        if (g_source != SRC_AIRPLAY && g_source != 7) {
            return;
        }
        g_prev_source = g_source;
        g_redraw_home = 1;
        g_source = SRC_IPOD;
        source_changed();
        g16_385c = 200;
    } else {
        amp_init();
        volume_set(g_volume);
        amp_write(AMP1, 2, 0);
        amp_write(AMP2, 2, 0);
        if ((g_source == SRC_AIRPLAY || g_source == 7) && g8_3856 != 1) {
            g_prev_source = g_source;
            g_redraw_home = 1;
            g_source = SRC_IPOD;
            source_changed();
        }
        if (g8_3ab3 != 0) {
            g8_3854 = 1;
            g_menu_exit = 1;
        }
        g8_384e = 1;
        ui_refresh(0x64, 1);
        uart1_puts(TXT_EXIT_STANDBY_MODE);
        if (g_ui_page == PAGE_HOME) {
            g_redraw_home = 1;
        }
        oled_draw_ascii(6, TXT_COCOON, 0x28, 4, 1, 0);
        delay(60000u);
        delay(60000u);
        delay(60000u);
        delay(60000u);
        oled_draw_ascii(6, TXT_COCOON, 0x28, 4, 0, 0);
        oled_contrast(g_contrast);
        if (g_net_link_b == 0 && g_net_link_a == 0 && g8_093b == 0) {
            draw_icon8(8, 0xd546u, 0, 0);
        } else {
            draw_wifi_strength();
        }
        if (g_dsp_input != 0) {
            draw_icon8(4, 0x2232, 0x0b, 0);
        }
        if (g16_385a == 0 && g_source != SRC_IPOD) {
            playback_control(0);
            uart1_puts(TXT_RESUME_PLAYBACK);
        }
        g16_3860 = 0xffffu;
        g16_385e = 0xffffu;
        if (g_auto_standby == 1) {
            g_standby_countdown = 0x57e40ul;
        } else if (g_auto_standby == 0) {
            g_standby_countdown = 0xfffffffful;
        }
        if ((g_net_link_a == 1 || g_net_link_b == 1) && g8_3856 != 1) {
            g16_3848 = 600;
            g16_384a = 0;
        }
        if (g_amp_mute_flag == 1) {
            amp_unmute();
        }
        if (g_saved_start_volume != 100 && (int8_t)g_saved_start_volume <= 99) {
            g_volume = g_saved_start_volume;
            volume_set(g_volume);
        }
    }
}

/* 0x0188ec */
void radio_autoplay(void)
{
    if (g16_382a == 0 && g_cne_step > 29 && g16_3834 != 0) {
        uart1_puts(TXT_IRADIO_AUTOPLAY);
        g16_382a = 0xffffu;
        if (!SOURCE_IS_NETWORK()) {
            return;
        }
        g_stream_running = 0;
        set_status_led(0);
        reg_write(REG_DRC, 0xba, 0);
        reg_write(0x30, 0x33, 0x31);
        delay(60000u);
        delay(60000u);
        delay(60000u);
        delay(60000u);
        delay(60000u);
        delay(60000u);
        if (g_dsp_absent == 0 && g8_0a79 == 0) {
            server_connect();
        }
    }
}

/* 0x018988 */
void external_control_poll(void)
{
    if (g8_36de == 1) {
        g8_36de = 2;
        if ((g_source == SRC_AIRPLAY || (g_source == SRC_IPOD && g_ipod_docked == 1)) && g_ui_page != PAGE_STANDBY) {
            uart1_puts(TXT_EXTERNAL_CONTROL_IS_NOT_ALLOWED);
            module_command(1, 1);
        } else {
            module_command(1, 2);
        }
    } else if (g8_36de == 3) {
        if ((g_source != SRC_AIRPLAY && g_source != SRC_IPOD) || g_ui_page == PAGE_STANDBY) {
            if (g_ui_page == PAGE_STANDBY) {
                g8_3856 = 1;
                g_ui_page = g8_3ab3;
                g16_37fc = 0;
                g_sleep_countdown = 0xfffffffful;
                standby_control(0);
                g8_3856 = 0;
            }
            g_prev_source = g_source;
            if (g_source != 7) {
                g_redraw_home = 1;
                g_source = 7;
                source_changed();
            }
        }
        g8_36de = 4;
        g_source = 7;
        module_command(1, 4);
    }
    if (g16_36dc == 1) {
        g16_36dc = 2;
        module_command(3, 2);
    } else if (g16_36dc == 3) {
        if (g_ui_page == PAGE_STANDBY) {
            g8_3856 = 1;
            g_ui_page = g8_3ab3;
            g16_37fc = 0;
            g_sleep_countdown = 0xfffffffful;
            standby_control(0);
            g8_3856 = 0;
        }
        g_prev_source = g_source;
        if (g_source != SRC_AIRPLAY) {
            if (g_source == SRC_IPOD) {
                uart1_puts(TXT_STOP_IPOD);
                module_command(4, 5);
                g16_36fc = 0xffffu;
            } else if (g_source == 7) {
                uart1_puts(TXT_STOP_DLNA);
                reg_write(REG_DRC, DRC_STOP, 0);
                delay(65000u);
                delay(65000u);
                delay(65000u);
                delay(65000u);
            }
            g_redraw_home = 1;
            g_source = SRC_AIRPLAY;
            source_changed();
            delay(65000u);
            delay(65000u);
        }
        g16_36dc = 4;
        g16_370c = 1;
        g_source = SRC_AIRPLAY;
        if (g8_3a57 == 1) {
            set_device_on();
            g16_3cd6 = 0;
            g16_3cd8 = 0;
        }
        module_command(3, 4);
    }
    if (g16_36fc == 1) {
        if (g_source != SRC_IPOD && g_source != 81 && g_source != SRC_AUX && g_source != 1 && g_source != 2 &&
            g_source != 3 && g_source != 8 && g_source != 7 && g_source != 4) {
            goto L_018c04;
        }
        if (g_ipod_docked == 1) {
            uart1_puts(TXT_EXTERNAL_CONTROL_IS_ALLOWED);
            g_prev_source = g_source;
            if (g_source != SRC_IPOD) {
                g16_36fc = 99;
                g16_3ab6 = 200;
                g_redraw_home = 1;
                g_source = SRC_IPOD;
                source_changed();
            } else {
                g16_36fc = 99;
                if ((int16_t)g16_3ab6 < 0) {
                    g16_3ab6 = 0;
                }
            }
            g16_3a68 = 1;
            if (g_ui_page == PAGE_STANDBY) {
                g8_3856 = 1;
                g_ui_page = g8_3ab3;
                g16_37fc = 0;
                g_sleep_countdown = 0xfffffffful;
                standby_control(0);
                g8_3856 = 0;
            }
        } else {
L_018c04: ;
            g16_36fc = 98;
            g16_3ab6 = 0xffffu;
            uart1_puts(TXT_EXTERNAL_CONTROL_IS_NOT_ALLOWED);
            module_command(4, 1);
        }
    }
    if (g16_36fc == 99 && g16_3ab6 == 0) {
        g16_3ab6 = 0xffffu;
        g16_36fc = 2;
        module_command(4, 2);
    } else if (g16_36fc == 3) {
        g16_36fc = 4;
        if (g8_372b == 1) {
            g_source = 81;
        } else if (g_source == SRC_AIRPLAY) {
            module_command(4, 5);
            g16_36fc = 0xffffu;
        } else {
            module_command(4, 4);
            uart1_puts(TXT_TRIGGEREXTERNALMODE);
        }
    }
}

/* 0x018c7c -- Hauptprogramm */
void stock_main(void)
{
    uint16_t v4, v6, v8, v10, v12;

    pps_init();
    pps_lock();
    touch_pin_init();
    timers_init();
    ir_touch_int_init();
    uart1_init();
    uart2_init();
    v12 = bootflag_read();
    uart1_put_hex(TXT_BC, v12);
    if (v12 != 0) {
        bootflag_write(2);
        uart1_puts(TXT_RESET_MCU);
        delay(60000u);
        mcu_reset();
    }
    uart1_puts(TXT_MCU_BOOT);
    BIT_CLR(TRISB, 13);
    BIT_CLR(TRISE, 6);
    PIN_HIGH(RAIL_B13);
    PIN_HIGH(USB_TO_HOST);
    BIT_CLR(TRISF, 2);
    PIN_HIGH(EXTFLASH_CS);
    OSCTUN = 0;
L_01a14c: ;
    while (g_unit_on == 1) {
        LOOP_PAUSE(106);
        if (g_cne_step <= 28) {
            g16_382a = 400;
        }
        if (g_ui_page == PAGE_STANDBY) {
            if (g_auto_standby == 0 && g_screen_timer == 0) {
                g_screen_timer = rtc_read_clock();
                oled_show_clock(0);
            }
        } else if (g16_37f4 == 0 && g16_37f6 == 0 && g16_36f6 == 0 && g_display_text_shown != 0) {
            if (g_play_state == 1) {
                v10 = 0;
                if (SOURCE_IS_NETWORK() && g_net_muted == 1) {
                    v10 = 1;
                }
                if (g_source == 4 && (int16_t)g16_380e > 0) {
                    if (g_scroll_timer > 0xc8ul) {
                        draw_text_centered(SOURCE_NAME(4), 0, 0, 0);
                    }
                } else if (40 + (g16_20ce + g16_20d0) > 128) {
                    if (g_scroll_timer > 0xc8ul) {
                        if (g_screen_timer == 0 && g8_37e7 == 1) {
                            oled_show_clock(0);
                            g8_3812 = 1;
                        } else if (v10 == 0) {
                            draw_text_pair_scroll(wstrlen(0x1bd2), 0x1bd2, wstrlen(0x1dd0), 0x1dd0, 0, 0, g_scroll_pos);
                        } else {
                            draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                        }
                        g_scroll_pos++;
                        g_scroll_timer = 0ul;
                    }
                    if (g16_20ce + g16_20d0 + 30 < g_scroll_pos) {
                        g_scroll_pos = 0;
                        g8_37e7 = 1;
                    }
                } else if (g_scroll_timer > 0xc8ul) {
                    if (g_screen_timer == 0) {
                        oled_show_clock(0);
                        g8_3812 = 1;
                    } else if (v10 == 0) {
                        draw_text_pair_scroll(wstrlen(0x1bd2), 0x1bd2, wstrlen(0x1dd0), 0x1dd0, 0, 0, 0);
                    } else {
                        draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                    }
                    g_scroll_timer = 0ul;
                }
                g_scroll_timer++;
            } else if (g_play_state == 2) {
                if (g_scroll_timer > 0xc8ul) {
                    if (g_screen_timer == 0) {
                        oled_show_clock(0);
                        g8_3812 = 1;
                    } else if (g_source == SRC_AIRPLAY && g16_36f6 == 0) {
                        oled_draw_centered(SOURCE_NAME(g_source));
                    } else if (g_source == 7) {
                        oled_draw_centered(SOURCE_NAME(g_source));
                    } else if (g_source == 4) {
                        draw_text_centered(SOURCE_NAME(4), 0, 0, 0);
                    } else if (g_source == SRC_IPOD) {
                        draw_text_centered(source_names, 0, 0, 0);
                    }
                    g_scroll_timer = 0ul;
                }
                g_scroll_timer++;
            } else if (g_play_state == 0) {
                if (g_scroll_timer > 0xc8ul) {
                    if (g_screen_timer == 0) {
                        oled_show_clock(0);
                        g8_3812 = 1;
                    } else {
                        draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                    }
                    g_scroll_timer = 0ul;
                }
                g_scroll_timer++;
            }
        } else if (g_cne_step <= 28 && g8_0a68 != 1) {
            if (g_anim_timer == 0) {
                g_anim_timer = 200;
                draw_progress_dots(g_anim_frame % 6 + 1);
                g_anim_frame++;
            }
            if (g_start_progress == 0 && g_module_ready == 1) {
                if ((g_tick_flags & 0x80) != 0) {
                    g16_3850++;
                    sprintf_ram(text_buf, TXT_WAIT_FOR_RECEIVING_CNE_VALUES_SEC, g16_3850);
                    uart1_puts(text_buf);
                    g_tick_flags &= ~0x80u;
                }
                if (g16_3850 > 9) {
                    uart1_puts(TXT_CNE_TIMEOUT_RESET_SMSC_MODULE);
                    reg_write(0x28, 0x24, 0x20);
                    if (g_ui_page != PAGE_NETLINK) {
                        link_wait_module_boot();
                        g_cne_step = 0;
                    }
                    g16_3850 = 0;
                }
            }
        } else if (g_cne_step == 29 || g8_0a68 == 1) {
            g_cne_step = 29;
            draw_icon8(0x14, 0x2296, 0x32, 0);
            g_anim_frame = 0;
            g16_3850 = 0;
        } else {
            if (g_source != SRC_AIRPLAY && g_source != 7) {
                goto L_01914a;
            }
            if (g_screen_timer == 0) {
                g8_3812 = 1;
                g_screen_timer = rtc_read_clock();
                oled_show_clock(0);
            } else if (g_play_state == 2 && g8_3812 == 0) {
                if (g_scroll_timer > 0xc8ul) {
                    if (g_source == SRC_AIRPLAY && g16_37f4 == 0 && g16_36f6 == 0) {
                        oled_draw_centered(SOURCE_NAME(g_source));
                    }
                    if (g_source == 7 && g16_37f6 == 0 && g16_36f6 == 0) {
                        oled_draw_centered(SOURCE_NAME(g_source));
                    }
                    g_scroll_timer = 0ul;
                }
                g_scroll_timer++;
                goto L_0197e6;
L_01914a: ;
                if (g_source == SRC_IPOD && g_display_text_shown == 0) {
                    v8 = 0;
                    if (g16_3810 == 0) {
                        if (g_ipod_docked == 2) {
                            v8 = 128 - oled_text_width(WTXT_NOT_SUPPORTED + g_language * 36u) >> 1;
                            if (oled_text_width(WTXT_NOT_SUPPORTED + g_language * 36u) > 128) {
                                v8 = 0;
                            }
                            oled_draw_text(wstrlen(WTXT_NOT_SUPPORTED + g_language * 36u),
                                           WTXT_NOT_SUPPORTED + g_language * 36u, v8, 0, 0, 0);
                        } else if (g_ipod_docked == 0) {
                            draw_text_centered(source_names, 0, 0, 0);
                        } else if (g_ipod_docked == 1) {
                            draw_text_centered(source_names, 0, 0, 0);
                        }
                        g16_3810 = 0xffffu;
                        g_screen_timer = 4000;
                    } else if (g_screen_timer == 0) {
                        g8_3812 = 1;
                        g_screen_timer = rtc_read_clock();
                        oled_show_clock(0);
                    }
                } else if (g_source == 4 && g_display_text_shown == 0) {
                    v6 = 0;
                    if (g16_380e == 0 && g_screen_timer != 0 && g8_3812 == 0 && g16_36f6 == 0) {
                        if (g8_0a75 == 1 && g_ipod_docked == 2) {
                            v6 = 128 - oled_text_width(WTXT_NOT_SUPPORTED + g_language * 36u) >> 1;
                            if (oled_text_width(WTXT_NOT_SUPPORTED + g_language * 36u) > 128) {
                                v6 = 0;
                                if ((g_tick_flags & 0x100) != 0) {
                                    g_scroll_pos++;
                                    oled_draw_text(wstrlen(WTXT_NOT_SUPPORTED + g_language * 36u),
                                                   WTXT_NOT_SUPPORTED + g_language * 36u, 0, 0, g_scroll_pos, 0);
                                    if (oled_text_width(WTXT_NOT_SUPPORTED + g_language * 36u) + 15 < g_scroll_pos) {
                                        g_scroll_pos = 0;
                                    }
                                    g_tick_flags &= ~0x100u;
                                }
                            } else {
                                oled_draw_text(wstrlen(WTXT_NOT_SUPPORTED + g_language * 36u),
                                               WTXT_NOT_SUPPORTED + g_language * 36u, v6, 0, 0, 0);
                            }
                        } else if (g8_0a74 == 1 && g_ipod_docked == 2) {
                            v4 = 0;
                            v4 = 128 - oled_text_width(WTXT_EMPTY + g_language * 22u) >> 1;
                            if (oled_text_width(WTXT_EMPTY + g_language * 22u) > 128) {
                                v4 = 0;
                            }
                            oled_draw_text(wstrlen(WTXT_EMPTY + g_language * 22u), WTXT_EMPTY + g_language * 22u,
                                           v4, 0, 0, 0);
                        } else if (g_ipod_docked == 0) {
                            draw_text_centered(SOURCE_NAME(4), 0, 0, 0);
                        }
                    } else if (g_screen_timer == 0) {
                        g8_3812 = 1;
                        g_screen_timer = rtc_read_clock();
                        oled_show_clock(0);
                    }
                } else if (g_source == SRC_AUX) {
                    if (g_screen_timer == 0) {
                        g8_3812 = 1;
                        g_screen_timer = rtc_read_clock();
                        oled_show_clock(0);
                    } else if (g16_36f6 == 0 && g8_3812 == 0) {
                        if (g_scroll_timer > 0xc8ul) {
                            if (g_aux_muted == 0) {
                                if (g8_3c6c == 1) {
                                    g_text_x = oled_text_width_ram(TXT_H_AUX);
                                    g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
                                    oled_draw_text_ram(5, TXT_H_AUX, g_text_x, 0, 0, 0);
                                } else {
                                    draw_text_centered(SOURCE_NAME(SRC_AUX), 0, 0, 0);
                                }
                            } else if (g_aux_muted == 1) {
                                draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                            }
                            g_scroll_timer = 0ul;
                        }
                        g_scroll_timer++;
                    }
                } else if (SOURCE_IS_NETWORK() && g_ui_page != PAGE_STANDBY) {
                    if (g_screen_timer == 0) {
                        g8_3812 = 1;
                        g_screen_timer = rtc_read_clock();
                        oled_show_clock(0);
                    } else if (g_net_link_b == 0 && g_net_link_a == 0 && g8_3812 == 0 && g_connection_lost == 1 &&
                               g16_36f6 == 0) {
                        if (oled_text_width(WTXT_NO_NETWORK_CONNECTION + g_language * 56u) > 128) {
                            if ((g_tick_flags & 0x100) != 0) {
                                g_scroll_pos++;
                                oled_draw_text(wstrlen(WTXT_NO_NETWORK_CONNECTION + g_language * 56u),
                                               WTXT_NO_NETWORK_CONNECTION + g_language * 56u, 0, 0, g_scroll_pos, 0);
                                if (oled_text_width(WTXT_NO_NETWORK_CONNECTION + g_language * 56u) + 15 < g_scroll_pos) {
                                    g_scroll_pos = 0;
                                }
                                g_tick_flags &= ~0x100u;
                            }
                        } else {
                            oled_draw_text(wstrlen(WTXT_NO_NETWORK_CONNECTION + g_language * 56u),
                                           WTXT_NO_NETWORK_CONNECTION + g_language * 56u, 0, 0, 0, 0);
                        }
                    } else if (g8_3812 == 0 && g_connection_lost == 1 && g16_36f6 == 0) {
                        if (oled_text_width(WTXT_CONNECTION_DOWN + g_language * 48u) > 128) {
                            if ((g_tick_flags & 0x100) != 0) {
                                g_scroll_pos++;
                                oled_draw_text(wstrlen(WTXT_CONNECTION_DOWN + g_language * 48u),
                                               WTXT_CONNECTION_DOWN + g_language * 48u, 0, 0, g_scroll_pos, 0);
                                if (oled_text_width(WTXT_CONNECTION_DOWN + g_language * 48u) + 15 < g_scroll_pos) {
                                    g_scroll_pos = 0;
                                }
                                g_tick_flags &= ~0x100u;
                            }
                        } else {
                            oled_draw_text(wstrlen(WTXT_CONNECTION_DOWN + g_language * 48u),
                                           WTXT_CONNECTION_DOWN + g_language * 48u, 0, 0, 0, 0);
                        }
                    } else if (g8_3812 != 1 && g16_36f6 == 0 && g_connection_lost == 0) {
                        if (g_scroll_timer > 0xc8ul) {
                            if (g_net_muted == 1) {
                                draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                            } else if (g_net_muted == 0) {
                                draw_text_centered(SOURCE_NAME(g_source), 0, 0, 0);
                            }
                            g_scroll_timer = 0ul;
                        }
                        g_scroll_timer++;
                    }
                }
            }
        }
L_0197e6: ;
        if (SOURCE_IS_NETWORK() && g_ui_page != PAGE_STANDBY) {
            if (g_buffering == 1) {
                if (g_anim_timer == 0) {
                    g_anim_timer = 200;
                    draw_progress_dots(g_anim_frame % 6 + 1);
                    g_anim_frame++;
                }
                if (g_anim_frame > 40) {
                    uart1_puts(TXT_CONNECTION_DOWN_E60B);
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                    g_anim_frame = 0;
                    g_connection_lost = 1;
                    g_display_text_shown = 0;
                    g_screen_timer = 4000;
                    g_buffering = 0;
                    g8_3812 = 0;
                    if (g_play_state == 1) {
                        reg_write(REG_DRC, DRC_STOP, 0);
                    }
                }
            } else {
                g_anim_frame = 0;
            }
        }
        if ((((uint16_t)(uint8_t)(PORTB >> 8) >> 4) & 1) != g_dsp_input) {
            g16_371a++;
            if (g16_371a > 1000) {
                if (((PORTB >> 8) & 0x10) != 0) {
                    g_dsp_input = 1;
                    dsp_source(g_dsp_input);
                    draw_icon8(4, 0x2232, 0x0b, 0);
                    uart1_puts(TXT_LOUDNESS_ON_E61F);
                    if (g8_36ba == 1 && g8_36bf == 1) {
                        g_ctl_reply0 = 8;
                        g_ctl_reply1 = 2;
                        g_ctl_reply2 = 7;
                        reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    }
                } else {
                    g_dsp_input = 0;
                    dsp_source(g_dsp_input);
                    draw_icon8(4, 0x2236, 0x0b, 0);
                    uart1_puts(TXT_LOUDNESS_OFF_E630);
                    if (g8_36ba == 1 && g8_36bf == 1) {
                        g_ctl_reply0 = 8;
                        g_ctl_reply1 = 2;
                        g_ctl_reply2 = 7;
                        reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    }
                }
                g16_371a = 0;
            }
        }
        if (g16_37ea == 0) {
            g16_37ea = rtc_read_clock();
        }
        g16_371c++;
        if (g16_371c > 60) {
            g16_371c = 0;
        }
        if (g8_36d5 != (uint16_t)g_volume) {
            g8_36d5 = g_volume;
            g8_36f8 = 1;
        }
        if (g8_36f8 != 0 && g16_371c > 50) {
            if (g_cne_step > 29) {
                oled_show_volume();
                g16_36f6 = 1000;
                g_screen_timer = 5000;
                g8_3812 = 0;
            }
            g8_36f8 = 0;
        }
        if (g_redraw_home != 0 && g_cne_step > 29) {
            draw_source_name();
            g16_3810 = 0x3e80;
            g_redraw_home = 0;
        }
        if ((g_link_flags & 2) != 0) {
            g_link_flags &= ~2u;
            g_link_flags &= ~4u;
            g_link_flags &= ~8u;
            g_link_flags &= ~0x100u;
            g_key_flags &= ~0x40u;
            block_read_req(0x25);
        }
        if ((g_link_flags & 4) != 0) {
            if ((g_key_flags & 0x40) == 0) {
                g_key_flags &= ~0x10u;
                g_key_flags &= ~1u;
                g_key_flags &= ~2u;
                g_link_flags &= ~1u;
                g_last_key = 0;
                g_key_flags |= 0x40;
            }
            if (g_module_ready == 1) {
                if (g8_381c == 2) {
                    menu_version();
                } else if (g8_381c == 3) {
                    menu_protection();
                } else if (g8_381c == 1) {
                    menu_factory_reset_confirm();
                } else if (g8_381c == 4) {
                    menu_dpms_mode();
                } else if (g8_381c == 5) {
                    menu_develop_mode();
                }
            }
            if (g16_36b6 == 1 && g16_36c2 == 0) {
                get_text_buffer_a();
                g16_36c2 = 1;
            }
            if (g16_36b8 == 1 && g16_36c4 == 0) {
                get_text_buffer_b();
                g16_36c4 = 1;
            }
            external_control_poll();
            if ((g_key_flags & 4) == 0 && (g_ir_flags & 4) == 0) {
                g16_36ea = 0;
            }
            if ((g_key_flags & 1) != 0 && (g_key_flags & 2) != 0 && (g_link_flags & 1) == 0) {
                if ((g_key_flags & 0x10) == 0) {
                    g_key_flags &= ~1u;
                    if (g_key_hold_count <= 19) {
                        g_last_key = (uint8_t)button_push();
                    }
                } else {
                    g_key_flags &= ~0x10u;
                    g_key_flags &= ~1u;
                    g_key_flags &= ~2u;
                }
            } else if ((g_key_flags & 4) != 0 && (g_link_flags & 1) == 0 && g_key_hold_count > 19) {
                g_key_flags &= ~1u;
                g_last_key = (uint8_t)button_hold();
            }
            if ((g_ir_flags & 2) != 0 && (g_ir_flags & 8) != 0 && (g_link_flags & 1) == 0) {
                g_ir_flags &= ~2u;
                if (g_ir_hold_count <= 19) {
                    g_last_key = (uint8_t)ir_command();
                }
            } else if ((g_ir_flags & 4) != 0 && (g_link_flags & 1) == 0 && g_ir_hold_count > 19) {
                g_last_key = ir_volume_repeat();
            }
            if (g16_3700 == 1 && (g_source == SRC_IPOD || g_source == 4) && (g_ir_flags & 4) == 0 &&
                (g_last_key == IR_NEXT || g_last_key == IR_PREV)) {
                uart1_puts(TXT_EXIT_FF_FR);
                reg_write(REG_DRC, 0xc3, 0);
                g16_3700 = 0;
            }
            console_command();
            if (g_u2_packet_ready == 1 && (g_link_flags & 1) == 0) {
                dsp_update();
                g_u2_packet_ready = 0;
            }
            if ((g_link_flags & 1) != 0) {
                g_link_flags &= ~1u;
            }
            if (g16_3cd6 % 0xea60u == 0 && g16_3cd6 != 0) {
                g16_3cd8++;
                g16_3cd6 = 0;
                sprintf_ram(text_buf, TXT_FIVEMINTIMEOUT, g16_3cd8);
                uart1_puts(text_buf);
                if (g16_3cd8 == 6) {
                    uart1_puts(TXT_SLEEP_MODE);
                    g16_3cd8 = 0;
                    enter_sleep_mode();
                }
            }
            if (g16_3a68 == 0 && g16_3a52 == 0 && g8_3a57 == 0 && g_source == SRC_IPOD) {
                uart1_puts(TXT_IPOD_IS_NOT_PLAYING);
                reg_write(REG_DRC, DRC_PLAY, 0);
                g16_3a68 = 0xffffu;
            }
            if (g16_3704 == 0) {
                uart1_puts(TXT_AUX_IN_DETECT_IS_ZERO);
                reg_write(REG_DRC, DRC_PLAY, 0);
                g16_3704 = 0xffffu;
            }
            if (g16_36da == 1 && g16_36c6 == 1) {
                uart1_puts(TXT_TRIGGER_REAL_JBCONNECT);
                reg_write(REG_DRC, 0x9d, 0);
                g16_36da = 0;
                g16_3ab4 = 1;
                led_set_noop(8, 0, 1, 0, 0, 0, 1, 0);
            }
            if (g_cne_step <= 28 && g_start_progress <= 98) {
                buffer_service();
            }
        }
        link_req_poll();
        if (g16_385c == 0) {
            if (g_play_state == 1 && g_ui_page == PAGE_STANDBY && g_source == 7) {
                reg_write(REG_DRC, DRC_STOP, 0);
                uart1_puts(TXT_DLNA_STOP);
            }
            g16_385c = 0xffffu;
        }
        if (g_sleep_countdown == 0ul && g_ui_page != PAGE_STANDBY) {
            g8_3ab3 = g_ui_page;
            ui_set_page(PAGE_STANDBY);
            standby_control(1);
            g_sleep_countdown = 0xfffffffful;
        }
        if (g_standby_countdown == 0 && g_ui_page != PAGE_STANDBY) {
            if (((g_source == SRC_AIRPLAY || g_source == 7) && g_stream_running != 0) || (g_source == SRC_IPOD &&
                g_ipod_docked == 1) || (g_source == SRC_AUX && ((PORTB >> 8) & 1) != 0)) {
                g_standby_countdown = 0x57e40ul;
            } else {
                g_standby_countdown = 0xfffffffful;
                if (g_network_control == 0) {
                    system_power_off(1, 0);
                } else {
                    system_power_off(1, 1);
                }
            }
        }
        if (g16_0a6c == 0 && g8_0a6b == 2) {
            oled_off();
            g8_0a6b = 1;
        }
        if (g32_3814 == 0ul) {
            reg_write(REG_NTP, 0x20, time_zone_to_code(g_time_zone));
            reg_write(REG_NTP, 0x22, 0);
            g32_3814 = 0x107ac00ul;
        }
        if (g_ipod_docked == 1 && g_module_ready == 1) {
            PIN_HIGH(RAIL_B13);
            if (g8_381b == 0) {
                g8_381a = 1;
                g8_381b = 1;
                if (g_source != SRC_AIRPLAY || (g_source == SRC_AIRPLAY && g_stream_running == 0)) {
                    g8_381a = 0;
                    if (g_source != SRC_IPOD) {
                        g_prev_source = g_source;
                        g_source = SRC_IPOD;
                        g_redraw_home = 1;
                        source_changed();
                        ui_refresh(0x4f, 1);
                    }
                }
            }
        } else if (g_ipod_docked == 0 && g_module_ready == 1) {
            PIN_LOW(RAIL_B13);
            g8_381a = 0;
            g8_381b = 0;
        }
        if (g_dsp_absent == 1) {
            g_dl_minutes = 5;
            fw_update_start(1);
        }
        if (g8_0a79 == 1) {
            g_dl_minutes = 1;
            menu_wait_progress();
        }
        if (g16_3b5a == 0) {
            g16_3b5a = 0xffffu;
            amp_filter_on();
        }
        radio_autoplay();
        if (g_source == SRC_AUX && ((g8_383d == 1 && ((PORTB >> 8) & 1) == 0) || (g8_383d == 0 &&
            ((PORTB >> 8) & 1) != 0))) {
            ui_refresh(0x49, 1);
        }
        if (g16_382c == 0) {
            g16_382c = 0xffffu;
        }
        if (g16_382e == 0) {
            g16_382e = 0xffffu;
        }
        if (g_power_off_timer == 0) {
            g_power_off_timer = 0xffffu;
            uart1_puts(TXT_FORCE_POWER_OFF);
            system_power_off(1, 0);
        }
        if ((PORTE & 8) == 0 && g8_372a == 1) {
            uart1_puts(TXT_AMP);
            if (g16_3840 == 0) {
                PIN_LOW(AMP_ENABLE);
                g_ui_timeout = 100;
                while (g_ui_timeout > 0) {
                }
                amp_init();
                volume_set(g_volume);
                amp_write(AMP1, 2, 0);
                amp_write(AMP2, 2, 0);
            } else if (g16_3840 != 0) {
                if (g_protect_code1 == 255) {
                    g_protect_code1 = 1;
                    settings_write(0, 0x3e, 0x3824);
                }
                uart1_puts(TXT_AMP_FAIL);
                system_power_off(1, 0);
                PIN_HIGH(RAIL_E0);
                PIN_HIGH(RAIL_E4);
                delay(60000u);
                touch_write(0x56, 0xbb, 0x0f);
                touch_write(0x56, 0xbb, 0x10);
                for (;;) {
                }
            }
            g16_3840 = 100;
        }
        if ((((PORTD >> 8) & 8) == 0 || (PORTB & 0x40) == 0) && g8_372a == 1 && g_module_ready == 1) {
            g16_3842++;
            if ((int16_t)g16_3842 > 1000) {
                PIN_LOW(RAIL_B13);
                PIN_LOW(RAIL_F1);
                if (g_protect_code1 == 255) {
                    g_protect_code1 = 1;
                    settings_write(0, 0x3e, 0x3824);
                }
                uart1_puts(TXT_POWER8_FAIL);
                system_power_off(1, 0);
                PIN_HIGH(RAIL_E0);
                PIN_HIGH(RAIL_E4);
                delay(60000u);
                touch_write(0x56, 0xbb, 0x0f);
                touch_write(0x56, 0xbb, 0x10);
                for (;;) {
                }
            }
        }
        if (((PORTD >> 8) & 8) != 0 && (PORTB & 0x40) != 0) {
            g16_3842 = 0;
        }
        if (g_play_state == 1 && g_amp_zero_detect == 1) {
            amp_zero_detect_on();
        } else if ((g_play_state == 2 || g_play_state == 0) && g_amp_zero_detect == 0) {
            amp_zero_detect_off();
        }
        if ((g_play_state == 1 || (g_source == SRC_AUX && ((PORTB >> 8) & 1) != 0)) &&
            g_standby_countdown != 0xfffffffful) {
            g_standby_countdown = 0x57e40ul;
        }
        if (g32_3848 == 0ul) {
            uart1_puts(TXT_CHECK_FW);
            g_update_available = 0;
            g8_3846 = 1;
            g32_3848 = 0x107ac00ul;
        }
        if (g8_3846 != 0 && g_module_ready == 1) {
            update_check_task();
        }
        if (g8_384c == 1 && g8_384d == 0) {
            g8_384d = 1;
            draw_icon8(8, 0xd566u, 0x14, 0);
        } else if (g8_384c == 0 && g8_384d == 1) {
            g8_384d = 0;
            g8_39c8 = 0;
            g8_39c9 = 0;
            g8_39ca = 0;
            g8_39cb = 0;
            g8_39cc = 0;
            g8_39cd = 0;
            g8_39ce = 0;
            g8_39cf = 0;
            draw_icon8(8, 0x39c8, 0x14, 0);
        }
        if (g8_384f == 1 && g_ui_page != PAGE_WIFI_SHARING) {
            menu_wifi_sharing();
        }
        if (g8_3c6e == 2) {
            g8_3c6e = 0;
            uart1_puts(TXT_RESET_TOUCH_PAD);
            touch_write(0x56, 0xbb, 0x80);
        }
        if (g8_3854 == 1) {
            g_redraw_home = 1;
            g8_3854 = 0;
        }
    }
    if (g_unit_on == 0) {
        if (g8_372a == 0) {
            if ((uint8_t)ir_poll() != 0 || (PORTE & 0x20) == 0 || g16_3834 == 0) {
                g8_372a = 1;
                system_boot();
            }
        } else {
            g_link_flags |= 2;
            g_unit_on = 1;
            g8_36ba = 0;
            g16_36c2 = 0;
            g16_36c4 = 0;
            g16_36c6 = 0;
            g16_36c8 = 0;
            g16_36ca = 0;
            g16_36cc = 0;
            g16_36ce = 0;
            g_module_ready = 0;
        }
    }
    if (g_ipod_docked == 1) {
        PIN_HIGH(RAIL_B13);
        goto L_01a14c;
    }
    if (g_ipod_docked != 0) {
        goto L_01a14c;
    }
    PIN_LOW(RAIL_B13);
    goto L_01a14c;
}

/* 0x01a1c4 -- Hintergrundaufgaben der Menues und Schutzueberwachung */
void system_poll(void)
{
    LOOP_PAUSE(66);
    if (SOURCE_IS_NETWORK()) {
        if (g_buffering == 1) {
            if (g_anim_timer == 0) {
                g_anim_timer = 200;
                draw_progress_dots(g_anim_frame % 6 + 1);
                g_anim_frame++;
            }
            if (g_anim_frame > 40) {
                uart1_puts(TXT_CONNECTION_DOWN_E60B);
                draw_icon8(0x14, 0x2296, 0x32, 0);
                g_anim_frame = 0;
                g_connection_lost = 1;
                g_display_text_shown = 0;
                g_screen_timer = 4000;
                g_buffering = 0;
                g8_3812 = 0;
                if (g_play_state == 1) {
                    reg_write(REG_DRC, DRC_STOP, 0);
                }
            }
        } else {
            g_anim_frame = 0;
        }
    }
    if ((((uint16_t)(uint8_t)(PORTB >> 8) >> 4) & 1) != g_dsp_input) {
        g16_371a++;
        if (g16_371a > 1000) {
            if (((PORTB >> 8) & 0x10) != 0) {
                g_dsp_input = 1;
                dsp_source(g_dsp_input);
                draw_icon8(4, 0x2232, 0x0b, 0);
                uart1_puts(TXT_LOUDNESS_ON_E61F);
                if (g8_36ba == 1 && g8_36bf == 1) {
                    g_ctl_reply0 = 8;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 7;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                }
            } else {
                g_dsp_input = 0;
                dsp_source(g_dsp_input);
                draw_icon8(4, 0x2236, 0x0b, 0);
                uart1_puts(TXT_LOUDNESS_OFF_E630);
                if (g8_36ba == 1 && g8_36bf == 1) {
                    g_ctl_reply0 = 8;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 7;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                }
            }
            g16_371a = 0;
        }
    }
    if ((g_link_flags & 4) != 0) {
        if ((g_key_flags & 0x40) == 0) {
            g_key_flags &= ~0x10u;
            g_key_flags &= ~1u;
            g_key_flags &= ~2u;
            g_link_flags &= ~1u;
            g_last_key = 0;
            g_key_flags |= 0x40;
        }
        external_control_poll();
        if ((g_key_flags & 4) == 0 && (g_ir_flags & 4) == 0) {
            g16_36ea = 0;
        }
        if ((g_key_flags & 1) != 0 && (g_key_flags & 2) != 0 && (g_link_flags & 1) == 0) {
            if ((g_key_flags & 0x10) == 0) {
                g_key_flags &= ~1u;
                if (g_key_hold_count <= 19) {
                    g_last_key = (uint8_t)button_push();
                }
            } else {
                g_key_flags &= ~0x10u;
                g_key_flags &= ~1u;
                g_key_flags &= ~2u;
            }
        } else if ((g_key_flags & 4) != 0 && (g_link_flags & 1) == 0 && g_key_hold_count > 19) {
            g_key_flags &= ~1u;
            g_last_key = (uint8_t)button_hold();
        }
        if ((g_ir_flags & 2) != 0 && (g_ir_flags & 8) != 0 && (g_link_flags & 1) == 0) {
            g_ir_flags &= ~2u;
            if (g_ir_hold_count <= 19) {
                g_last_key = (uint8_t)ir_command();
            }
        } else if ((g_ir_flags & 4) != 0 && (g_link_flags & 1) == 0 && g_ir_hold_count > 19) {
            g_last_key = ir_volume_repeat();
        }
        if (g16_3700 == 1 && (g_source == SRC_IPOD || g_source == 4) && (g_ir_flags & 4) == 0 &&
            (g_last_key == IR_NEXT || g_last_key == IR_PREV)) {
            uart1_puts(TXT_EXIT_FF_FR);
            reg_write(REG_DRC, 0xc3, 0);
            g16_3700 = 0;
        }
        console_command();
        if (g_u2_packet_ready == 1 && (g_link_flags & 1) == 0) {
            dsp_update();
            g_u2_packet_ready = 0;
        }
        if ((g_link_flags & 1) != 0) {
            g_link_flags &= ~1u;
            if (g_last_key != 0) {
                g_key_code = 0;
                if (g_last_key == 157) {
                    uart1_puts(TXT_DO_NETWORK_RESET);
                    reg_write(REG_DRC, 0x9e, 0);
                    g16_36c8 = 0;
                    g16_36c6 = 1;
                    g16_3c2a = 1;
                    led_set_noop(0x28, 0, 1, 1, 0, 0, 0, 0);
                    g16_36e2 = 0;
                } else if (g_last_key == 108) {
                    if (g16_36da == 1) {
                        reg_write(REG_DRC, 0x9f, 0);
                        g16_36da = 0;
                    }
                    cne_write(REG_WPS);
                    g16_36c6 = 0;
                    g16_36c8 = 1;
                    g16_36e0 = 0;
                    g16_36e2 = 0;
                }
            }
        }
        if (g16_3cd6 % 0xea60u == 0 && g16_3cd6 != 0) {
            g16_3cd8++;
            g16_3cd6 = 0;
            sprintf_ram(text_buf, TXT_FIVEMINTIMEOUT, g16_3cd8);
            uart1_puts(text_buf);
            if (g16_3cd8 == 6) {
                uart1_puts(TXT_SLEEP_MODE);
                g16_3cd8 = 0;
                enter_sleep_mode();
            }
        }
        if (g16_3a68 == 0 && g16_3a52 == 0 && g8_3a57 == 0 && g_source == SRC_IPOD) {
            uart1_puts(TXT_IPOD_IS_NOT_PLAYING);
            reg_write(REG_DRC, DRC_PLAY, 0);
            g16_3a68 = 0xffffu;
        }
        if (g16_3704 == 0) {
            uart1_puts(TXT_AUX_IN_DETECT_IS_ZERO);
            reg_write(REG_DRC, DRC_PLAY, 0);
            g16_3704 = 0xffffu;
        }
        if (g16_36da == 1 && g16_36c6 == 1) {
            uart1_puts(TXT_TRIGGER_REAL_JBCONNECT);
            reg_write(REG_DRC, 0x9d, 0);
            g16_36da = 0;
            g16_3ab4 = 1;
            led_set_noop(8, 0, 1, 0, 0, 0, 1, 0);
        }
    }
    link_req_poll();
    if (g16_385c == 0) {
        if (g_play_state == 1 && g_ui_page == PAGE_STANDBY && g_source == 7) {
            reg_write(REG_DRC, DRC_STOP, 0);
        }
        g16_385c = 0xffffu;
    }
    if (g_sleep_countdown == 0ul && g_ui_page != PAGE_STANDBY) {
        g8_3ab3 = g_ui_page;
        ui_set_page(PAGE_STANDBY);
        standby_control(1);
        g_sleep_countdown = 0xfffffffful;
    }
    if (g_standby_countdown == 0 && g_ui_page != PAGE_STANDBY) {
        g_standby_countdown = 0xfffffffful;
        system_power_off(1, 0);
    }
    if (g16_0a6c == 0 && g8_0a6b == 2) {
        oled_off();
        g8_0a6b = 1;
    }
    if (g32_3814 == 0ul) {
        reg_write(REG_NTP, 0x20, time_zone_to_code(g_time_zone));
        reg_write(REG_NTP, 0x22, 0);
        g32_3814 = 0x107ac00ul;
    }
    if (g_ipod_docked == 1 && g_module_ready == 1) {
        PIN_HIGH(RAIL_B13);
        if (g8_381b == 0) {
            g8_381a = 1;
            g8_381b = 1;
            if (g_source != SRC_AIRPLAY || (g_source == SRC_AIRPLAY && g_stream_running == 0)) {
                g8_381a = 0;
                g16_3810 = 0x3e80;
                g_prev_source = g_source;
                g_source = SRC_IPOD;
                g_redraw_home = 1;
                source_changed();
                ui_refresh(0x4f, 1);
            }
        }
    } else if (g_ipod_docked == 0) {
        PIN_LOW(RAIL_B13);
        g8_381a = 0;
        g8_381b = 0;
    }
    if (g16_3b5a == 0) {
        g16_3b5a = 0xffffu;
        amp_filter_on();
    }
    radio_autoplay();
    if (g_source == SRC_AUX && ((g8_383d == 1 && ((PORTB >> 8) & 1) == 0) || (g8_383d == 0 &&
        ((PORTB >> 8) & 1) != 0))) {
        ui_refresh(0x49, 1);
    }
    if (g16_382c == 0) {
        g16_382c = 0xffffu;
        if (g_source == 4) {
            usb_autoplay_start();
        }
    }
    if (g16_382e == 0) {
        g16_382e = 0xffffu;
    }
    if (g_power_off_timer == 0) {
        g_power_off_timer = 0xffffu;
        uart1_puts(TXT_FORCE_POWER_OFF);
        system_power_off(1, 0);
    }
    if ((PORTE & 8) == 0 && g8_372a == 1) {
        uart1_puts(TXT_AMP);
        if (g16_3840 == 0) {
            PIN_LOW(AMP_ENABLE);
            g_ui_timeout = 100;
            while (g_ui_timeout > 0) {
            }
            amp_init();
            volume_set(g_volume);
            amp_write(AMP1, 2, 0);
            amp_write(AMP2, 2, 0);
        } else if (g16_3840 != 0) {
            if (g_protect_code1 == 255) {
                g_protect_code1 = 1;
                settings_write(0, 0x3e, 0x3824);
            }
            uart1_puts(TXT_AMP_FAIL_E761);
            system_power_off(1, 0);
            PIN_HIGH(RAIL_E0);
            PIN_HIGH(RAIL_E4);
            delay(60000u);
            touch_write(0x56, 0xbb, 0x0f);
            touch_write(0x56, 0xbb, 0x10);
            for (;;) {
            }
        }
        g16_3840 = 100;
    }
    if ((((PORTD >> 8) & 8) == 0 || (PORTB & 0x40) == 0) && g8_372a == 1) {
        g16_3842++;
        if ((int16_t)g16_3842 > 1000) {
            PIN_LOW(RAIL_B13);
            PIN_LOW(RAIL_F1);
            if (g_protect_code1 == 255) {
                g_protect_code1 = 1;
                settings_write(0, 0x3e, 0x3824);
            }
            uart1_puts(TXT_POWER9_FAIL);
            system_power_off(1, 0);
            PIN_HIGH(RAIL_E0);
            PIN_HIGH(RAIL_E4);
            delay(60000u);
            touch_write(0x56, 0xbb, 0x0f);
            touch_write(0x56, 0xbb, 0x10);
            for (;;) {
            }
        }
    }
    if (((PORTD >> 8) & 8) != 0 && (PORTB & 0x40) != 0) {
        g16_3842 = 0;
    }
    if (g_play_state == 1 && g_amp_zero_detect == 1) {
        amp_zero_detect_on();
    } else if ((g_play_state == 2 || g_play_state == 0) && g_amp_zero_detect == 0) {
        amp_zero_detect_off();
    }
    if ((g_play_state == 1 || (g_source == SRC_AUX && ((PORTB >> 8) & 1) != 0)) &&
        g_standby_countdown != 0xfffffffful) {
        g_standby_countdown = 0x57e40ul;
    }
    if (g8_3c6e == 2) {
        g8_3c6e = 0;
        uart1_puts(TXT_RESET_TOUCH_PAD);
        touch_write(0x56, 0xbb, 0x80);
    }
    if (g8_3854 == 1 && g_ui_page != PAGE_HOME) {
        if (g_menu_exit == 0) {
            g_menu_exit = 1;
        }
    } else if (g8_3854 == 1) {
        g8_3854 = 0;
    }
    if (g16_3c76 == 0) {
        uart1_puts(TXT_UART2_DATA_TIMEOUT_2_SEC);
        g16_3c76 = 0xffffu;
        g_u2_packet_ready = 1;
        g8_3c74 = 1;
    }
}
