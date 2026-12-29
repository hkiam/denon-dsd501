/*
 * buttons.c -- Touchfeld und Tasten.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x021bd8 */
void draw_message_ok(uint16_t arg0)
{
    if (g8_389f == 0) {
        oled_draw_text(wstrlen(0x1768), 0x1768, 0, 0, arg0, 0);
    } else if (g8_389f == 1) {
        oled_draw_text_ram(3, TXT_OK, 0x1e, 0, 0, 0);
        draw_icon16(0x0e, 0x2256, 0x30, 0, 0x30);
        draw_icon16(0x0e, 0x2276, 0x3e, 0, 0x3e);
    }
}

/* 0x021c28 */
void oled_draw_centered(uint16_t text)
{
    uint16_t v2;

    v2 = oled_text_width_ram(text);
    v2 = 128 - v2 >> 1;
    oled_draw_text_ram(strlen_(text), text, v2, 0, 0, 0);
}

/* 0x021c56 */
void touch_pin_init(void)
{
    BIT_SET(TRISE, 5);
}

/* 0x021c5e -- Touch-Controller 0x56 auslesen (INT1) */
void touch_poll(void)
{
    if (g_touch_irq == 1) {
        if (g_i2c1_busy == 0 && g8_3c6c == 0) {
            touch_read(0x56, 2);
            sprintf_ram(text_buf, TXT_TPAD_0X, g_touch_keys);
            uart1_puts(text_buf);
            if (g_touch_keys != 0) {
                g_buttons = g_touch_keys | g_buttons;
                if (g8_3c6d == 8 && g_touch_keys > 8) {
                    g8_3c6e = 1;
                } else if (g8_3c6d == 4 && g_touch_keys > 4) {
                    g8_3c6e = 1;
                } else if (g_touch_keys <= 2 && g8_3c6e == 1) {
                    g8_3c6e = 2;
                }
            } else {
                g_buttons = 0;
                if ((g8_3c6d == 4 && g_volume == 99) || (g8_3c6d == 8 && g_volume == 0)) {
                    g8_3c6e = 1;
                }
                if (g8_3c6e == 1) {
                    g8_3c6e = 2;
                }
            }
            g_touch_irq = 0;
        }
        g8_3c6d = 0;
    }
    if ((PORTE & 0x20) != 0) {
        g_buttons &= 0xef;
    } else {
        g_buttons |= 0x10;
    }
    if (g8_3c65 != 0) {
        g_buttons |= 0x20;
    } else {
        g_buttons &= 0xdf;
    }
    if (g8_3c66 != 0) {
        g_buttons |= 0x40;
    } else {
        g_buttons &= 0xbf;
    }
    if (g_key_previous == g_buttons) {
        g_key_debounce++;
        if (g_key_debounce <= 4) {
            return;
        }
        g_key_debounce = 0;
        g_key_stable &= g_buttons;
        if (g_buttons == 0) {
            g_key_flags &= ~4u;
            g16_3c60 = 0;
            g16_3c92 = 0;
            if ((g_key_flags & 1) == 0) {
                return;
            }
            g_key_flags |= 2;
        } else if (g_key_stable != g_buttons) {
            g_key_stable = g_buttons;
            g_key_flags &= ~4u;
            g_key_flags &= ~2u;
            g_key_flags |= 1;
            g_key_hold_count = 0;
        } else {
            g_key_flags |= 4;
            g_key_code = g_key_stable;
            g_key_hold_count++;
        }
    } else {
        g_key_previous = g_buttons;
        g8_3c63 = 0;
        g16_3c68 = 0;
        g8_3c64 = 0;
        g_key_debounce = 0;
    }
}

/* 0x021e2a */
void menu_key_hold(uint8_t reset)
{
    g8_3c64++;
    sprintf_ram(text_buf, TXT_LSCOUNTER, g8_3c64);
    uart1_puts(text_buf);
    if (g8_3c64 == 4) {
        if (reset != 0) {
            g8_3c64 = 0;
        }
        uart1_puts(TXT_MENU);
        if (g_ui_page == PAGE_HOME && g_cne_step > 29) {
            menu_main();
        } else if (g_ui_page != PAGE_HOME) {
            g8_3854 = 1;
            g_menu_exit = 1;
        }
    }
}

/* 0x021e98 */
void source_next(void)
{
    if (g_ui_page == PAGE_HOME) {
        g_prev_source = g_source;
        if (g_source == 8) {
            g_source = 1;
        } else {
            g_source++;
        }
        if (g_source == 4) {
            g_source++;
        }
        if (((PORTB >> 8) & 1) == 0 && g_source == SRC_AUX) {
            g_source++;
        }
        if (g_source > SRC_AUX) {
            g_source = SRC_IPOD;
        }
        uart1_puts(SOURCE_NAME(g_source));
        uart1_puts(0xf774u);
        g_redraw_home = 1;
        g16_3a52 = 1;
        if (g_source == SRC_IPOD) {
            g16_3810 = 0x3e80;
        }
        if (g_source == 4) {
            g16_380e = 800;
        }
        source_changed();
    } else if (g_ui_page != PAGE_UPDATE_RUN) {
        g_menu_exit = 1;
    }
}

