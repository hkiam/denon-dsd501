/*
 * rtc_menu.c -- Uhr und RTC-Einstellung.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x027926 */
void menu_clock(void)
{
    uint16_t v0, t0;

    uart1_puts(TXT_ENTER_CLOCK_MENU);
    v0 = 0;
    ui_set_page(PAGE_CLOCK);
    g_clock_menu_item = 0;
    g8_36ef = 1;
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    memset_(0xa7c, 0, 256);
    while (g_unit_on == 1) {
        if (g8_36ef != 0) {
            draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
            draw_clock_menu_item(0);
            g8_36ef = 0;
            v0 = 0;
        }
        if (oled_text_width(0xa7c) + 14 > 128 && g_clock_menu_item != 5 && (g_tick_flags & 0x100) != 0) {
            v0++;
            draw_clock_menu_item(v0);
            t0 = v0;
            if (t0 > oled_text_width(0xa7c) + 15) {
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

/* 0x0279fc */
void menu_clock_summer_time_mode(void)
{
    uint16_t v0, t0, t1;

    ui_set_page(PAGE_CLOCK_1);
    g_clock_submenu_item = 0;
    g8_36f0 = 1;
    v0 = 0;
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    while (g_unit_on == 1) {
        if (g8_36f0 != 0) {
            if (g_clock_submenu_item == 0) {
                g_scroll_text = 4520;
            } else if (g_clock_submenu_item == 1) {
                g_scroll_text = 4590;
            }
            memset_(0xa7c, 0, 256);
            t0 = wstrlen(g_scroll_text);
            memcpy_(0xa7c, g_scroll_text, t0 + t0);
            draw_clock_submenu_text(0);
            g8_36f0 = 0;
            v0 = 0;
        }
        if (oled_text_width(0xa7c) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
            v0++;
            draw_clock_submenu_text(v0);
            t1 = v0;
            if (t1 > oled_text_width(0xa7c) + 15) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page != PAGE_MESSAGE) {
                ui_set_page(PAGE_CLOCK);
                g_menu_exit = 0;
            }
            g8_36ef = 1;
            break;
        }
    }
}

/* 0x027ae8 */
void menu_clock_time_zone(void)
{
    uint16_t v0, v4;

    v4 = 0;
    v0 = 0;
    ui_set_page(PAGE_CLOCK_2);
    g_time_zone_item = 0;
    g8_36f1 = 1;
    while (g_unit_on == 1) {
        if (g8_36f1 != 0) {
            v4 = draw_time_zone_item(0);
            g8_36f1 = 0;
            v0 = 0;
        }
        if ((int16_t)(v4 + 14) > 128 && (g_tick_flags & 0x100) != 0) {
            v0++;
            draw_time_zone_item(v0);
            if ((int16_t)(v4 + 15) < (int16_t)v0) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page != PAGE_MESSAGE) {
                ui_set_page(PAGE_CLOCK);
                g_menu_exit = 0;
            }
            g8_36ef = 1;
            break;
        }
    }
}

/* 0x027b86 */
void menu_clock_format(void)
{
    uint16_t v0, v4;

    v4 = 0;
    v0 = 0;
    ui_set_page(PAGE_CLOCK_3);
    g_summer_time_item = 0;
    g8_36f2 = 1;
    while (g_unit_on == 1) {
        if (g8_36f2 != 0) {
            v4 = draw_summer_time_item(0);
            g8_36f2 = 0;
            v0 = 0;
        }
        if ((int16_t)(v4 + 14) > 128 && (g_tick_flags & 0x100) != 0) {
            v0++;
            draw_summer_time_item(v0);
            if ((int16_t)(v4 + 15) < (int16_t)v0) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page != PAGE_MESSAGE) {
                ui_set_page(PAGE_CLOCK);
                g_menu_exit = 0;
            }
            g8_36ef = 1;
            break;
        }
    }
}

/* 0x027c24 */
void menu_clock_sync(void)
{
    uint8_t v4;
    uint16_t v0, v2, t5, t6;

    v4 = 0;
    v2 = 0;
    ui_set_page(PAGE_CLOCK_4);
    g_clock_sync_state = 0;
    v2 = oled_text_width(0x15a2);
    v2 = (int16_t)(128 - v2) / (int16_t)2u;
    oled_draw_text(wstrlen(0x15a2), 0x15a2, v2, 0, 0, 0);
    reg_write(REG_NTP, 0x20, time_zone_to_code(g_time_zone));
    reg_write(REG_NTP, 0x22, 0);
    g16_3cb2 = 1200;
    g_anim_timer = 200;
    g_anim_frame = 0;
    v0 = 0;
    while (g_unit_on == 1) {
        if (g16_3cb2 == 0) {
            if (v4 == 0) {
                v4 = 1;
                draw_icon8(0x14, 0x2296, 0x32, 0);
            }
            if (g_clock_sync_state == 0) {
                g16_3cb2 = 600;
                g_clock_sync_state = 2;
                g8_36f3 = 1;
            } else if (g_clock_sync_state == 2) {
                g16_3cb2 = 600;
                g_clock_sync_state = 3;
                g8_36f3 = 1;
            } else if (g_clock_sync_state == 3) {
                g_menu_exit = 1;
            } else if (g_clock_sync_state == 1) {
                g16_3cb2 = 1000;
                g_clock_sync_state = 4;
            } else if (g_clock_sync_state == 4) {
                g_menu_exit = 1;
            }
        }
        if (v4 == 0 && g_anim_timer == 0 && g_clock_sync_state != 1) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if (g8_36f3 != 0) {
            draw_clock_sync_result();
            g8_36f3 = 0;
        }
        if (g_clock_sync_state == 2) {
            if (oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) + 14 > 128 &&
                (g_tick_flags & 0x100) != 0) {
                v0++;
                oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                               WTXT_CONNECTION_FAILED + g_language * 50u, 0, 0, v0, 0);
                t5 = v0;
                if (t5 > oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) + 15) {
                    v0 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
        } else if (g_clock_sync_state == 3 && oled_text_width(0xd2e) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
            v0++;
            oled_draw_text(wstrlen(0xd2e), 0xd2e, 0, 0, v0, 0);
            t6 = v0;
            if (t6 > oled_text_width(0xd2e) + 15) {
                v0 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page != PAGE_MESSAGE) {
                ui_set_page(PAGE_CLOCK);
                g_menu_exit = 0;
            }
            g8_36ef = 1;
            draw_icon8(0x14, 0x2296, 0x32, 0);
            break;
        }
    }
}

