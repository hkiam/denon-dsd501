/*
 * menu.c -- Menues.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x01a964 */
void menu_main(void)
{
    uint16_t v0, t0;

    v0 = 0;
    uart1_puts(TXT_ENTER_MENU);
    g_menu_main_item = 0;
    ui_set_page(PAGE_MENU);
    g_redraw_menu = 1;
    g_ui_timeout = 300;
    g_menu_exit = 0;
    while (g_unit_on == 1) {
        if (g_ui_timeout == 0) {
            if (g_menu_main_item == 0) {
                menu_show_navigation_hint();
                g_menu_main_item = 1;
                g_redraw_menu = 1;
            }
            g_ui_timeout = 0xffffu;
        }
        if (g_redraw_menu != 0) {
            draw_main_menu_item();
            v0 = 0;
            g_redraw_menu = 0;
        }
        if (g_menu_main_item == 3) {
            if (oled_text_width(0xa7c) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
                v0++;
                oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, v0, 0x0e);
                t0 = v0;
                if (t0 > oled_text_width(0xa7c) + 15) {
                    v0 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
        } else if (g_menu_main_item == 6) {
            if (g_auto_standby == 1) {
                if ((int16_t)(MEM16(SOURCE_NAME(10) + 32 + (int8_t)g_menu_main_item * 36u) + 14) > 128 &&
                    (g_tick_flags & 0x100) != 0) {
                    v0++;
                    oled_draw_text(wstrlen(g16_2510), g16_2510, 0x0e, 0, v0, 0x0e);
                    if ((int16_t)(MEM16(SOURCE_NAME(10) + 32 + (int8_t)g_menu_main_item * 36u) + 15) < (int16_t)v0) {
                        v0 = 0;
                    }
                    g_tick_flags &= ~0x100u;
                }
            } else if ((int16_t)(MEM16(SOURCE_NAME(10) + 32 + (int8_t)g_menu_main_item * 36u) + 14) > 128 &&
                       (g_tick_flags & 0x100) != 0) {
                v0++;
                oled_draw_text(wstrlen(g16_2510), g16_2510, 0x0e, 0, v0, 0x0e);
                if ((int16_t)(MEM16(SOURCE_NAME(10) + 32 + (int8_t)g_menu_main_item * 36u) + 15) < (int16_t)v0) {
                    v0 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
        } else if ((int16_t)(MEM16(SOURCE_NAME(10) + 32 + (int8_t)g_menu_main_item * 36u) + 14) > 128 && g_menu_main_item != 0 &&
                   (g_tick_flags & 0x100) != 0) {
            v0++;
            oled_draw_text(wstrlen(MEM16(SOURCE_NAME(10) + 34 + (int8_t)g_menu_main_item * 36u)),
                           MEM16(SOURCE_NAME(10) + 34 + (int8_t)g_menu_main_item * 36u), 0x0e, 0, v0, 0x0e);
            if ((int16_t)(MEM16(SOURCE_NAME(10) + 32 + (int8_t)g_menu_main_item * 36u) + 15) < (int16_t)v0) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1 && g_ui_page != PAGE_STANDBY) {
            ui_set_page(PAGE_HOME);
            g_menu_exit = 0;
            if (g_display_text_shown != 0) {
                break;
            }
            g_redraw_home = 1;
            break;
        }
    }
}

/* 0x01abbc */
void menu_network(void)
{
    uint16_t v0 = 0, v2, i, v6, v8, t0, t1, t2, t3, t4;
    uint16_t t5, t6, t7, t8, t9, t12;

    v6 = 0;
    v2 = 0;
    uart1_puts(TXT_ENTER_NETWORK_MENU);
    link_request_and_dispatch(0, 0x37);
    link_request_and_dispatch(1, 0x33);
    link_request_and_dispatch(1, REG_IP);
    link_request_and_dispatch(1, 0x3e);
    link_request_and_dispatch(1, 0x3f);
    ui_set_page(PAGE_NETWORK);
    g_network_menu_item = 0;
    g8_36ee = 1;
    while (g_unit_on == 1) {
        if (g8_36ee != 0) {
            switch ((uint16_t)(int8_t)g_network_menu_item) {
            case 0:
                g_scroll_text = 3734;
                v0 = 0x3781;
                break;
            case 1:
                g_scroll_text = 3954;
                v0 = 9634 + (int8_t)g_network_menu_item * 36u;
                break;
            case 2:
                g_scroll_text = 3894;
                v0 = 9634 + (int8_t)g_network_menu_item * 36u;
                break;
            case 3:
                g_scroll_text = 3964;
                v0 = 9634 + (int8_t)g_network_menu_item * 36u;
                break;
            case 4:
                g_scroll_text = 4044;
                v0 = 9634 + (int8_t)g_network_menu_item * 36u;
                break;
            case 5:
                g_scroll_text = 4136;
                v0 = 9634 + (int8_t)g_network_menu_item * 36u;
                break;
            case 6:
                g_scroll_text = g_language * 18u + 0x8ce4u;
                break;
            default:
                break;
            }
            memset_(0xa7c, 0, 256);
            if (g_network_menu_item != 6) {
                t0 = wstrlen(g_scroll_text);
                memcpy_(0xa7c, g_scroll_text, t0 + t0);
                v2 = wstrlen(0xa7c);
                t1 = v2;
                MEM16(t1 + t1 + 2684) = 58;
                t2 = v2 + 1;
                MEM16(t2 + t2 + 2684) = 32;
                if (g_network_menu_item == 1) {
                    if (STR_EQ(v0, TXT_DHCP_ON_E7C0)) {
                        v8 = 0;
                        for (;;) {
                            t5 = g_language * 9u + v8;
                            if (MEM16(WTXT_ON + t5 + t5) == 0) {
                                break;
                            }
                            t3 = v2 + v8 + 2;
                            t4 = g_language * 9u + v8;
                            MEM16(t3 + t3 + 2684) = MEM16(WTXT_ON + t4 + t4);
                            v8++;
                        }
                    } else {
                        v8 = 0;
                        for (;;) {
                            t8 = g_language * 12u + v8;
                            if (MEM16(WTXT_OFF + t8 + t8) == 0) {
                                break;
                            }
                            t6 = v2 + v8 + 2;
                            t7 = g_language * 12u + v8;
                            MEM16(t6 + t6 + 2684) = MEM16(WTXT_OFF + t7 + t7);
                            v8++;
                        }
                    }
                } else {
                    for (i = 0; i < strlen_(v0); i++) {
                        t9 = v2 + i + 2;
                        MEM16(t9 + t9 + 2684) = MEM8(i + v0);
                    }
                }
                MEM16(32 + (int8_t)g_network_menu_item * 36u + 9634) = wstrlen(0xa7c);
            }
            draw_network_menu_text(0);
            g8_36ee = 0;
            v6 = 0;
        }
        if (oled_text_width(0xa7c) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
            v6++;
            draw_network_menu_text(v6);
            t12 = v6;
            if (t12 > oled_text_width(0xa7c) + 15) {
                v6 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                break;
            }
            ui_set_page(PAGE_MENU);
            g_redraw_menu = 1;
            g_menu_exit = 0;
            break;
        }
    }
}

/* 0x01ae96 */
void menu_max_volume(void)
{
    uart1_puts(TXT_ENTER_MAXVOLUME_MENU);
    ui_set_page(PAGE_MAX_VOLUME);
    g8_36f9 = 1;
    g_volume_max_edit = g_volume_max;
    while (g_unit_on == 1) {
        if (g8_36f9 != 0) {
            draw_max_volume_item(g_volume_max_edit);
            g8_36f9 = 0;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                break;
            }
            ui_set_page(PAGE_MENU);
            g_menu_exit = 0;
            g_redraw_menu = 1;
            break;
        }
    }
}

/* 0x01aefc */
void menu_auto_standby(void)
{
    uint16_t v0, t1;

    uart1_puts(TXT_ENTER_AUTOSTANDBY_MENU);
    v0 = 0;
    ui_set_page(PAGE_AUTO_STANDBY);
    g8_3865 = 1;
    if (g_auto_standby == 1) {
        g_auto_standby_item = 0;
    } else {
        g_auto_standby_item = 1;
        goto L_01afb8;
L_01af2e: ;
        if (g8_3865 != 0) {
            g_scroll_text = 0;
            draw_auto_standby_menu_item();
            g8_3865 = 0;
            v0 = 0;
        }
        if (oled_text_width(g_scroll_text) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
            v0++;
            oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0x0e, 0, v0, 0x0e);
            t1 = v0;
            if (t1 > oled_text_width(g_scroll_text) + 15) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                return;
            }
            ui_set_page(PAGE_MENU);
            g_menu_exit = 0;
            g_redraw_menu = 1;
            return;
        }
    }
L_01afb8: ;
    if (g_unit_on == 1) {
        goto L_01af2e;
    }
}