/* 0x021f54 -- Taste hoch bzw. lauter */
void key_up(void)
{
    if ((int16_t)g16_3c6a > 0) {
        g8_3c6c = 1;
        g_prev_source = g_source;
        g_source = SRC_AUX;
        source_changed();
        g_redraw_home = 1;
    } else if (g_ui_page == PAGE_HOME) {
        volume_up();
    } else if (g_ui_page == PAGE_MENU) {
        g_menu_main_item--;
        if (g8_093a == 1 && g_menu_main_item == 8) {
            g_menu_main_item--;
        }
        if ((int8_t)g_menu_main_item <= 0) {
            g_menu_main_item = 10;
        }
        g_redraw_menu = 1;
    } else if (g_ui_page == PAGE_NETWORK) {
        g_network_menu_item--;
        if ((int8_t)g_network_menu_item < 0) {
            g_network_menu_item = 6;
        }
        g8_36ee = 1;
    } else if (g_ui_page == PAGE_MAX_VOLUME) {
        if (g_volume_max_edit == 100) {
            g_volume_max_edit = 0;
        } else {
            g_volume_max_edit++;
        }
        if ((int8_t)g_volume_max_edit > 98) {
            g_volume_max_edit = 99;
        }
        g8_36f9 = 1;
    } else if (g_ui_page == PAGE_WPS) {
        if ((int8_t)g_menu_wps_item > 11) {
            return;
        }
        if ((int8_t)g_menu_wps_item > 0) {
            g_menu_wps_item--;
        } else {
            g_menu_wps_item = g8_3729 + 1u;
        }
        g8_36fa = 1;
    } else if (g_ui_page == PAGE_CLOCK) {
        if (g_clock_menu_item == 4 && g_auto_adjust == 0) {
            g_clock_menu_item = 0;
        } else {
            g_clock_menu_item--;
            if (g_clock_menu_item == 4 && g_auto_adjust == 1) {
                g_clock_menu_item--;
            }
            if ((int8_t)g_clock_menu_item < 0) {
                g_clock_menu_item = 5;
            }
        }
        g8_36ef = 1;
    } else if (g_ui_page == PAGE_CLOCK_1) {
        g_clock_submenu_item--;
        if ((int8_t)g_clock_submenu_item < 0) {
            g_clock_submenu_item = 2;
        }
        g8_36f0 = 1;
    } else if (g_ui_page == PAGE_CLOCK_3) {
        g_summer_time_item--;
        if ((int8_t)g_summer_time_item < 0) {
            g_summer_time_item = 2;
        }
        g8_36f2 = 1;
    } else if (g_ui_page == PAGE_CLOCK_2) {
        g_time_zone_item--;
        if ((int8_t)g_time_zone_item < 0) {
            g_time_zone_item = 31;
        }
        g8_36f1 = 1;
    } else if (g_ui_page == PAGE_TIME) {
        if (g_time_setting_item == 0) {
            g_set_hour++;
            if ((int8_t)g_set_hour > 23) {
                g_set_hour = 0;
            }
            g8_36f4 = 1;
        } else {
            if (g_time_setting_item != 1) {
                return;
            }
            g_set_minute++;
            if ((int8_t)g_set_minute > 59) {
                g_set_minute = 0;
            }
            g8_36f4 = 1;
        }
    } else if (g_ui_page == PAGE_FACTORY_RESET) {
        if (g_factory_reset_item == 0) {
            g_factory_reset_item = 1;
        } else {
            g_factory_reset_item = 0;
        }
        g8_3870 = 1;
    } else if (g_ui_page == PAGE_LANGUAGE) {
        switch (g_model_flags & 3u) {
        case 0:
            if (g_menu_language_item == 0) {
                g_menu_language_item = 10;
            } else if (g_menu_language_item == 9) {
                g_menu_language_item = 0;
            } else if (g_menu_language_item == 10) {
                g_menu_language_item = 9;
            } else {
                g_menu_language_item = 0;
            }
            break;
        case 2:
            if (g_menu_language_item == 0) {
                g_menu_language_item = 10;
            } else if (g_menu_language_item == 8) {
                g_menu_language_item = 0;
            } else if (g_menu_language_item == 10) {
                g_menu_language_item = 8;
            } else {
                g_menu_language_item = 0;
            }
            break;
        case 1:
            if (g_menu_language_item == 0) {
                g_menu_language_item = 10;
            } else if (g_menu_language_item == 2) {
                g_menu_language_item = 0;
            } else if (g_menu_language_item == 3) {
                g_menu_language_item = 2;
            } else if (g_menu_language_item == 10) {
                g_menu_language_item = 3;
            } else {
                g_menu_language_item = 0;
            }
            break;
        case 3:
            g_menu_language_item--;
            if (g_menu_language_item == 8 || g_menu_language_item == 9) {
                g_menu_language_item = 7;
            } else if ((int8_t)g_menu_language_item < 0) {
                g_menu_language_item = 10;
            }
            break;
        default:
            break;
        }
        g8_3874 = 1;
    } else if (g_ui_page == PAGE_FW_UPDATE) {
        g_fw_update_item--;
        if ((int8_t)g_fw_update_item < 0) {
            g_fw_update_item = 1;
        }
        g8_3876 = 1;
    } else if (g_ui_page == PAGE_UPDATE_RUN) {
        if (g_update_state != 255) {
            return;
        }
        g_update_run_item--;
        if ((int8_t)g_update_run_item <= 0) {
            g_update_run_item = 2;
        }
        g8_3878 = 1;
    } else if (g_ui_page == PAGE_UPDATE_INFO) {
        if (g_update_state != 255) {
            return;
        }
        if (g_update_info_item == 0) {
            g_update_info_item = 1;
        } else if (g_update_info_item == 1) {
            g_update_info_item = 0;
        }
        g8_387f = 1;
    } else if (g_ui_page == PAGE_VERSION) {
        g_version_item--;
        if ((int8_t)g_version_item <= 0) {
            g_version_item = 7;
        }
        g8_3882 = 1;
    } else if (g_ui_page == PAGE_AUTO_STANDBY) {
        g_auto_standby_item--;
        if ((int8_t)g_auto_standby_item < 0) {
            g_auto_standby_item = 2;
        }
        g8_3865 = 1;
    } else if (g_ui_page == PAGE_NETWORK_CONTROL) {
        g_network_control_item--;
        if ((int8_t)g_network_control_item < 0) {
            g_network_control_item = 2;
        }
        g8_3867 = 1;
    } else if (g_ui_page == 38) {
        if (g_net_standby_item == 0) {
            g_net_standby_item = 1;
        } else if (g_net_standby_item == 1) {
            g_net_standby_item = 0;
        }
        g8_38b8 = 1;
        g_ui_timeout = 4000;
    }
}