/* 0x027e74 */
void rtc_get_time(void)
{
    ui_set_page(PAGE_TIME);
    g_time_setting_item = 0;
    g8_36f4 = 1;
    rtc_read(3, 2);
    g_set_minute = (g8_3bff & 0x0fu) + ((int16_t)(g8_3bff & 0x70u) >> 4) * 10u;
    g_set_hour = (g8_3c00 & 0x0fu) + ((int16_t)(g8_3c00 & 0x30u) >> 4) * 10u;
    if ((int8_t)g_set_hour > 11) {
        g8_3cb4 = 1;
    } else {
        g8_3cb4 = 0;
    }
    sprintf_ram(text_buf, TXT_GET_RTC_TIME, (int8_t)g_set_hour, (int8_t)g_set_minute);
    uart1_puts(text_buf);
    while (g_unit_on == 1) {
        if (g8_36f4 == 1 && g16_3cb8 == 0) {
            draw_time_setting();
            g8_36f4 = 0;
            if (g_time_setting_item == 2) {
                g16_3cb8 = 600;
                g8_36f4 = 1;
                g_time_setting_item = 3;
            } else if (g_time_setting_item == 3) {
                g_menu_exit = 1;
            }
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page != PAGE_MESSAGE) {
                ui_set_page(PAGE_MENU);
            }
            g8_36ef = 1;
            break;
        }
    }
}