/* 0x01afc4 */
void menu_network_control(void)
{
    uint16_t v0, v2, v4, v6, v8;

    v8 = 0;
    uart1_puts(TXT_ENTER_NETWORKCONTROL_MENU);
    ui_set_page(PAGE_NETWORK_CONTROL);
    g8_3867 = 1;
    if (g_network_control == 1) {
        g_network_control_item = 0;
    } else {
        g_network_control_item = 1;
    }
    v6 = wstrlen(WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u);
    v4 = wstrlen(WTXT_NETWORK_ALWAYS_ON + g_language * 80u);
    v2 = oled_text_width(WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u);
    v0 = oled_text_width(WTXT_NETWORK_ALWAYS_ON + g_language * 80u);
    while (g_unit_on == 1) {
        if (g8_3867 != 0) {
            draw_network_control_menu_item();
            g8_3867 = 0;
            v8 = 0;
        }
        if (g_network_control_item == 1) {
            if ((int16_t)(v2 + 14) > 128 && (g_tick_flags & 0x100) != 0) {
                v8++;
                oled_draw_text(v6, WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u, 0x0e, 0, v8, 0x0e);
                if ((int16_t)(v2 + 15) < (int16_t)v8) {
                    v8 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
        } else if (g_network_control_item == 0 && (int16_t)(v0 + 14) > 128 && (g_tick_flags & 0x100) != 0) {
            v8++;
            oled_draw_text(v4, WTXT_NETWORK_ALWAYS_ON + g_language * 80u, 0x0e, 0, v8, 0x0e);
            if ((int16_t)(v0 + 15) < (int16_t)v8) {
                v8 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                break;
            }
            ui_set_page(PAGE_MENU);
            g_menu_exit = 0;
            g_redraw_menu = 1;
            break;
        }
    }
}

/* 0x01b142 */
void menu_wps(void)
{
    uint8_t v0;
    uint16_t v2, v4, t14;
    volatile struct { uint8_t buf[6]; } loc __attribute__((aligned(2)));

    v4 = 0;
    v2 = 0;
    v0 = 0;
    uart1_puts(TXT_ENTER_WPS_MENU);
    ui_set_page(PAGE_WPS);
    g_menu_wps_item = 0;
    g_text_x = oled_text_width(0x183c);
    if ((int16_t)g_text_x > 128) {
        g_text_x = 0;
    } else {
        g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
    }
    oled_draw_text(wstrlen(0x183c), 0x183c, g_text_x, 0, 0, 0);
    g8_3729 = 0;
    g_ctl_reply0 = 0;
    g_ctl_reply1 = 0;
    reg_write_block(0x68, 2, ctl_reply);
    g_anim_timer = 200;
    g_anim_frame = 0;
    g8_36fa = 0;
    while (g_unit_on == 1) {
        if (v0 == 0 && g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if (g_menu_wps_item == 18 && g_wps_timer == 0) {
            g8_36fa = 1;
        }
        if (g8_36fa != 0) {
            g_scroll_text = 0;
            if (g_menu_wps_item == 15) {
                v0 = 1;
                oled_draw_centered(0x193f);
            } else if (g_menu_wps_item == 16) {
                v0 = 1;
                v4 = 128 - oled_text_width(WTXT_CONNECTED + g_language * 26u) >> 1;
                if (oled_text_width(WTXT_CONNECTED + g_language * 26u) > 128) {
                    v4 = 0;
                }
                g_wps_timer = 1000;
                g_menu_wps_item = 20;
                g_scroll_text = g_language * 26u + 0xb908u;
                oled_draw_text(wstrlen(WTXT_CONNECTED + g_language * 26u), WTXT_CONNECTED + g_language * 26u, v4,
                               0, 0, 0);
            } else if (g_menu_wps_item == 17 && g_wps_timer == 0) {
                v0 = 1;
                g_wps_timer = 1000;
                v4 = 128 - oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) >> 1;
                if (oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) > 128) {
                    v4 = 0;
                    menu_scroll_text(g_language * 50u + 0xba0cu);
                    g_wps_timer = 0;
                } else {
                    oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                                   WTXT_CONNECTION_FAILED + g_language * 50u, v4, 0, 0, 0);
                }
                g_menu_wps_item = 18;
                g_scroll_text = g_language * 50u + 0xba0cu;
            } else if (g_menu_wps_item == 18 && g_wps_timer == 0) {
                g_wps_timer = 600;
                v0 = 1;
                v4 = 128 - oled_text_width(0xd2e) >> 1;
                if (oled_text_width(0xd2e) > 128) {
                    v4 = 0;
                    menu_scroll_text(g16_0d2e);
                    g_wps_timer = 0;
                } else {
                    oled_draw_text(wstrlen(0xd2e), 0xd2e, v4, 0, 0, 0);
                }
                g_menu_wps_item = 19;
                g8_36fa = 1;
                g_scroll_text = 3374;
            } else {
                draw_icon16_invert(0x0e, 0xd4e6u, 0, 0, 0);
                if ((uint16_t)(int8_t)g_menu_wps_item == (uint16_t)g8_3729) {
                    g_scroll_text = 5038;
                    oled_draw_text(wstrlen(0x13ae), 0x13ae, 0x0e, 0, 0, 0x0e);
                } else if ((uint16_t)(int8_t)g_menu_wps_item == g8_3729 + 1u) {
                    oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0,
                                   0x0e);
                } else {
                    oled_draw_text_ram(strlen_((int8_t)g_menu_wps_item * 73u + 0x2bd2), (int8_t)g_menu_wps_item * 73u + 0x2bd2,
                                       0x0e, 0, 0, 0x0e);
                }
                v0 = 1;
            }
            if (v0 == 1) {
                draw_icon8(0x14, 0x2296, 0x32, 0);
            }
            g8_36fa = 0;
        }
        if (g_scroll_text != 0 && oled_text_width(g_scroll_text) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
            v2++;
            if (g_scroll_text == 5038) {
                oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0x0e, 0, v2, 0x0e);
            } else {
                oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, v4, 0, v2, 0);
            }
            t14 = v2;
            if (t14 > oled_text_width(g_scroll_text) + 15) {
                v2 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if ((g_menu_wps_item == 19 || g_menu_wps_item == 20) && g_wps_timer == 0) {
            g_wps_timer--;
            ui_set_page(PAGE_MESSAGE);
            uart1_puts(TXT_OUT_MENU);
            g_menu_exit = 1;
        }
        if (g_menu_exit == 1) {
            if (g_ui_page != PAGE_MESSAGE) {
                ui_set_page(PAGE_MENU);
                g_menu_exit = 0;
                g_redraw_menu = 1;
            }
            draw_icon8(0x14, 0x2296, 0x32, 0);
            if (g_menu_wps_item == 16) {
                break;
            }
            if (g_menu_wps_item == 20) {
                break;
            }
            if (g_menu_wps_item == 17) {
                break;
            }
            if (g_menu_wps_item == 18) {
                break;
            }
            if (g_menu_wps_item == 19) {
                break;
            }
            fill_bytes(ADDR(loc.buf), 0, 5);
            loc.buf[0] = 1;
            loc.buf[1] = 0;
            strcat_(ADDR(loc.buf), TXT_OFF);
            reg_write_block(REG_WPS, 4, ADDR(loc.buf));
            uart1_puts(TXT_CANCEL);
            break;
        }
    }
}