/* 0x02241e -- Taste runter bzw. leiser */
void key_down(void)
{
    if (g_ui_page == PAGE_HOME) {
        volume_down();
    } else if (g_ui_page == PAGE_MENU) {
        g_menu_main_item++;
        if (g8_093a == 1 && g_menu_main_item == 8) {
            g_menu_main_item++;
        }
        if ((int8_t)g_menu_main_item > 10) {
            g_menu_main_item = 1;
        }
        g_redraw_menu = 1;
    } else if (g_ui_page == PAGE_NETWORK) {
        g_network_menu_item++;
        if ((int8_t)g_network_menu_item > 6) {
            g_network_menu_item = 0;
        }
        g8_36ee = 1;
    } else if (g_ui_page == PAGE_MAX_VOLUME) {
        if (g_volume_max_edit != 100) {
            g_volume_max_edit--;
            if ((int8_t)g_volume_max_edit < 0) {
                g_volume_max_edit = 100;
            }
        }
        g8_36f9 = 1;
    } else if (g_ui_page == PAGE_WPS) {
        if ((int8_t)g_menu_wps_item > 11) {
            return;
        }
        g_menu_wps_item++;
        g_menu_wps_item = (int8_t)g_menu_wps_item % (int16_t)(g8_3729 + 2u);
        g8_36fa = 1;
    } else if (g_ui_page == PAGE_CLOCK) {
        if (g_clock_menu_item == 0 && g_auto_adjust == 0) {
            g_clock_menu_item = 4;
        } else {
            g_clock_menu_item++;
            if (g_clock_menu_item == 4 && g_auto_adjust == 1) {
                g_clock_menu_item++;
            }
            if ((int8_t)g_clock_menu_item > 5) {
                g_clock_menu_item = 0;
            }
        }
        g8_36ef = 1;
    } else if (g_ui_page == PAGE_CLOCK_1) {
        g_clock_submenu_item++;
        if ((int8_t)g_clock_submenu_item > 2) {
            g_clock_submenu_item = 0;
        }
        g8_36f0 = 1;
    } else if (g_ui_page == PAGE_CLOCK_3) {
        g_summer_time_item++;
        if ((int8_t)g_summer_time_item > 2) {
            g_summer_time_item = 0;
        }
        g8_36f2 = 1;
    } else if (g_ui_page == PAGE_CLOCK_2) {
        g_time_zone_item++;
        if ((int8_t)g_time_zone_item > 31) {
            g_time_zone_item = 0;
        }
        g8_36f1 = 1;
    } else if (g_ui_page == PAGE_TIME) {
        if (g_time_setting_item == 0) {
            g_set_hour--;
            if ((int8_t)g_set_hour < 0) {
                g_set_hour = 23;
            }
            g8_36f4 = 1;
        } else {
            if (g_time_setting_item != 1) {
                return;
            }
            g_set_minute--;
            if ((int8_t)g_set_minute < 0) {
                g_set_minute = 59;
            }
            g8_36f4 = 1;
        }
    } else if (g_ui_page == PAGE_FACTORY_RESET) {
        if (g_factory_reset_item == 0) {
            g_factory_reset_item = 1;
        } else {
            g_factory_reset_item = 0;
        }
        g8_3870 = 1;
    } else if (g_ui_page == PAGE_LANGUAGE) {
        switch (g_model_flags & 3u) {
        case 0:
            if (g_menu_language_item == 0) {
                g_menu_language_item = 9;
            } else if (g_menu_language_item == 9) {
                g_menu_language_item = 10;
            } else if (g_menu_language_item == 10) {
                g_menu_language_item = 0;
            } else {
                g_menu_language_item = 0;
            }
            break;
        case 2:
            if (g_menu_language_item == 0) {
                g_menu_language_item = 8;
            } else if (g_menu_language_item == 8) {
                g_menu_language_item = 10;
            } else if (g_menu_language_item == 10) {
                g_menu_language_item = 0;
            } else {
                g_menu_language_item = 0;
            }
            break;
        case 1:
            if (g_menu_language_item == 0) {
                g_menu_language_item = 2;
            } else if (g_menu_language_item == 2) {
                g_menu_language_item = 3;
            } else if (g_menu_language_item == 3) {
                g_menu_language_item = 10;
            } else if (g_menu_language_item == 10) {
                g_menu_language_item = 0;
            } else {
                g_menu_language_item = 0;
            }
            break;
        case 3:
            g_menu_language_item++;
            if (g_menu_language_item == 8 || g_menu_language_item == 9) {
                g_menu_language_item = 10;
            } else if ((int8_t)g_menu_language_item > 10) {
                g_menu_language_item = 0;
            }
            break;
        default:
            break;
        }
        g8_3874 = 1;
    } else if (g_ui_page == PAGE_FW_UPDATE) {
        g_fw_update_item++;
        if ((int8_t)g_fw_update_item > 1) {
            g_fw_update_item = 0;
        }
        g8_3876 = 1;
    } else if (g_ui_page == PAGE_UPDATE_RUN) {
        if (g_update_state != 255) {
            return;
        }
        g_update_run_item++;
        if ((int8_t)g_update_run_item > 2) {
            g_update_run_item = 1;
        }
        g8_3878 = 1;
    } else if (g_ui_page == PAGE_UPDATE_INFO) {
        if (g_update_state != 255) {
            return;
        }
        if (g_update_info_item == 0) {
            g_update_info_item = 1;
        } else if (g_update_info_item == 1) {
            g_update_info_item = 0;
        }
        g8_387f = 1;
    } else if (g_ui_page == PAGE_VERSION) {
        g_version_item++;
        if ((int8_t)g_version_item > 7) {
            g_version_item = 1;
        }
        g8_3882 = 1;
    } else if (g_ui_page == PAGE_AUTO_STANDBY) {
        g_auto_standby_item++;
        if ((int8_t)g_auto_standby_item > 2) {
            g_auto_standby_item = 0;
        }
        g8_3865 = 1;
    } else if (g_ui_page == PAGE_NETWORK_CONTROL) {
        g_network_control_item++;
        if ((int8_t)g_network_control_item > 2) {
            g_network_control_item = 0;
        }
        g8_3867 = 1;
    } else if (g_ui_page == 38) {
        if (g_net_standby_item == 0) {
            g_net_standby_item = 1;
        } else if (g_net_standby_item == 1) {
            g_net_standby_item = 0;
        }
        g8_38b8 = 1;
        g_ui_timeout = 4000;
    }
}