/* 0x027f6c */
uint16_t time_zone_to_offset(uint8_t zone)
{
    uint16_t v0;

    v0 = 0;
    if (zone * 1u <= 24) {
        switch (zone * 1u) {
        case 0:
            v0 = 12;
            return v0;
        case 1:
            v0 = 11;
            return v0;
        case 2:
            v0 = 10;
            return v0;
        case 3:
            v0 = 9;
            return v0;
        case 4:
            v0 = 8;
            return v0;
        case 5:
            v0 = 7;
            return v0;
        case 6:
            v0 = 6;
            return v0;
        case 7:
            v0 = 5;
            return v0;
        case 8:
            v0 = 4;
            return v0;
        case 9:
            v0 = 3;
            return v0;
        case 0x0a:
            v0 = 2;
            return v0;
        case 0x0b:
            v0 = 1;
            return v0;
        case 0x0c:
            v0 = 0;
            return v0;
        case 0x0d:
            v0 = 0xffffu;
            return v0;
        case 0x0e:
            v0 = 0xfffeu;
            return v0;
        case 0x0f:
            v0 = 0xfffdu;
            return v0;
        case 0x10:
            v0 = 0xfffcu;
            return v0;
        case 0x11:
            v0 = 0xfffbu;
            return v0;
        case 0x12:
            v0 = 0xfffau;
            return v0;
        case 0x13:
            v0 = 0xfff9u;
            return v0;
        case 0x14:
            v0 = 0xfff8u;
            return v0;
        case 0x15:
            v0 = 0xfff7u;
            return v0;
        case 0x16:
            v0 = 0xfff6u;
            return v0;
        case 0x17:
            v0 = 0xfff5u;
            return v0;
        case 0x18:
            v0 = 0xfff4u;
            break;
        }
    }
    return v0;
}

/* 0x02805e */
uint16_t time_zone_to_code(uint8_t zone)
{
    uint16_t v0;

    v0 = 0;
    if (zone * 1u <= 24) {
        switch (zone * 1u) {
        case 0:
            v0 = 288;
            return (uint16_t)(uint8_t)v0;
        case 1:
            v0 = 31;
            return (uint16_t)(uint8_t)v0;
        case 2:
            v0 = 30;
            return (uint16_t)(uint8_t)v0;
        case 3:
            v0 = 28;
            return (uint16_t)(uint8_t)v0;
        case 4:
            v0 = 27;
            return (uint16_t)(uint8_t)v0;
        case 5:
            v0 = 26;
            return (uint16_t)(uint8_t)v0;
        case 6:
            v0 = 24;
            return (uint16_t)(uint8_t)v0;
        case 7:
            v0 = 21;
            return (uint16_t)(uint8_t)v0;
        case 8:
            v0 = 19;
            return (uint16_t)(uint8_t)v0;
        case 9:
            v0 = 17;
            return (uint16_t)(uint8_t)v0;
        case 0x0a:
            v0 = 16;
            return (uint16_t)(uint8_t)v0;
        case 0x0b:
            v0 = 15;
            return (uint16_t)(uint8_t)v0;
        case 0x0c:
            v0 = 14;
            return (uint16_t)(uint8_t)v0;
        case 0x0d:
            v0 = 13;
            return (uint16_t)(uint8_t)v0;
        case 0x0e:
            v0 = 12;
            return (uint16_t)(uint8_t)v0;
        case 0x0f:
            v0 = 11;
            return (uint16_t)(uint8_t)v0;
        case 0x10:
            v0 = 9;
            return (uint16_t)(uint8_t)v0;
        case 0x11:
            v0 = 8;
            return (uint16_t)(uint8_t)v0;
        case 0x12:
            v0 = 7;
            return (uint16_t)(uint8_t)v0;
        case 0x13:
            v0 = 6;
            return (uint16_t)(uint8_t)v0;
        case 0x14:
            v0 = 5;
            return (uint16_t)(uint8_t)v0;
        case 0x15:
            v0 = 4;
            return (uint16_t)(uint8_t)v0;
        case 0x16:
            v0 = 3;
            return (uint16_t)(uint8_t)v0;
        case 0x17:
            v0 = 2;
            return (uint16_t)(uint8_t)v0;
        case 0x18:
            v0 = 1;
            break;
        }
    }
    return (uint16_t)(uint8_t)v0;
}

/* 0x028152 */
uint16_t rtc_read_clock(void)
{
    rtc_read(2, 3);
    g_rtc_second = (g8_3bff & 0x0fu) + ((int16_t)(g8_3bff & 0x70u) >> 4) * 10u;
    g_rtc_minute = (g8_3c00 & 0x0fu) + ((int16_t)(g8_3c00 & 0x70u) >> 4) * 10u;
    g_rtc_hour = (g8_3c01 & 0x0fu) + ((int16_t)(g8_3c01 & 0x30u) >> 4) * 10u;
    ui_refresh(0x35, 1);
    return (60u - g_rtc_second) * 200;
}