/* 0x01b5e8 */
void menu_audyssey_test(void)
{
    uart1_puts(TXT_ENTER_AUDYSSEY_TESTMODE);
    ui_set_page(PAGE_AUDYSSEY_TEST);
    g8_372b = 1;
    g8_372c = 0;
    g_prev_source = g_source;
    if (g_ipod_docked == 1) {
        g_source = 81;
    } else {
        g_source = 80;
    }
    g16_3a52 = 1;
    source_changed();
    oled_draw_text_ram(0x0b, TXT_TEST_MODE_1, 0x1e, 0, 0, 0);
    volume_set(g_volume);
    while (g_unit_on == 1) {
        if (g8_372d != 0) {
            draw_test_mode_item(g8_372c);
            g8_372d = 0;
        }
        if (g8_36d5 != (uint16_t)g_volume) {
            g8_36d5 = g_volume;
            oled_show_volume();
            g16_36f6 = 2000;
        }
        system_poll();
    }
}

/* 0x01b686 */
void menu_show_navigation_hint(void)
{
    uint8_t v0;
    uint16_t v2, t3, t4;

    v2 = 0;
    v0 = g_ui_page;
    g_ui_page = 58;
    while (g_unit_on == 1) {
        if ((g_tick_flags & 0x100) != 0) {
            v2++;
            draw_hint_scroll(wstrlen(WTXT_USE_AND_TO_NAVIGATE + g_language * 92u), g_language * 92u + 0xaabcu,
                             wstrlen(WTXT_TO_SELECT + g_language * 42u), g_language * 42u + 0xae54u, 0, 0, v2);
            t3 = v2;
            t4 = oled_text_width(WTXT_USE_AND_TO_NAVIGATE + g_language * 92u);
            if (t3 > t4 + oled_text_width(WTXT_TO_SELECT + g_language * 42u) + 15) {
                v2 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1 && g_ui_page != PAGE_STANDBY) {
            g_menu_main_item = 0;
            g_ui_page = v0;
            g_redraw_menu = 1;
            g_menu_exit = 0;
            break;
        }
    }
}

/* 0x01b77c */
void menu_scroll_message_once(void)
{
    uint16_t v0, v2, t0;

    v2 = 0;
    v0 = g_ui_page;
    g_ui_page = 58;
    while (g_unit_on == 1) {
        if ((g_tick_flags & 0x100) != 0) {
            v2++;
            oled_draw_text(wstrlen(0x163c), 0x163c, 0, 0, v2, 0);
            t0 = v2;
            if (t0 > oled_text_width(0x163c) + 15) {
                v2 = 0;
                g_menu_exit = 1;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (v0 != 0) {
                ui_set_page(PAGE_MESSAGE);
            } else {
                ui_set_page(PAGE_HOME);
                g_menu_exit = 0;
            }
            if (g_display_text_shown != 0) {
                break;
            }
            g_redraw_home = 1;
            break;
        }
    }
}

/* 0x01b814 -- Text einmal durchlaufen lassen */
void menu_scroll_text(uint16_t text)
{
    uint16_t v0, t0;

    v0 = 0;
    g16_3852 = 0;
    while (g_unit_on == 1) {
        if ((g_tick_flags & 0x100) != 0) {
            v0++;
            oled_draw_text(wstrlen(text), text, 0, 0, v0, 0);
            t0 = v0;
            if (t0 > oled_text_width(text) + 15) {
                v0 = 0;
                g16_3852 = 1;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g16_3852 == 1) {
            g16_3852 = 0;
            break;
        }
    }
}

/* 0x01b87a */
void menu_netlink(void)
{
    uint16_t v0, v2, v4, v6, t0, t1, t7, t9, t13;

    v6 = 0;
    v4 = 0;
    v2 = g_ui_page;
    v0 = 0;
    PIN_LOW(AMP_RESET);
    uart1_puts(TXT_ENTER_NETLINK);
    g_menu_exit = 0;
    ui_set_page(PAGE_NETLINK);
    g_netlink_item = 0;
    reg_write(REG_DRC, 0x9e, 0);
    g_anim_timer = 200;
    g_anim_frame = 0;
    while (g_unit_on == 1) {
        if ((uint16_t)(int8_t)g_netlink_item != v0) {
            v6 = 0;
            v0 = (int8_t)g_netlink_item;
        }
        if (g_netlink_item == 0 && (g_tick_flags & 0x100) != 0) {
            v6++;
            oled_draw_text(wstrlen(0xd62), 0xd62, 0, 0, v6, 0);
            t0 = v6;
            if (t0 > oled_text_width(0xd62) + 15) {
                v6 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        if (g_netlink_item == 1) {
            if ((g_tick_flags & 0x100) != 0) {
                v6++;
                oled_draw_text(wstrlen(0xd90), 0xd90, 0, 0, v6, 0);
                t1 = v6;
                if (t1 > oled_text_width(0xd90) + 15) {
                    v6 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
            if (g8_3868 == 1) {
                v6 = 0;
                g_tick_flags &= ~0x100u;
                g8_3868 = 0;
                g16_386a = 0x5dc0;
            }
            if (g16_386a == 0) {
                g16_386a = 0xffffu;
                reg_write(REG_DRC, 0x9f, 0);
                g_menu_exit = 1;
            }
        } else if (g_netlink_item == 2) {
            if (g8_3868 == 1) {
                g_text_x = oled_text_width(0x15a2);
                g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
                oled_draw_text(wstrlen(0x15a2), 0x15a2, g_text_x, 0, 0, 0);
                g8_3868 = 0;
            }
        } else if (g_netlink_item == 4) {
            if (g8_3868 == 1) {
                v4 = 128 - oled_text_width(WTXT_CONNECTED + g_language * 26u) >> 1;
                if (oled_text_width(WTXT_CONNECTED + g_language * 26u) > 128) {
                    v4 = 0;
                }
                oled_draw_text(wstrlen(WTXT_CONNECTED + g_language * 26u), WTXT_CONNECTED + g_language * 26u, v4,
                               0, 0, 0);
                g8_3868 = 0;
                g16_386a = 600;
                draw_icon8(0x14, 0x2296, 0x32, 0);
            }
            if (oled_text_width(WTXT_CONNECTED + g_language * 26u) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
                v6++;
                oled_draw_text(wstrlen(WTXT_CONNECTED + g_language * 26u), WTXT_CONNECTED + g_language * 26u, 0, 0,
                               v6, 0);
                t7 = v6;
                if (t7 > oled_text_width(WTXT_CONNECTED + g_language * 26u) + 15) {
                    v6 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
        } else if (g_netlink_item == 3 && g16_386a == 1200) {
            v4 = 128 - oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) >> 1;
            if (oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) > 128) {
                v4 = 0;
            }
            if (oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) + 14 > 128) {
                if ((g_tick_flags & 0x100) != 0) {
                    v6++;
                    oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                                   WTXT_CONNECTION_FAILED + g_language * 50u, 0, 0, v6, 0);
                    t9 = v6;
                    if (t9 > oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) + 15) {
                        v6 = 0;
                    }
                    g_tick_flags &= ~0x100u;
                }
            } else {
                oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                               WTXT_CONNECTION_FAILED + g_language * 50u, v4, 0, 0, 0);
            }
        } else if (g_netlink_item == 3 && g16_386a == 600) {
            v4 = 128 - oled_text_width(0xd2e) >> 1;
            if (oled_text_width(0xd2e) > 128) {
                v4 = 0;
            }
            if (oled_text_width(0xd2e) + 14 > 128) {
                if ((g_tick_flags & 0x100) != 0) {
                    v6++;
                    oled_draw_text(wstrlen(0xd2e), 0xd2e, v4, 0, v6, 0);
                    t13 = v6;
                    if (t13 > oled_text_width(0xd2e) + 15) {
                        v6 = 0;
                    }
                    g_tick_flags &= ~0x100u;
                }
            } else {
                oled_draw_text(wstrlen(0xd2e), 0xd2e, v4, 0, 0, 0);
            }
        }
        if (g_anim_timer == 0 && (g_netlink_item == 2 || g_netlink_item == 3)) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if ((g_netlink_item == 4 || g_netlink_item == 3) && g16_386a == 0) {
            g_menu_exit = 1;
        }
        system_poll();
        if (g_menu_exit == 1) {
            draw_icon8(0x14, 0x2296, 0x32, 0);
            amp_init();
            volume_set(g_volume);
            amp_write(AMP1, 2, 0);
            amp_write(AMP2, 2, 0);
            if (v2 != 0) {
                ui_set_page(PAGE_MESSAGE);
            } else {
                ui_set_page(PAGE_HOME);
                g_menu_exit = 0;
            }
            g16_386a = 0xffffu;
            if (g_display_text_shown == 0) {
                g_redraw_home = 1;
            }
            ui_refresh(0x1c, 1);
            ui_refresh(0x11, 1);
            ui_refresh(0x0e, 1);
            ui_refresh(0x23, 1);
            ui_refresh(1, 1);
            ui_refresh(0x14, 1);
            ui_refresh(0x0b, 1);
            ui_refresh(0x59, 1);
            ui_refresh(0x64, 1);
            ui_refresh(0x66, 1);
            ui_refresh(0x68, 1);
            ui_refresh(0x6a, 1);
            ui_refresh(0x6c, 1);
            ui_refresh(0x38, 1);
            ui_refresh(4, 1);
            ui_refresh(0x53, 1);
            ui_refresh(0x58, 1);
            break;
        }
    }
}

/* 0x01bdde */
void menu_wps_button(void)
{
    uint8_t v4;
    uint16_t v0, v2;
    volatile struct { uint8_t buf[6]; } loc __attribute__((aligned(2)));

    fill_bytes(ADDR(loc.buf), 0, 5);
    v4 = 0;
    v2 = g_ui_page;
    v0 = 0;
    uart1_puts(TXT_ENTER_WPS_BTN);
    ui_set_page(PAGE_WPS_BUTTON);
    g_wps_button_state = 0;
    g8_386d = 0;
    g_wps_button_timer = 600;
    oled_draw_text_ram(3, TXT_WPS, 0x32, 0, 0, 0);
    loc.buf[0] = 1;
    loc.buf[1] = 0;
    strcat_(ADDR(loc.buf), TXT_PBC);
    reg_write_block(REG_WPS, 4, ADDR(loc.buf));
    g_anim_timer = 200;
    g_anim_frame = 0;
    while (g_unit_on == 1) {
        if (v4 == 0 && g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if (g_wps_button_state == 0 && g_wps_button_timer == 0) {
            g_wps_button_timer = 0xffffu;
            g_text_x = oled_text_width(0x15a2);
            g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
            oled_draw_text(wstrlen(0x15a2), 0x15a2, g_text_x, 0, 0, 0);
        }
        if (g_wps_button_state == 1) {
            if (g8_386d == 1) {
                v0 = 128 - oled_text_width(WTXT_CONNECTED + g_language * 26u) >> 1;
                if (oled_text_width(WTXT_CONNECTED + g_language * 26u) > 128) {
                    v0 = 0;
                }
                oled_draw_text(wstrlen(WTXT_CONNECTED + g_language * 26u), WTXT_CONNECTED + g_language * 26u, v0,
                               0, 0, 0);
                g8_386d = 0;
                g_wps_button_timer = 600;
                if (v4 == 0) {
                    v4 = 1;
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                }
            }
        } else if (g_wps_button_state == 4 && g_wps_button_timer == 0) {
            if (g8_386d == 1) {
                g8_386d = 0;
                g_wps_button_timer = 600;
                v0 = 128 - oled_text_width(0xd2e) >> 1;
                if (oled_text_width(0xd2e) > 128) {
                    v0 = 0;
                    menu_scroll_text(0xd2e);
                    g_wps_button_timer = 0;
                } else {
                    oled_draw_text(wstrlen(0xd2e), 0xd2e, v0, 0, 0, 0);
                }
            }
            g_wps_button_state = 5;
        } else if (g8_386d == 1 && g_wps_button_timer == 0) {
            uart1_put_hex(TXT_WPSBTNSTATE, (int8_t)g_wps_button_state);
            g8_386d = 0;
            g_wps_button_timer = 1000;
            v0 = 128 - oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) >> 1;
            if (oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) > 128) {
                v0 = 0;
                menu_scroll_text(g_language * 50u + 0xba0cu);
                g_wps_button_timer = 0;
            } else {
                oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                               WTXT_CONNECTION_FAILED + g_language * 50u, v0, 0, 0, 0);
            }
            if (v4 == 0) {
                v4 = 1;
                draw_icon8(0x14, 0x2296, 0x32, 0);
            }
            g_wps_button_state = 4;
            g8_386d = 1;
        }
        if (g_wps_button_timer == 0 && (g_wps_button_state == 1 || g_wps_button_state == 5)) {
            g_ui_page = PAGE_MESSAGE;
            g_menu_exit = 1;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (v2 != 0) {
                ui_set_page(PAGE_MESSAGE);
            } else {
                ui_set_page(PAGE_HOME);
                g_menu_exit = 0;
            }
            if (g_wps_button_state != 1 && g_wps_button_state != 2) {
                loc.buf[0] = 1;
                loc.buf[1] = 0;
                strcat_(ADDR(loc.buf), TXT_OFF);
                reg_write_block(REG_WPS, 4, ADDR(loc.buf));
            }
            g_wps_button_timer = 0xffffu;
            draw_icon8(0x14, 0x2296, 0x32, 0);
            if (g_display_text_shown != 0) {
                break;
            }
            g_redraw_home = 1;
            break;
        }
    }
}

/* 0x01c13a */
void menu_factory_reset(void)
{
    uint16_t v0, t0;

    uart1_puts(TXT_ENTER_FACTORY_RESET_MENU);
    v0 = 0;
    ui_set_page(PAGE_FACTORY_RESET);
    ui_refresh(0x4a, 0);
    g8_3870 = 1;
    g_factory_reset_item = 0;
    while (g_unit_on == 1) {
        if (g8_3870 != 0) {
            draw_factory_reset_item(0);
            g8_3870 = 0;
            v0 = 0;
        }
        if (g_factory_reset_item == 1 && (g_tick_flags & 0x100) != 0) {
            v0++;
            oled_draw_text(wstrlen(0x141c), 0x141c, 0x10, 0, v0, 0x10);
            t0 = v0;
            if (t0 > oled_text_width(0x141c) + 15) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                break;
            }
            ui_set_page(PAGE_MENU);
            g_menu_exit = 0;
            g_redraw_menu = 1;
            break;
        }
    }
}

/* 0x01c1ee */
void menu_language(void)
{
    uint16_t v0, t1;

    v0 = 0;
    uart1_puts(TXT_ENTER_LANGUAGE_MENU);
    ui_set_page(PAGE_LANGUAGE);
    g8_3874 = 1;
    switch ((uint16_t)g_language) {
    case 3:
        g_menu_language_item = 1;
        break;
    case 1:
        g_menu_language_item = 2;
        break;
    case 2:
        g_menu_language_item = 3;
        break;
    default:
        g_menu_language_item = g_language;
        break;
    }
    while (g_unit_on == 1) {
        if (g8_3874 != 0) {
            draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
            draw_language_item(0);
            g8_3874 = 0;
            v0 = 0;
        }
        if (oled_text_width(g_scroll_text) > 128 && (g_tick_flags & 0x100) != 0) {
            v0++;
            oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0x0e, 0, v0, 0x0e);
            t1 = v0;
            if (t1 > oled_text_width(g_scroll_text) + 15) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                break;
            }
            ui_set_page(PAGE_MENU);
            g_menu_exit = 0;
            g_redraw_menu = 1;
            break;
        }
    }
}