/* 0x0228ba -- Auswahltaste */
void key_enter(void)
{
    uint8_t v0, v1;
    uint16_t v6, v8, v10, v12, t1, t2;
    uint32_t t0, t5, t18;
    volatile struct { uint8_t buf14[1], buf15[3], buf18[64]; } loc __attribute__((aligned(2)));

    if (g_ui_page == PAGE_HOME) {
        playback_control(2);
    } else if (g_ui_page == PAGE_MENU) {
        t0 = (uint32_t)(int8_t)g_menu_main_item * (uint32_t)1u;
        MEM16(ADDR(loc.buf18) + 52) = t0;
        MEM16(ADDR(loc.buf18) + 54) = t0 >> 16;
        if (U32(MEM16(ADDR(loc.buf18) + 52), MEM16(ADDR(loc.buf18) + 54)) > 0x0aul) {
            return;
        }
        switch (MEM16(ADDR(loc.buf18) + 52)) {
        case 4:
            menu_language();
            return;
        case 3:
            menu_max_volume();
            return;
        case 5:
            menu_clock();
            return;
        case 1:
            menu_network();
            return;
        case 8:
            menu_wps();
            return;
        case 6:
            menu_auto_standby();
            return;
        case 2:
            menu_fw_update();
            return;
        case 9:
            menu_factory_reset();
            return;
        case 7:
            menu_network_control();
            return;
        case 0x0a:
            g_menu_exit = 1;
            break;
        case 0:
            break;
        }
    } else if (g_ui_page == PAGE_MAX_VOLUME) {
        t1 = ADDR(loc.buf15);
        MEM8(t1) = 0;
        t2 = t1 + 1;
        MEM8(t2) = 0;
        MEM8(t2 + 1) = 0;
        if (g_volume_max_edit != 100) {
            g_volume_max = g_volume_max_edit;
        }
        ui_refresh(0x0e, 1);
        g_menu_exit = 1;
    } else if (g_ui_page == PAGE_NETWORK) {
        if (g_network_menu_item != 6) {
            return;
        }
        g_menu_exit = 1;
    } else if (g_ui_page == PAGE_WPS) {
        fill_bytes(ADDR(loc.buf18), 0, 40);
        if ((uint16_t)(int8_t)g_menu_wps_item == (uint16_t)g8_3729 && g8_3729 != 0) {
            g_text_x = oled_text_width(0x183c);
            if ((int16_t)g_text_x > 128) {
                g_text_x = 0;
            } else {
                g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
            }
            oled_draw_text(wstrlen(0x183c), 0x183c, g_text_x, 0, 0, 0);
            g_menu_wps_item = 0;
            g8_3729 = 0;
            g_ctl_reply0 = 0;
            g_ctl_reply1 = 0;
            reg_write_block(0x68, 2, ctl_reply);
            g_anim_timer = 200;
            g_anim_frame = 0;
        } else if ((uint16_t)(int8_t)g_menu_wps_item == g8_3729 + 1u) {
            g_menu_exit = 1;
            g_redraw_menu = 1;
        } else {
            str_clear(0x193f);
            loc.buf18[0] = 1;
            strcat_(ADDR(loc.buf18), TXT_PIN);
            strcat_(ADDR(loc.buf18), (int8_t)g_menu_wps_item * 73u + 0x2bd2);
            uart1_puts(ADDR(loc.buf18));
            reg_write_block(REG_WPS, strlen_(ADDR(loc.buf18)), ADDR(loc.buf18));
        }
    } else if (g_ui_page == PAGE_CLOCK) {
        MEM16(ADDR(loc.buf18) + 50) = (int8_t)g_clock_menu_item;
        switch (MEM16(ADDR(loc.buf18) + 50)) {
        case 0:
            menu_clock_summer_time_mode();
            return;
        case 1:
            menu_clock_time_zone();
            return;
        case 2:
            menu_clock_format();
            return;
        case 3:
            menu_clock_sync();
            return;
        case 4:
            rtc_get_time();
            return;
        case 5:
            g_menu_exit = 1;
            break;
        default:
            break;
        }
    } else if (g_ui_page == PAGE_CLOCK_1) {
        MEM16(ADDR(loc.buf18) + 48) = (int8_t)g_clock_submenu_item;
        switch (MEM16(ADDR(loc.buf18) + 48)) {
        case 0:
            g_auto_adjust = 1;
            g_menu_exit = 1;
            return;
        case 1:
            g_auto_adjust = 0;
            g_menu_exit = 1;
            return;
        case 2:
            g_menu_exit = 1;
            break;
        default:
            break;
        }
    } else if (g_ui_page == PAGE_CLOCK_3) {
        MEM16(ADDR(loc.buf18) + 46) = (int8_t)g_summer_time_item;
        switch (MEM16(ADDR(loc.buf18) + 46)) {
        case 0:
            g_summer_time = 0;
            g_menu_exit = 1;
            return;
        case 1:
            g_summer_time = 1;
            g_menu_exit = 1;
            return;
        case 2:
            g_menu_exit = 1;
            break;
        default:
            break;
        }
    } else if (g_ui_page == PAGE_CLOCK_2) {
        v12 = 0;
        v10 = 0;
        v8 = 0;
        v6 = 0;
        v12 = time_zone_to_offset(g_time_zone);
        t5 = (uint32_t)(int8_t)g_time_zone_item * (uint32_t)1u;
        MEM16(ADDR(loc.buf18) + 56) = t5;
        MEM16(ADDR(loc.buf18) + 58) = t5 >> 16;
        if (U32(MEM16(ADDR(loc.buf18) + 56), MEM16(ADDR(loc.buf18) + 58)) <= 0x1eul) {
            switch (MEM16(ADDR(loc.buf18) + 56)) {
            case 0:
                g_time_zone = 0;
                break;
            case 1:
                g_time_zone = 1;
                break;
            case 2:
                g_time_zone = 2;
                break;
            case 3:
                g_time_zone = 2;
                break;
            case 4:
                g_time_zone = 3;
                break;
            case 5:
                g_time_zone = 3;
                break;
            case 6:
                g_time_zone = 3;
                break;
            case 7:
                g_time_zone = 4;
                break;
            case 8:
                g_time_zone = 4;
                break;
            case 9:
                g_time_zone = 4;
                break;
            case 0x0a:
                g_time_zone = 5;
                break;
            case 0x0b:
                g_time_zone = 6;
                break;
            case 0x0c:
                g_time_zone = 7;
                break;
            case 0x0d:
                g_time_zone = 8;
                break;
            case 0x0e:
                g_time_zone = 9;
                break;
            case 0x0f:
                g_time_zone = 10;
                break;
            case 0x10:
                g_time_zone = 11;
                break;
            case 0x11:
                g_time_zone = 12;
                break;
            case 0x12:
                g_time_zone = 12;
                break;
            case 0x13:
                g_time_zone = 13;
                break;
            case 0x14:
                g_time_zone = 14;
                break;
            case 0x15:
                g_time_zone = 15;
                break;
            case 0x16:
                g_time_zone = 16;
                break;
            case 0x17:
                g_time_zone = 17;
                break;
            case 0x18:
                g_time_zone = 18;
                break;
            case 0x19:
                g_time_zone = 19;
                break;
            case 0x1a:
                g_time_zone = 20;
                break;
            case 0x1b:
                g_time_zone = 21;
                break;
            case 0x1c:
                g_time_zone = 22;
                break;
            case 0x1d:
                g_time_zone = 23;
                break;
            case 0x1e:
                g_time_zone = 24;
                break;
            }
        }
        if (g_time_zone_item != 31) {
            v10 = time_zone_to_offset(g_time_zone);
            v8 = v10 - v12;
            v6 = g_rtc_hour;
            v6 += v8;
            sprintf_ram(text_buf, TXT_OFF1_OFF2_OFF3, v12, v10, v8);
            uart1_puts(text_buf);
            if (v6 == 24) {
                v6 = 0;
            } else if ((int16_t)v6 > 24) {
                v6 -= 24;
            } else if ((int16_t)v6 < 0) {
                v6 += 24;
            }
            g_rtc_hour = v6;
            rtc_write(4, ((uint16_t)g_rtc_hour / 10 << 4) | ((uint16_t)g_rtc_hour % 10));
        }
        ui_refresh(0x58, 1);
        g_menu_exit = 1;
    } else if (g_ui_page == PAGE_TIME) {
        if (g_time_setting_item == 0) {
            g_time_setting_item = 1;
            g8_36f4 = 1;
        } else {
            if (g_time_setting_item != 1) {
                return;
            }
            v1 = 0;
            v0 = 0;
            g_time_setting_item = 2;
            g8_36f4 = 1;
            g_auto_adjust = 0;
            v1 = 0;
            v0 = 0;
            rtc_write(2, (v1 << 4) | v0);
            v1 = (int8_t)g_set_minute / (int16_t)0x0au;
            v0 = (int8_t)g_set_minute % (int16_t)0x0au;
            rtc_write(3, (v1 << 4) | v0);
            v1 = (int8_t)g_set_hour / (int16_t)0x0au;
            v0 = (int8_t)g_set_hour % (int16_t)0x0au;
            rtc_write(4, (v1 << 4) | v0);
            rtc_read_clock();
            ui_refresh(0x35, 1);
            g_clock_setup = 1;
            ui_refresh(0x6a, 1);
        }
    } else if (g_ui_page == PAGE_FACTORY_RESET) {
        if (g_factory_reset_item == 0) {
            g_menu_exit = 1;
        } else {
            if (g_factory_reset_item != 1) {
                return;
            }
            g_factory_reset_item = 2;
            g8_3870 = 1;
            g8_3872 = 1;
        }
    } else if (g_ui_page == PAGE_LANGUAGE) {
        t18 = (uint32_t)(int8_t)g_menu_language_item * (uint32_t)1u;
        MEM16(ADDR(loc.buf18) + 60) = t18;
        MEM16(ADDR(loc.buf18) + 62) = t18 >> 16;
        if (U32(MEM16(ADDR(loc.buf18) + 60), MEM16(ADDR(loc.buf18) + 62)) <= 9ul) {
            switch (MEM16(ADDR(loc.buf18) + 60)) {
            case 0:
                g_language = 0;
                break;
            case 1:
                g_language = 3;
                break;
            case 2:
                g_language = 1;
                break;
            case 3:
                g_language = 2;
                break;
            case 4:
                g_language = 4;
                break;
            case 5:
                g_language = 5;
                break;
            case 6:
                g_language = 6;
                break;
            case 7:
                g_language = 7;
                break;
            case 8:
                g_language = 8;
                break;
            case 9:
                g_language = 9;
                break;
            }
        }
        g_menu_exit = 1;
        sprintf_ram(text_buf, TXT_F7BD, 1);
        cne_command(TXT_KEY_LANGUAGESETUP_F7C0, 0, text_buf);
        ui_refresh(0x14, 1);
        g_language_setup = 1;
        ui_refresh(0x6c, 1);
        ui_refresh(0x70, 1);
    } else if (g_ui_page == PAGE_FW_UPDATE) {
        MEM16(ADDR(loc.buf18) + 44) = (int8_t)g_fw_update_item;
        switch (MEM16(ADDR(loc.buf18) + 44)) {
        case 0:
            g8_3826 = 0;
            menu_info();
            return;
        case 1:
            g_menu_exit = 1;
            break;
        default:
            break;
        }
    } else if (g_ui_page == PAGE_UPDATE_RUN && g_update_state == 255) {
        MEM16(ADDR(loc.buf18) + 42) = (int8_t)g_update_run_item;
        switch (MEM16(ADDR(loc.buf18) + 42)) {
        case 2:
            g_menu_exit = 1;
            return;
        case 1:
            if (g8_0a68 == 0) {
                copy_bytes(text_buf, TXT_DPMS_ENTERBSL_F7D7, 16);
                uart1_puts(text_buf);
                reg_write(0x28, 0x21, 0x20);
                g_update_state = 0;
                g_net_link_a = 0;
                g_net_link_b = 0;
                g_update_step = 0;
                ui_refresh(0x36, 1);
            } else if (g8_0a68 == 1) {
                g_update_state = 1;
                link_request_and_dispatch(0, REG_NET);
                g_update_step = 0;
            }
            g_text_x = oled_text_width(0x15a2);
            g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
            oled_draw_text(wstrlen(0x15a2), 0x15a2, g_text_x, 0, 0, 0);
            return;
        case 3:
            g_update_run_item = 0;
            copy_bytes(text_buf, TXT_WAIT_FOR_REBOOT_F7E7, 19);
            oled_draw_text_ram(strlen_(text_buf), text_buf, 0x0a, 0, 0, 0);
            g_ui_timeout = 600;
            while (g_ui_timeout > 0) {
            }
            system_power_off(0, 0);
            delay(60000u);
            g8_372a = 1;
            system_boot();
            break;
        default:
            break;
        }
    } else if (g_ui_page == PAGE_UPDATE_INFO && g_update_state == 255) {
        MEM16(ADDR(loc.buf18) + 40) = g_update_info_item;
        switch (MEM16(ADDR(loc.buf18) + 40)) {
        case 0xff:
            g_ui_page = PAGE_MESSAGE;
            /* fallthrough */
        case 1:
            g_menu_exit = 1;
            return;
        case 0:
            if (g8_0a68 == 0) {
                copy_bytes(text_buf, TXT_DPMS_ENTERBSL_F7D7, 16);
                uart1_puts(text_buf);
                reg_write(0x28, 0x21, 0x20);
                g_update_state = 0;
                g_net_link_a = 0;
                g_net_link_b = 0;
                g_update_step = 0;
                ui_refresh(0x36, 1);
            } else if (g8_0a68 == 1) {
                g_update_state = 1;
                link_request_and_dispatch(0, REG_NET);
                g_update_step = 0;
            }
            g_text_x = oled_text_width(0x15a2);
            g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
            oled_draw_text(wstrlen(0x15a2), 0x15a2, g_text_x, 0, 0, 0);
            g8_3880 = 1;
            break;
        default:
            break;
        }
    } else if (g_ui_page == 32) {
        g_menu_exit = 1;
    } else if (g_ui_page == PAGE_AUTO_STANDBY) {
        if (g_auto_standby_item == 0) {
            g_auto_standby = 1;
            ui_refresh(0x68, 1);
        } else if (g_auto_standby_item == 1) {
            g_auto_standby = 0;
            ui_refresh(0x68, 1);
        }
        if (g_auto_standby == 1) {
            g_standby_countdown = 0x57e40ul;
        } else if (g_auto_standby == 0) {
            g_standby_countdown = 0xfffffffful;
        }
        g_menu_exit = 1;
    } else if (g_ui_page == PAGE_NETWORK_CONTROL) {
        if (g_network_control_item == 0) {
            g_network_control = 1;
            ui_refresh(0x66, 1);
        } else if (g_network_control_item == 1) {
            g_network_control = 0;
            ui_refresh(0x66, 1);
        }
        g_menu_exit = 1;
    } else if (g_ui_page == 38) {
        g_ui_timeout = 0;
        if (g_net_standby_item == 0) {
            g_network_control = 1;
            ui_refresh(0x66, 1);
        } else if (g_net_standby_item == 1) {
            g_network_control = 0;
            ui_refresh(0x66, 1);
        }
    }
}

/* 0x02328e */
uint16_t button_push(void)
{
    uint16_t v8;
    uint32_t t10;

    uart1_puts(TXT_BTNPUSHHANDLER);
    g16_3852 = 0;
    if (g16_3852 != 0) {
        g16_3852 = 1;
    }
    if ((int16_t)g16_3830 >= 0) {
        g16_3830 = 2000;
    }
    if (g_standby_countdown > 0) {
        g_standby_countdown = 0x57e40ul;
    }
    if (g8_0a6b == 2 && (int16_t)g16_0a6c > 0) {
        g16_0a6c = 1000;
    }
    g_key_repeat = 0;
    g_key_hold_count = 0;
    g_link_flags |= 1;
    if (g8_3a57 == 0) {
        g16_3cd6 = 0;
        g16_3cd8 = 0;
    }
    if (g8_0a6b == 1) {
        oled_contrast(g8_2229);
        oled_on();
        g8_0a6b = 2;
        g16_0a6c = 1000;
    } else if (g_ui_page == 58) {
        if (g_key_code == 16) {
            uart1_puts(TXT_STANDBY);
            if (g_network_control == 0) {
                system_power_off(1, 0);
            } else {
                system_power_off(1, 1);
            }
        }
        g_menu_exit = 1;
    } else if (g_ui_page == PAGE_WIFI_SHARING) {
        switch (g_key_code) {
        case 0x10:
            uart1_puts(TXT_STANDBY);
            if (g_network_control == 0) {
                system_power_off(1, 0);
                return (uint16_t)g_key_repeat;
            }
            system_power_off(1, 1);
            return (uint16_t)g_key_repeat;
        case 1:
            g_menu_exit = 1;
            break;
        default:
            break;
        }
    } else if (g_ui_page == PAGE_UPDATE_RUN && g_update_run_item == 0 && g_ui_timeout > 0 && g_update_state == 255) {
        g_ui_timeout = 0;
    } else if (g_ui_page == PAGE_MENU && g_ui_timeout > 0) {
        if (g_key_code == 16) {
            uart1_puts(TXT_STANDBY);
            if (g_network_control == 0) {
                system_power_off(1, 0);
            } else {
                system_power_off(1, 1);
            }
            g_ui_timeout = 0xffffu;
        }
    } else if (g8_36bf == 1) {
        switch (g_key_code) {
        case 1:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 0;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            return (uint16_t)g_key_repeat;
        case 2:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 1;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            return (uint16_t)g_key_repeat;
        case 4:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 2;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            return (uint16_t)g_key_repeat;
        case 8:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 3;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            return (uint16_t)g_key_repeat;
        case 0x10:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 8;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            return (uint16_t)g_key_repeat;
        case 0x40:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 6;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            return (uint16_t)g_key_repeat;
        case 0x20:
            g_ctl_reply0 = 8;
            g_ctl_reply1 = 2;
            g_ctl_reply2 = 5;
            reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
            break;
        default:
            break;
        }
    } else if (g8_372b == 1) {
        switch (g_key_code) {
        case 1:
            g_prev_source = g_source;
            g8_372c++;
            if ((int8_t)g8_372c > 3) {
                g8_372c = 0;
            }
            g8_372d = 1;
            if (g_ipod_docked == 1) {
                g_source = 81;
            } else {
                g_source = 80;
            }
            g16_3a52 = 1;
            source_changed();
            volume_set(g_volume);
            return (uint16_t)g_key_repeat;
        case 4:
            g_volume++;
            if (g_volume > g_volume_max) {
                g_volume = g_volume_max;
            }
            volume_set(g_volume);
            sprintf_ram(text_buf, TXT_VOL, g_volume);
            uart1_puts(text_buf);
            g8_3a54 = 255u - (int16_t)(g_volume * 255u) / g_volume_max;
            g8_3a55 = (int16_t)(g_volume * 255u) / g_volume_max;
            if (g_source == SRC_AIRPLAY || g_source == SRC_IPOD || g_source == 81) {
                cne_write(REG_REMOTE_COMMAND);
            }
            ui_refresh(1, 1);
            return (uint16_t)g_key_repeat;
        case 8:
            g_volume--;
            if (g_volume < 0) {
                g_volume = 0;
            }
            volume_set(g_volume);
            sprintf_ram(text_buf, TXT_VOL, g_volume);
            uart1_puts(text_buf);
            g8_3a54 = 255u - (int16_t)(g_volume * 255u) / g_volume_max;
            g8_3a55 = (int16_t)(g_volume * 255u) / g_volume_max;
            if (g_source == SRC_AIRPLAY || g_source == SRC_IPOD || g_source == 81) {
                cne_write(REG_REMOTE_COMMAND);
            }
            ui_refresh(1, 1);
            break;
        default:
            break;
        }
    } else if (g_ui_page != PAGE_STANDBY) {
        t10 = 0xfffffffful + (uint32_t)g_key_code;
        v8 = t10;
        if (U32(v8, (uint16_t)(t10 >> 16)) <= 0x3ful) {
            switch (v8) {
            case 0:
                g_key_repeat = 0;
                uart1_puts(TXT_MODE_SELECT);
                source_next();
                return (uint16_t)g_key_repeat;
            case 3:
                g_key_repeat = 0;
                uart1_puts(TXT_VOLUME_UP);
                key_up();
                return (uint16_t)g_key_repeat;
            case 7:
                g_key_repeat = 0;
                uart1_puts(TXT_VOLUME_DOWN);
                key_down();
                return (uint16_t)g_key_repeat;
            case 1:
                g_key_repeat = 0;
                uart1_puts(TXT_PLAY_PAUSE_F860);
                key_enter();
                return (uint16_t)g_key_repeat;
            case 0x0b:
                g_key_repeat = 0;
                uart1_puts(TXT_MENU);
                if (g_ui_page != PAGE_HOME) {
                    return (uint16_t)g_key_repeat;
                }
                if (g_cne_step <= 29) {
                    return (uint16_t)g_key_repeat;
                }
                menu_main();
                return (uint16_t)g_key_repeat;
            case 0x3f:
                uart1_puts(TXT_WPS_ON);
                if (g_ui_page != PAGE_NETLINK && g_ui_page != PAGE_WPS_BUTTON && g8_093a == 0) {
                    menu_wps_button();
                    return (uint16_t)g_key_repeat;
                }
                if (g_ui_page == PAGE_NETLINK) {
                    return (uint16_t)g_key_repeat;
                }
                if (g_ui_page == PAGE_WPS_BUTTON) {
                    return (uint16_t)g_key_repeat;
                }
                if (g8_093a == 0) {
                    return (uint16_t)g_key_repeat;
                }
                menu_scroll_message_once();
                return (uint16_t)g_key_repeat;
            case 0x1f:
                uart1_puts(TXT_JB_ON);
                if (g8_093a == 0 && g_ui_page == PAGE_HOME) {
                    uart1_puts(TXT_72_0XDA_0X00);
                    reg_write(REG_DRC, 0xda, 0);
                    return (uint16_t)g_key_repeat;
                }
                if (g8_093a == 0) {
                    return (uint16_t)g_key_repeat;
                }
                if (g_ui_page != PAGE_HOME) {
                    return (uint16_t)g_key_repeat;
                }
                menu_scroll_message_once();
                return (uint16_t)g_key_repeat;
            case 0x30:
                uart1_puts(TXT_AUDYSSEY_BUTTOM);
                return (uint16_t)g_key_repeat;
            case 0x21:
                uart1_puts(TXT_TEST_BUTTOM);
                return (uint16_t)g_key_repeat;
            case 0x0f:
                uart1_puts(TXT_STANDBY);
                if (g_network_control != 0 && g_ui_page != 38) {
                    goto L_0238a6;
                }
                if (g_ui_page == 38) {
                    system_power_off(1, 0);
                } else {
                    if (g_amp_mute_flag == 0) {
                        amp_mute();
                    }
                    reg_write(REG_ENABLE, 0, 0);
                    g_power_off_timer = 600;
                    return (uint16_t)g_key_repeat;
L_0238a6: ;
                    system_power_off(1, 1);
                }
                break;
            default:
                goto L_0238b0;
            }
        } else {
L_0238b0: ;
            g_key_repeat = 0;
            g_link_flags &= ~1u;
        }
    } else if (g_ui_page == PAGE_STANDBY && g_ui_page == PAGE_STANDBY) {
        if (g_key_code != 16 && g_key_code != 2) {
            return (uint16_t)g_key_repeat;
        }
        g_ui_page = g8_3ab3;
        g16_37fc = 0;
        g_sleep_countdown = 0xfffffffful;
        standby_control(0);
    }
    return (uint16_t)g_key_repeat;
}

/* 0x0238fe */
uint16_t button_hold(void)
{
    g8_3c6d = g_key_code;
    if (g_ui_page == 58 && g_key_code != 32) {
        g_menu_exit = 1;
    }
    if (g16_3852 == 0) {
        g16_3852 = 1;
    }
    if ((int16_t)g16_3830 >= 0) {
        g16_3830 = 2000;
    }
    if (g_standby_countdown > 0) {
        g_standby_countdown = 0x57e40ul;
    }
    g_link_flags |= 1;
    g_key_flags |= 8;
    if (g_ui_page != PAGE_STANDBY && g_ui_page != PAGE_WIFI_SHARING) {
        switch (g_key_code) {
        case 2:
            g_key_hold_count = 0;
            if (g_ui_page != PAGE_PROTECTION) {
                return (uint16_t)g_key_repeat;
            }
            g8_3c63++;
            if (g8_3c63 <= 5) {
                return (uint16_t)g_key_repeat;
            }
            g8_3c63 = 0;
            g_ui_timeout = 800;
            copy_bytes(text_buf, TXT_CLEAR_RECORD, 13);
            draw_text_centered(text_buf, 0, 0, 0);
            while (g_ui_timeout > 0) {
            }
            extflash_write_enable();
            extflash_erase_sector(0, 0x3e);
            while ((uint8_t)extflash_is_busy() != 0) {
            }
            extflash_write_disable();
            settings_read(0, 0x3e);
            g_protect_code1 = g8_38be;
            g_protect_code2 = g8_38be;
            sprintf_ram(text_buf, TXT_PROTECTION_0X_0X_F8DE, g_protect_code1, g_protect_code2);
            uart1_puts(text_buf);
            g8_3883 = 1;
            g8_3884 = 1;
            return (uint16_t)g_key_repeat;
        case 4:
            g_key_repeat = 0;
            if (g_ui_page == PAGE_HOME) {
                g_key_hold_count = 16;
            } else {
                g_key_hold_count = 0;
            }
            key_up();
            return (uint16_t)g_key_repeat;
        case 8:
            g_key_repeat = 0;
            if (g_ui_page == PAGE_HOME) {
                g_key_hold_count = 16;
            } else {
                g_key_hold_count = 0;
            }
            key_down();
            return (uint16_t)g_key_repeat;
        case 0x60:
            uart1_puts(TXT_HOLD_WPS_NETLINK);
            g_key_hold_count = 0;
            g8_3c63++;
            sprintf_ram(text_buf, TXT_TELNETCOUNTER, g8_3c63);
            uart1_puts(text_buf);
            if (g8_3c63 <= 6) {
                return (uint16_t)g_key_repeat;
            }
            g8_3c63 = 0;
            cne_command(TXT_COMMUNICATIONSETTINGS_SHELL_F92F, 0, TXT_TELNET_F928);
            return (uint16_t)g_key_repeat;
        case 3:
            uart1_puts(TXT_HEATRUN_B);
            g_key_hold_count = 0;
            g16_3c68++;
            sprintf_ram(text_buf, TXT_HEATRUN_COUNTER, g16_3c68);
            uart1_puts(text_buf);
            if ((int16_t)g16_3c68 <= 4) {
                return (uint16_t)g_key_repeat;
            }
            g16_3c6a = 300;
            return (uint16_t)g_key_repeat;
        case 0x32:
            g_key_hold_count = 0;
            uart1_puts(TXT_H_TEST_BUTTOM);
            return (uint16_t)g_key_repeat;
        case 0x20:
            uart1_puts(TXT_HOLD_NETLINK);
            g_key_hold_count = 0;
            g8_3c64++;
            sprintf_ram(text_buf, TXT_LSCOUNTER, g8_3c64);
            uart1_puts(text_buf);
            if (g8_3c64 <= 6) {
                return (uint16_t)g_key_repeat;
            }
            g8_3c64 = 0;
            if (g_ui_page != PAGE_NETLINK && g_ui_page != PAGE_WPS_BUTTON && g8_093a == 0) {
                menu_netlink();
            } else if (g_ui_page != PAGE_NETLINK && g_ui_page != PAGE_WPS_BUTTON && g8_093a != 0) {
                menu_scroll_message_once();
            }
            g_menu_exit = 1;
            return (uint16_t)g_key_repeat;
        case 1:
            uart1_puts(TXT_HOLD_MODESELECT);
            g_key_hold_count = 0;
            menu_key_hold(1);
            return (uint16_t)g_key_repeat;
        default:
            g_key_repeat = 0;
            g_link_flags &= ~1u;
            break;
        }
    } else if (g_ui_page == PAGE_STANDBY && g_ui_page == PAGE_STANDBY) {
        if (g_key_code != 16 && g_key_code != 2) {
            return (uint16_t)g_key_repeat;
        }
        g_ui_page = g8_3ab3;
        g16_37fc = 0;
        g_sleep_countdown = 0xfffffffful;
        standby_control(0);
    }
    return (uint16_t)g_key_repeat;
}

/* 0x023c14 */
void button_ext_hold(void)
{
    uart1_puts(TXT_BTNEXTANDHOLDHANDLER);
    if (g_key_code == 1) {
        g_key_repeat = 157;
        g_link_flags |= 1;
        g_key_hold_count = 0;
        return;
    }
    g_key_repeat = 0;
}
