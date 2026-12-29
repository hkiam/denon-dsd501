/*
 * ui_views.c -- Bildschirmseiten.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x01f248 */
void draw_source_name(void)
{
    uint8_t v0;

    if (g_source == SRC_AUX && g8_3c6c == 1) {
        copy_bytes(text_buf, TXT_H_AUX_D7A6, 6);
        v0 = oled_text_width_ram(text_buf);
        v0 = (int16_t)(128u - v0) / (int16_t)2u;
        oled_draw_text_ram(strlen_(text_buf), text_buf, v0, 0, 0, 0);
    } else if (!SOURCE_IS_NETWORK() || g_ui_page == PAGE_STANDBY || g_connection_lost != 1 || g8_3812 != 0) {
        v0 = oled_text_width_ram(SOURCE_NAME(g_source));
        v0 = (int16_t)(128u - v0) / (int16_t)2u;
        oled_draw_text_ram(strlen_(SOURCE_NAME(g_source)), SOURCE_NAME(g_source), v0, 0, 0, 0);
    }
}

/* 0x01f31e */
void oled_show_volume(void)
{
    volatile struct { uint8_t buf[12]; } loc __attribute__((aligned(2)));

    sprintf_ram(ADDR(loc.buf), TXT_VOLUME, g_volume);
    oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x1e, 0, 0, 0);
}

/* 0x01f34c */
void draw_main_menu_item(void)
{
    uint16_t v0, v2, i, t5, t7;

    i = 0;
    v2 = 0;
    v0 = 0;
    if (g_menu_main_item != 0) {
        draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    }
    if ((int8_t)g_menu_main_item * 1u <= 10) {
        switch ((int8_t)g_menu_main_item * 1u) {
        case 0:
            g16_2438 = g_language * 28u + 0x8230u;
            g16_2436 = oled_text_width(WTXT_SETTINGS + g_language * 28u);
            g_text_x = (int16_t)(128 - g16_2436) / (int16_t)2u;
            oled_draw_text(wstrlen(g16_2438), g16_2438, g_text_x, 0, 0, 0);
            return;
        case 4:
            g16_24c8 = g_language * 18u + 0x8348u;
            g16_24c6 = oled_text_width(WTXT_LANGUAGE + g_language * 18u);
            oled_draw_text(wstrlen(g16_24c8), g16_24c8, 0x0e, 0, 0, 0x0e);
            return;
        case 5:
            oled_draw_text(wstrlen(0x1168), 0x1168, 0x0e, 0, 0, 0x0e);
            return;
        case 3:
            g16_24a4 = 4394;
            g16_24a2 = oled_text_width(0x112a);
            memset_(0xa7c, 0, 256);
            t5 = wstrlen(g16_24a4);
            memcpy_(0xa7c, g16_24a4, t5 + t5);
            v2 = wstrlen(0xa7c);
            sprintf_ram(text_buf, TXT_D7B8, g_volume_max);
            v0 = 0x39c8;
            for (i = 0; i < strlen_(v0); i++) {
                t7 = v2 + i;
                MEM16(t7 + t7 + 2684) = MEM8(i + v0);
            }
            oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, 0, 0x0e);
            return;
        case 1:
            g16_245c = g_language * 38u + 0x8578u;
            g16_245a = oled_text_width(WTXT_NETWORK_INFO + g_language * 38u);
            oled_draw_text(wstrlen(g16_245c), g16_245c, 0x0e, 0, 0, 0x0e);
            return;
        case 8:
            g16_2558 = g_language * 20u + 0x86f4u;
            g16_2556 = oled_text_width(WTXT_WPS_PIN + g_language * 20u);
            oled_draw_text_ram(9, TXT_WPS_PIN, 0x0e, 0, 0, 0x0e);
            return;
        case 6:
            if (g_auto_standby == 1) {
                g16_2510 = g_language * 140u + 0x957cu;
                g16_250e = oled_text_width(WTXT_AUTO_STANDBY_ON + g_language * 140u);
            } else {
                g16_2510 = g_language * 140u + 0x95c2u;
                g16_250e = oled_text_width(WTXT_AUTO_STANDBY_OFF + g_language * 140u);
            }
            oled_draw_text(wstrlen(g16_2510), g16_2510, 0x0e, 0, 0, 0x0e);
            return;
        case 2:
            g16_2480 = g_language * 46u + 0x87bcu;
            g16_247e = oled_text_width(WTXT_FIRMWARE_UPDATE + g_language * 46u);
            oled_draw_text(wstrlen(g16_2480), g16_2480, 0x0e, 0, 0, 0x0e);
            return;
        case 9:
            g16_257c = g_language * 66u + 0x8988u;
            g16_257a = oled_text_width(WTXT_FACTORY_RESET + g_language * 66u);
            oled_draw_text(wstrlen(g16_257c), g16_257c, 0x0e, 0, 0, 0x0e);
            return;
        case 0x0a:
            g16_25a0 = g_language * 20u + 0x8c1cu;
            g16_259e = oled_text_width(WTXT_EXIT + g_language * 20u);
            oled_draw_text(wstrlen(g16_25a0), g16_25a0, 0x0e, 0, 0, 0x0e);
            return;
        case 7:
            if (g_network_control != 0) {
                g16_2534 = g_language * 172u + 0x9af4u;
                g16_2532 = oled_text_width(WTXT_NETWORK_CONTROL_ON + g_language * 172u);
            } else {
                g16_2534 = g_language * 172u + 0x9b4au;
                g16_2532 = oled_text_width(WTXT_NETWORK_CONTROL_OFF + g_language * 172u);
            }
            oled_draw_text(wstrlen(g16_2534), g16_2534, 0x0e, 0, 0, 0x0e);
            break;
        }
    }
}

/* 0x01f6c4 */
void draw_network_menu_text(uint16_t arg0)
{
    if (g_network_menu_item == 6) {
        oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0x0e, 0, arg0, 0x0e);
    } else {
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
    }
}

/* 0x01f6fc */
void draw_auto_standby_menu_item(void)
{
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    switch ((uint16_t)(int8_t)g_auto_standby_item) {
    case 0:
        oled_draw_text(wstrlen(0x12e6), 0x12e6, 0x0e, 0, 0, 0x0e);
        g_scroll_text = 4838;
        return;
    case 1:
        oled_draw_text(wstrlen(0x134a), 0x134a, 0x0e, 0, 0, 0x0e);
        g_scroll_text = 4938;
        return;
    case 2:
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
        break;
    default:
        break;
    }
}

/* 0x01f786 */
void draw_network_control_menu_item(void)
{
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    switch ((uint16_t)(int8_t)g_network_control_item) {
    case 0:
        oled_draw_text(wstrlen(WTXT_NETWORK_ALWAYS_ON + g_language * 80u),
                       WTXT_NETWORK_ALWAYS_ON + g_language * 80u, 0x0e, 0, 0, 0x0e);
        return;
    case 1:
        oled_draw_text(wstrlen(WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u),
                       WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u, 0x0e, 0, 0, 0x0e);
        return;
    case 2:
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
        break;
    default:
        break;
    }
}

/* 0x01f848 */
void draw_max_volume_item(uint8_t arg0)
{
    uint8_t t2, t3, t4, t5;
    volatile struct { uint8_t buf0[16], buf16[6]; } loc __attribute__((aligned(2)));

    MEM16(ADDR(loc.buf16)) = 58;
    MEM16(ADDR(loc.buf16) + 2) = 0;
    switch (arg0) {
    case 0x63:
        draw_icon16_invert(0x0e, 0xd526u, 0, 0, 0);
        break;
    case 0x64:
        draw_icon16_invert(0x0e, 0xd506u, 0, 0, 0);
        break;
    default:
        if ((int8_t)arg0 <= 98 && (int8_t)arg0 >= 0) {
            draw_icon16_invert(0x0e, 0xd4e6u, 0, 0, 0);
        }
        break;
    }
    if (arg0 == 100) {
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
    } else {
        oled_draw_text(wstrlen(0x1150), 0x1150, 0x0e, 0, 0, 0x0e);
        sprintf_ram(ADDR(loc.buf0), TXT_D7C9, (int8_t)arg0);
        t2 = oled_text_width(0x1150);
        t3 = t2 + oled_text_width(ADDR(loc.buf16)) + 14;
        t4 = oled_text_width(0x1150);
        t5 = t4 + oled_text_width(ADDR(loc.buf16)) + 14;
        oled_draw_text_ram(strlen_(ADDR(loc.buf0)), ADDR(loc.buf0), t5, 0, 0, t3);
    }
}

/* 0x01f92a */
void draw_test_mode_item(uint8_t arg0)
{
    volatile struct { uint8_t buf[18]; } loc __attribute__((aligned(2)));

    sprintf_ram(ADDR(loc.buf), TXT_TEST_MODE, (int8_t)arg0 + 1u);
    oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x14, 0, 0, 0x0e);
}

/* 0x01f95a */
void draw_clock_menu_item(uint16_t arg0)
{
    uint16_t v0 = 0, v2, v4, i, t0, t1, t2, t3, t4, t6;
    uint16_t t7, t9, t10, t11, t12, t13, t14, t15;
    volatile struct { uint8_t buf[16]; } loc __attribute__((aligned(2)));

    v4 = 0;
    switch ((uint16_t)(int8_t)g_clock_menu_item) {
    case 0:
        if (g_auto_adjust == 1) {
            v0 = g_language * 18u + 0xa918u;
        } else if (g_auto_adjust == 0) {
            v0 = g_language * 24u + 0xa9ccu;
        }
        g_scroll_text = 4474;
        memset_(0xa7c, 0, 256);
        t0 = wstrlen(g_scroll_text);
        memcpy_(0xa7c, g_scroll_text, t0 + t0);
        v4 = wstrlen(0xa7c);
        t1 = v4;
        MEM16(t1 + t1 + 2684) = 40;
        for (i = 0; (int16_t)wstrlen(v0) > (int16_t)i; i++) {
            t2 = v4 + i + 1;
            t3 = i;
            MEM16(t2 + t2 + 2684) = MEM16(t3 + t3 + v0);
        }
        t4 = wstrlen(v0) + v4 + 1;
        MEM16(t4 + t4 + 2684) = 41;
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
        return;
    case 1:
        if (g_time_zone * 1u <= 24) {
            switch (g_time_zone * 1u) {
            case 0:
                copy_bytes(ADDR(loc.buf), TXT_12H, 7);
                break;
            case 1:
                copy_bytes(ADDR(loc.buf), TXT_11H, 7);
                break;
            case 2:
                copy_bytes(ADDR(loc.buf), TXT_10H, 7);
                break;
            case 3:
                copy_bytes(ADDR(loc.buf), TXT_9H, 6);
                break;
            case 4:
                copy_bytes(ADDR(loc.buf), TXT_8H, 6);
                break;
            case 5:
                copy_bytes(ADDR(loc.buf), TXT_7H, 6);
                break;
            case 6:
                copy_bytes(ADDR(loc.buf), TXT_6H, 6);
                break;
            case 7:
                copy_bytes(ADDR(loc.buf), TXT_5H, 6);
                break;
            case 8:
                copy_bytes(ADDR(loc.buf), TXT_4H, 6);
                break;
            case 9:
                copy_bytes(ADDR(loc.buf), TXT_3H, 6);
                break;
            case 0x0a:
                copy_bytes(ADDR(loc.buf), TXT_2H, 6);
                break;
            case 0x0b:
                copy_bytes(ADDR(loc.buf), TXT_1H, 6);
                break;
            case 0x0c:
                copy_bytes(ADDR(loc.buf), TXT_0H, 5);
                break;
            case 0x0d:
                copy_bytes(ADDR(loc.buf), TXT_1H_D82F, 6);
                break;
            case 0x0e:
                copy_bytes(ADDR(loc.buf), TXT_2H_D835, 6);
                break;
            case 0x0f:
                copy_bytes(ADDR(loc.buf), TXT_3H_D83B, 6);
                break;
            case 0x10:
                copy_bytes(ADDR(loc.buf), TXT_4H_D841, 6);
                break;
            case 0x11:
                copy_bytes(ADDR(loc.buf), TXT_5H_D847, 6);
                break;
            case 0x12:
                copy_bytes(ADDR(loc.buf), TXT_6H_D84D, 6);
                break;
            case 0x13:
                copy_bytes(ADDR(loc.buf), TXT_7H_D853, 6);
                break;
            case 0x14:
                copy_bytes(ADDR(loc.buf), TXT_8H_D859, 6);
                break;
            case 0x15:
                copy_bytes(ADDR(loc.buf), TXT_9H_D85F, 6);
                break;
            case 0x16:
                copy_bytes(ADDR(loc.buf), TXT_10H_D865, 7);
                break;
            case 0x17:
                copy_bytes(ADDR(loc.buf), TXT_11H_D86C, 7);
                break;
            case 0x18:
                copy_bytes(ADDR(loc.buf), TXT_12H_D873, 7);
                break;
            }
        }
        g_scroll_text = 4662;
        v2 = ADDR(loc.buf);
        memset_(0xa7c, 0, 256);
        t6 = wstrlen(g_scroll_text);
        memcpy_(0xa7c, g_scroll_text, t6 + t6);
        v4 = wstrlen(0xa7c);
        for (i = 0; i < strlen_(v2); i++) {
            t7 = v4 + i;
            MEM16(t7 + t7 + 2684) = MEM8(i + v2);
        }
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
        return;
    case 2:
        if ((g_model_flags & 3u) == 1) {
            g_scroll_text = 4692;
        } else {
            g_scroll_text = 5256;
        }
        if (g_summer_time == 0) {
            v0 = g_language * 24u + 0xa9ccu;
        } else if (g_summer_time == 1) {
            v0 = g_language * 18u + 0xa918u;
        }
        memset_(0xa7c, 0, 256);
        t9 = wstrlen(g_scroll_text);
        memcpy_(0xa7c, g_scroll_text, t9 + t9);
        v4 = wstrlen(0xa7c);
        t10 = v4;
        MEM16(t10 + t10 + 2684) = 40;
        for (i = 0; (int16_t)wstrlen(v0) > (int16_t)i; i++) {
            t11 = v4 + i + 1;
            t12 = i;
            MEM16(t11 + t11 + 2684) = MEM16(t12 + t12 + v0);
        }
        t13 = wstrlen(v0) + v4 + 1;
        MEM16(t13 + t13 + 2684) = 41;
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
        return;
    case 3:
        g_scroll_text = 4742;
        memset_(0xa7c, 0, 256);
        t14 = wstrlen(g_scroll_text);
        memcpy_(0xa7c, g_scroll_text, t14 + t14);
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
        return;
    case 4:
        g_scroll_text = 4798;
        memset_(0xa7c, 0, 256);
        t15 = wstrlen(g_scroll_text);
        memcpy_(0xa7c, g_scroll_text, t15 + t15);
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
        return;
    case 5:
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
        break;
    default:
        break;
    }
}

/* 0x01fdb8 */
void draw_clock_submenu_text(uint16_t arg0)
{
    if (g_clock_submenu_item == 2) {
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
    } else {
        oled_draw_text(wstrlen(0xa7c), 0xa7c, 0x0e, 0, arg0, 0x0e);
    }
}

/* 0x01fe0a */
uint16_t draw_time_zone_item(uint16_t arg0)
{
    volatile struct { uint8_t buf[106]; } loc __attribute__((aligned(2)));

    if ((int8_t)g_time_zone_item * 1u <= 31) {
        switch ((int8_t)g_time_zone_item * 1u) {
        case 0:
            copy_bytes(ADDR(loc.buf), TXT_12H_MAGADAN_TIME, 19);
            break;
        case 1:
            copy_bytes(ADDR(loc.buf), TXT_11H_VLADIVOSTOK_TIME, 23);
            break;
        case 2:
            copy_bytes(ADDR(loc.buf), TXT_10H_AUSTRALIAN_EASTERN_STANDARD_TIME, 40);
            break;
        case 3:
            copy_bytes(ADDR(loc.buf), TXT_10H_YAKUTSK_TIME, 19);
            break;
        case 4:
            copy_bytes(ADDR(loc.buf), TXT_9H_JAPAN_STANDARD_TIME, 26);
            break;
        case 5:
            copy_bytes(ADDR(loc.buf), TXT_9H_KOREA_STANDARD_TIME, 26);
            break;
        case 6:
            copy_bytes(ADDR(loc.buf), TXT_9H_IRKUTSK_TIME, 19);
            break;
        case 7:
            copy_bytes(ADDR(loc.buf), TXT_8H_CHINESE_STANDARD_TIME, 28);
            break;
        case 8:
            copy_bytes(ADDR(loc.buf), TXT_8H_AUSTRALIAN_WESTERN_STANDARD_TIME, 39);
            break;
        case 9:
            copy_bytes(ADDR(loc.buf), TXT_8H_KRASNOYARSK_TIME, 23);
            break;
        case 0x0a:
            copy_bytes(ADDR(loc.buf), TXT_7H_OMSK_TIME, 16);
            break;
        case 0x0b:
            copy_bytes(ADDR(loc.buf), TXT_6H_YEKATERINBURG_TIME, 25);
            break;
        case 0x0c:
            copy_bytes(ADDR(loc.buf), TXT_5H_D9A9, 4);
            break;
        case 0x0d:
            copy_bytes(ADDR(loc.buf), TXT_4H_MOSCOW_STANDARD_TIME, 27);
            break;
        case 0x0e:
            copy_bytes(ADDR(loc.buf), TXT_3H_KALININGRAD_TIME, 23);
            break;
        case 0x0f:
            copy_bytes(ADDR(loc.buf), TXT_2H_EASTERN_EUROPEAN_TIME, 28);
            break;
        case 0x10:
            copy_bytes(ADDR(loc.buf), TXT_1H_CENTRAL_EUROPEAN_TIME, 28);
            break;
        case 0x11:
            copy_bytes(ADDR(loc.buf), TXT_0H_GREENWICH_MEAN_TIME, 25);
            break;
        case 0x12:
            copy_bytes(ADDR(loc.buf), TXT_0H_WESTERN_EUROPEAN_TIME, 27);
            break;
        case 0x13:
            copy_bytes(ADDR(loc.buf), TXT_1H_DA4B, 4);
            break;
        case 0x14:
            copy_bytes(ADDR(loc.buf), TXT_2H_DA4F, 4);
            break;
        case 0x15:
            copy_bytes(ADDR(loc.buf), TXT_3H_DA53, 4);
            break;
        case 0x16:
            copy_bytes(ADDR(loc.buf), TXT_4H_ATLANTIC_STANDARD_TIME, 29);
            break;
        case 0x17:
            copy_bytes(ADDR(loc.buf), TXT_5H_EASTERN_STANDARD_TIME, 28);
            break;
        case 0x18:
            copy_bytes(ADDR(loc.buf), TXT_6H_CENTRAL_STANDARD_TIME, 28);
            break;
        case 0x19:
            copy_bytes(ADDR(loc.buf), TXT_7H_MOUNTAIN_STANDARD_TIME, 29);
            break;
        case 0x1a:
            copy_bytes(ADDR(loc.buf), TXT_8H_PACIFIC_STANDARD_TIME, 28);
            break;
        case 0x1b:
            copy_bytes(ADDR(loc.buf), TXT_9H_ALASKA_STANDARD_TIME, 27);
            break;
        case 0x1c:
            copy_bytes(ADDR(loc.buf), TXT_10H_HAWAII_ALEUTIAN_STANDARD_TIME, 37);
            break;
        case 0x1d:
            copy_bytes(ADDR(loc.buf), TXT_11H_DB25, 5);
            break;
        case 0x1e:
            copy_bytes(ADDR(loc.buf), TXT_12H_DB2A, 5);
            break;
        case 0x1f:
            copy_bytes(ADDR(loc.buf), TXT_BACK, 5);
            break;
        }
    }
    if (g_time_zone_item == 31) {
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
    } else {
        oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x0e, 0, arg0, 0x0e);
    }
    return oled_text_width_ram(ADDR(loc.buf));
}

/* 0x020040 */
uint16_t draw_summer_time_item(uint16_t arg0)
{
    if (g_summer_time_item == 0) {
        if ((g_model_flags & 3u) == 1) {
            g_scroll_text = 6306;
            oled_draw_text(wstrlen(0x18a2), 0x18a2, 0x0e, 0, arg0, 0x0e);
        } else {
            g_scroll_text = 6134;
            oled_draw_text(wstrlen(0x17f6), 0x17f6, 0x0e, 0, arg0, 0x0e);
        }
    } else if (g_summer_time_item == 1) {
        if ((g_model_flags & 3u) == 1) {
            g_scroll_text = 6244;
            oled_draw_text(wstrlen(0x1864), 0x1864, 0x0e, 0, arg0, 0x0e);
        } else {
            g_scroll_text = 6072;
            oled_draw_text(wstrlen(0x17b8), 0x17b8, 0x0e, 0, arg0, 0x0e);
        }
    } else if (g_summer_time_item == 2) {
        g_scroll_text = g_language * 18u + 0x8ce4u;
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, arg0, 0x0e);
    }
    return oled_text_width(g_scroll_text);
}

/* 0x020114 */
void draw_clock_sync_result(void)
{
    uint16_t v0;

    v0 = 0;
    if (g_clock_sync_state == 1) {
        oled_show_clock(0);
    } else if (g_clock_sync_state == 2) {
        v0 = 128 - oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u) >> 1;
        g_text_x = oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u);
        if (g_text_x > 128) {
            v0 = 0;
        }
        oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                       WTXT_CONNECTION_FAILED + g_language * 50u, v0, 0, 0, 0);
    } else if (g_clock_sync_state == 3) {
        v0 = 128 - oled_text_width(0xd2e) >> 1;
        if (oled_text_width(0xd2e) > 128) {
            v0 = 0;
        }
        oled_draw_text(wstrlen(0xd2e), 0xd2e, v0, 0, 0, 0);
    }
}

/* 0x0201e4 */
void draw_time_setting(void)
{
    if ((int8_t)g_set_hour > 11) {
        g8_3cb4 = 1;
    } else {
        g8_3cb4 = 0;
    }
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    if ((g_model_flags & 3u) == 1) {
        if (g_time_setting_item == 0) {
            if (g8_3cb4 == 0) {
                oled_draw_char(0x61, 0x51, 0, 8, 0);
                oled_draw_char(0x6d, 0x59, 0, 8, 0);
            } else {
                oled_draw_char(0x70, 0x51, 0, 8, 0);
                oled_draw_char(0x6d, 0x59, 0, 8, 0);
            }
            if (g_set_hour == 0) {
                oled_draw_char(0x31, 0x28, 0, 8, 1);
                oled_draw_char(0x32, 0x30, 0, 8, 1);
                oled_draw_char(0x3a, 0x39, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x3d, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x45, 0, 8, 0);
            } else if ((int8_t)g_set_hour <= 12) {
                oled_draw_char((int8_t)g_set_hour / (int16_t)0x0au + 48u, 0x28, 0, 8, 1);
                oled_draw_char((int8_t)g_set_hour % (int16_t)0x0au + 48u, 0x30, 0, 8, 1);
                oled_draw_char(0x3a, 0x39, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x3d, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x45, 0, 8, 0);
            } else {
                if ((int8_t)g_set_hour <= 12) {
                    return;
                }
                oled_draw_char((int16_t)((int8_t)g_set_hour - 12u) / (int16_t)0x0au + 48u, 0x28, 0, 8, 1);
                oled_draw_char((int16_t)((int8_t)g_set_hour - 12u) % (int16_t)0x0au + 48u, 0x30, 0, 8, 1);
                oled_draw_char(0x3a, 0x39, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x3d, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x45, 0, 8, 0);
            }
        } else if (g_time_setting_item == 1) {
            if (g8_3cb4 == 0) {
                oled_draw_char(0x61, 0x51, 0, 8, 0);
                oled_draw_char(0x6d, 0x59, 0, 8, 0);
            } else {
                oled_draw_char(0x70, 0x51, 0, 8, 0);
                oled_draw_char(0x6d, 0x59, 0, 8, 0);
            }
            if (g_set_hour == 0) {
                oled_draw_char(0x31, 0x28, 0, 8, 0);
                oled_draw_char(0x32, 0x30, 0, 8, 0);
                oled_draw_char(0x3a, 0x39, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x3d, 0, 8, 1);
                oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x45, 0, 8, 1);
            } else if ((int8_t)g_set_hour <= 12) {
                oled_draw_char((int8_t)g_set_hour / (int16_t)0x0au + 48u, 0x28, 0, 8, 0);
                oled_draw_char((int8_t)g_set_hour % (int16_t)0x0au + 48u, 0x30, 0, 8, 0);
                oled_draw_char(0x3a, 0x39, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x3d, 0, 8, 1);
                oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x45, 0, 8, 1);
            } else {
                if ((int8_t)g_set_hour <= 12) {
                    return;
                }
                oled_draw_char((int16_t)((int8_t)g_set_hour - 12u) / (int16_t)0x0au + 48u, 0x28, 0, 8, 0);
                oled_draw_char((int16_t)((int8_t)g_set_hour - 12u) % (int16_t)0x0au + 48u, 0x30, 0, 8, 0);
                oled_draw_char(0x3a, 0x39, 0, 8, 0);
                oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x3d, 0, 8, 1);
                oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x45, 0, 8, 1);
            }
        } else {
            if (g_time_setting_item != 2) {
                return;
            }
            oled_draw_text(wstrlen(0x11ee), 0x11ee, 0x0e, 0, 0, 0x0e);
        }
    } else if (g_time_setting_item == 0) {
        oled_draw_char((int8_t)g_set_hour / (int16_t)0x0au + 48u, 0x32, 0, 8, 1);
        oled_draw_char((int8_t)g_set_hour % (int16_t)0x0au + 48u, 0x3a, 0, 8, 1);
        oled_draw_char(0x3a, 0x43, 0, 8, 0);
        oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x47, 0, 8, 0);
        oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x4f, 0, 8, 0);
    } else if (g_time_setting_item == 1) {
        oled_draw_char((int8_t)g_set_hour / (int16_t)0x0au + 48u, 0x32, 0, 8, 0);
        oled_draw_char((int8_t)g_set_hour % (int16_t)0x0au + 48u, 0x3a, 0, 8, 0);
        oled_draw_char(0x3a, 0x43, 0, 8, 0);
        oled_draw_char((int8_t)g_set_minute / (int16_t)0x0au + 48u, 0x47, 0, 8, 1);
        oled_draw_char((int8_t)g_set_minute % (int16_t)0x0au + 48u, 0x4f, 0, 8, 1);
    } else if (g_time_setting_item == 2) {
        oled_draw_text(wstrlen(0x11ee), 0x11ee, 0x0e, 0, 0, 0x0e);
    }
}

/* 0x020672 */
void oled_show_clock(uint8_t arg0)
{
    uint8_t v0, v1;
    volatile struct { uint8_t buf[22]; } loc __attribute__((aligned(2)));

    v1 = g_rtc_hour;
    v0 = g_rtc_minute;
    if (g_summer_time == 1) {
        v1++;
        if (v1 > 23) {
            v1 = 0;
        }
    }
    if ((g_model_flags & 3u) == 1) {
        switch (v1) {
        case 0:
            sprintf_ram(ADDR(loc.buf), TXT_AM, 0x0c, v0);
            oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x28, 0, 0, 0);
            return;
        case 0x0c:
            sprintf_ram(ADDR(loc.buf), TXT_PM, v1, v0);
            oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x28, 0, 0, 0);
            return;
        default:
            sprintf_ram(ADDR(loc.buf), TXT_PM, v1 - 12u, v0);
            oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x28, 0, 0, 0);
            return;
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 0x0a:
        case 0x0b:
            sprintf_ram(ADDR(loc.buf), TXT_AM, v1, v0);
            oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x28, 0, 0, 0);
            break;
        }
    } else {
        sprintf_ram(ADDR(loc.buf), TXT_DB4A, v1, v0);
        oled_draw_text_ram(strlen_(ADDR(loc.buf)), ADDR(loc.buf), 0x32, 0, 0, 0);
    }
}

/* 0x02079a */
void draw_factory_reset_item(uint16_t arg0)
{
    uint16_t i;

    i = 0;
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    if (g_factory_reset_item == 0) {
        oled_draw_text(wstrlen(WTXT_CANCEL + g_language * 20u), WTXT_CANCEL + g_language * 20u, 0x0e, 0, 0, 0x0e);
    } else if (g_factory_reset_item == 1) {
        oled_draw_text(wstrlen(0x141c), 0x141c, 0x10, 0, 0, 0x10);
    } else if (g_factory_reset_item == 2) {
        oled_clear();
        oled_draw_text(wstrlen(0x15c0), 0x15c0, 0x0a, 0, 0, 0);
        for (i = 0; (int16_t)i <= 19; i++) {
            delay(60000u);
        }
        oled_draw_text(wstrlen(0x15ea), 0x15ea, 0x0a, 0, 0, 0);
        reg_write(0x28, 0x24, 0x21);
        for (i = 0; (int16_t)i <= 19; i++) {
            delay(60000u);
        }
        rtc_write(2, 0);
        rtc_write(3, 0);
        rtc_write(4, 0);
        delay(60000u);
        for (i = 0; (int16_t)i <= 19; i++) {
            delay(60000u);
        }
        system_power_off(0, 0);
        delay(60000u);
        mcu_reset();
    }
}

/* 0x0208c0 */
void draw_language_item(uint16_t arg0)
{
    if ((int8_t)g_menu_language_item * 1u <= 10) {
        switch ((int8_t)g_menu_language_item * 1u) {
        case 0:
            g_scroll_text = 5296;
            break;
        case 1:
            g_scroll_text = 5372;
            break;
        case 2:
            g_scroll_text = 5320;
            break;
        case 3:
            g_scroll_text = 5350;
            break;
        case 4:
            g_scroll_text = 5392;
            break;
        case 5:
            g_scroll_text = 5418;
            break;
        case 6:
            g_scroll_text = 5440;
            break;
        case 7:
            g_scroll_text = 5472;
            break;
        case 8:
            g_scroll_text = 5492;
            break;
        case 9:
            g_scroll_text = 5516;
            break;
        case 0x0a:
            g_scroll_text = g_language * 18u + 0x8ce4u;
            break;
        }
    }
    oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0x0e, 0, arg0, 0x0e);
}

/* 0x020960 */
void draw_fw_update_item(void)
{
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    switch ((uint16_t)(int8_t)g_fw_update_item) {
    case 0:
        oled_draw_text(wstrlen(WTXT_CHECK_FOR_UPDATE + g_language * 46u), WTXT_CHECK_FOR_UPDATE + g_language * 46u,
                       0x0e, 0, 0, 0x0e);
        g_scroll_text = g_language * 46u + 0x8d98u;
        return;
    case 1:
        oled_draw_text(wstrlen(WTXT_BACK + g_language * 18u), WTXT_BACK + g_language * 18u, 0x0e, 0, 0, 0x0e);
        break;
    default:
        break;
    }
}

/* 0x0209fc */
void draw_update_run_item(void)
{
    if (g_update_run_item != 0) {
        draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    }
    switch ((uint16_t)(int8_t)g_update_run_item) {
    case 0:
        oled_draw_text(wstrlen(0xc94), 0xc94, 2, 0, 0, 2);
        g_scroll_text = 3220;
        return;
    case 1:
        oled_draw_text(wstrlen(0xcc8), 0xcc8, 0x0e, 0, 0, 0x0e);
        g_scroll_text = 3272;
        return;
    case 2:
        oled_draw_text(wstrlen(0xcfc), 0xcfc, 0x0e, 0, 0, 0x0e);
        g_scroll_text = 3324;
        return;
    case 3:
        oled_draw_text_ram(0x0a, TXT_UP_TO_DATE, 0, 0, 0, 0);
        draw_icon16(0x0e, 0x2256, 0x64, 0, 0x64);
        draw_icon16(0x0e, 0x2276, 0x72, 0, 0x72);
        break;
    default:
        break;
    }
}

/* 0x020aa8 */
void draw_update_info_item(void)
{
    if (g_update_info_item != 255) {
        draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    }
    switch ((uint16_t)g_update_info_item) {
    case 0:
        oled_draw_text(wstrlen(0xcc8), 0xcc8, 0x0e, 0, 0, 0x0e);
        return;
    case 1:
        oled_draw_text(wstrlen(0xcfc), 0xcfc, 0x0e, 0, 0, 0x0e);
        return;
    case 0xff:
        oled_draw_text(wstrlen(0x10d6), 0x10d6, 0, 0, 0, 0);
        break;
    default:
        break;
    }
}

/* 0x020b14 */
uint16_t oled_text_width_ram(uint16_t text)
{
    uint8_t v2;
    uint16_t v0, v4, v6, v8, j, i, t0;

    v0 = 0;
    v6 = text;
    v4 = 8742;
    v8 = strlen_(text);
    for (i = 0; (int16_t)i < (int16_t)v8; i++) {
        if (g8_3829 == 0) {
            v4 = (MEM8(v6) << 4) + 8230u;
        } else {
            t0 = MEM8(v6);
            extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
            v4 = 0x38be;
        }
        for (j = 7; (int16_t)j > 0; j--) {
            if (MEM8(j + v4) != 0) {
                break;
            }
            if (MEM8(j + v4 + 8) != 0) {
                break;
            }
        }
        if (MEM8(v6) == 0x20) {
            v2 = 4;
        } else {
            v2 = j + 1;
        }
        v2 += 2;
        v0 = v2 + v0;
        v6++;
    }
    return v0;
}

/* 0x020bd6 */
uint16_t oled_text_width(uint16_t text)
{
    uint8_t v2;
    uint16_t v0, v4, v6, v8, v10, j, i, t0, t1;

    v0 = 0;
    v8 = text;
    v6 = 8742;
    v4 = 0x38be;
    for (i = 0; (int16_t)i <= 254; i++) {
        if (MEM16(v8) == 0) {
            break;
        }
        v8 += 2;
    }
    v10 = i;
    v8 = text;
    for (i = 0; (int16_t)i < (int16_t)v10; i++) {
        if (MEM16(v8) <= 254) {
            if (g8_3829 == 0) {
                if (MEM16(v8) <= 127) {
                    v6 = (MEM16(v8) << 4) + 8230;
                } else {
                    v6 = (MEM16(v8) << 4) + 6695;
                }
            } else {
                t0 = MEM16(v8);
                extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
                v6 = 0x38be;
            }
            for (j = 7; (int16_t)j > 0; j--) {
                if (MEM8(j + v6) != 0 || MEM8(j + v6 + 8) != 0) {
                    goto L_020cec;
                }
            }
        } else {
            t1 = MEM16(v8);
            extflash_read(t1 << 5, t1 >> 11, 0x20, 0);
            for (j = 15; (int16_t)j > 0; j--) {
                if (MEM8(j + v4) != 0) {
                    break;
                }
                if (MEM8(j + v4 + 16) != 0) {
                    break;
                }
            }
        }
L_020cec: ;
        if (MEM16(v8) == 32) {
            v2 = 4;
        } else {
            v2 = j + 1;
        }
        v2 += 2;
        v0 = v2 + v0;
        v8 += 2;
    }
    return v0;
}

/* 0x020d28 -- Symbol mit 16 Zeilen aus dem Flash zeichnen */
void draw_icon16(uint16_t width, uint16_t bitmap, uint8_t x, uint8_t fixed, uint8_t clear_to)
{
    uint16_t v0, i, t0;
    volatile struct { uint8_t buf[308]; } loc __attribute__((aligned(2)));

    fill_bytes(ADDR(loc.buf), 0, 300);
    v0 = bitmap;
    for (i = 0; i < width; i++) {
        t0 = i;
        MEM16(t0 + t0 + ADDR(loc.buf)) = MEM8(i + v0) | (MEM8(i + v0 + 16) << 8);
    }
    oled_draw_bitmap16(ADDR(loc.buf), x, fixed, width, clear_to);
}

/* 0x020d8a */
void draw_icon16_invert(uint16_t width, uint16_t bitmap, uint8_t x, uint8_t fixed, uint8_t clear_to)
{
    uint16_t v0, i, t0;
    volatile struct { uint8_t buf[308]; } loc __attribute__((aligned(2)));

    fill_bytes(ADDR(loc.buf), 0, 300);
    v0 = bitmap;
    for (i = 0; i < width; i++) {
        t0 = i;
        MEM16(t0 + t0 + ADDR(loc.buf)) = MEM8(i + v0) | (MEM8(i + v0 + 16) << 8);
    }
    oled_draw_bitmap16_invert(ADDR(loc.buf), x, fixed, width, clear_to);
}

/* 0x020dec */
void draw_progress_dots(uint8_t count)
{
    uint16_t i;

    for (i = 0; count > (int16_t)i; i++) {
        if (i == 5) {
            draw_icon8(0x14, 0x2296, 0x32, 0);
        } else {
            draw_icon8(4, 0xd68eu, (i << 2) + 50, 0);
        }
    }
}

/* 0x020e26 -- Symbol mit 8 Zeilen aus dem Flash zeichnen */
void draw_icon8(uint16_t width, uint16_t bitmap, uint8_t x, uint8_t fixed)
{
    uint16_t v0, i;
    volatile struct { uint8_t buf[156]; } loc __attribute__((aligned(2)));

    fill_bytes(ADDR(loc.buf), 0, 150);
    v0 = bitmap;
    for (i = 0; i < width; i++) {
        loc.buf[i] = MEM8(i + v0);
    }
    oled_draw_bitmap8(ADDR(loc.buf), x, fixed, width);
}

/* 0x020e70 -- Zwei Texte hintereinander als Lauftext */
void draw_text_pair_scroll(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3, uint8_t arg4, uint8_t arg5, uint16_t arg6)
{
    uint8_t v0;
    uint16_t v2, v4, v6, v8, v10, v12, j, k, i, t0;
    uint16_t t1, t2, t3, t4, t5, t6, t7;
    volatile struct { uint8_t buf26[300], buf326[32]; } loc __attribute__((aligned(2)));

    v12 = 0;
    v10 = 0;
    v8 = arg1;
    v6 = 8742;
    v4 = 0x38be;
    fill_bytes(ADDR(loc.buf26), 0, 300);
    v2 = 0;
    if ((int16_t)arg6 <= 14) {
        arg6 = 0;
    } else {
        arg6 -= 15;
    }
    v2 = arg0 + arg2;
    if (arg0 != 0) {
        v2++;
    }
    if (arg2 != 0) {
        v2 += 2;
    }
    for (i = 0; i < v2; i++) {
        fill_bytes(ADDR(loc.buf326), 0, 20);
        v0 = 0;
        if (i == 0) {
            v6 = 0xd466u;
        } else if (i == arg0 + 1) {
            extflash_read(0x400, 0, 0x10, 0);
            v6 = 0x38be;
            v8 = arg3;
        } else if (i == arg0 + 2) {
            v6 = 0xd486u;
        } else if (MEM16(v8) <= 254) {
            if (g8_3829 == 0) {
                v6 = (MEM16(v8) << 4) + 8230;
            } else {
                t0 = MEM16(v8);
                extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
                v6 = 0x38be;
            }
        } else {
            t1 = MEM16(v8);
            extflash_read(t1 << 5, t1 >> 11, 0x20, 0);
            v4 = 0x38be;
        }
        if (i == 0 || i == arg0 + 2) {
            for (j = 15; (int16_t)j > 0; j--) {
                if (MEM8(j + v6) != 0 || MEM8(j + v6 + 16) != 0) {
                    goto L_021034;
                }
            }
        } else if (MEM16(v8) <= 254 || i == arg0 + 1) {
            for (j = 7; (int16_t)j > 0; j--) {
                if (MEM8(j + v6) != 0 || MEM8(j + v6 + 8) != 0) {
                    goto L_021034;
                }
            }
        } else {
            for (j = 15; (int16_t)j > 0; j--) {
                if (MEM8(j + v4) != 0) {
                    break;
                }
                if (MEM8(j + v4 + 16) != 0) {
                    break;
                }
            }
        }
L_021034: ;
        if (i == arg0 + 1) {
            v0 = 7;
        } else if (MEM16(v8) == 32) {
            v0 = 4;
        } else {
            v0 = j + 1;
        }
        v0 += 2;
        if ((int16_t)arg6 > 0) {
            arg6 -= v0;
            if (arg6 == 0) {
                v10 = 1;
            }
        } else {
            if (v10 != 0) {
                v10 = 0;
            }
            if (i == 0 || i == arg0 + 2) {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t2 = v12 + k;
                    MEM16(t2 + t2 + ADDR(loc.buf26)) = MEM8(k + v6) | (MEM8(k + v6 + 16) << 8);
                }
            } else if (MEM16(v8) <= 254 || i == arg0 + 1) {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t3 = v12 + k;
                    MEM16(t3 + t3 + ADDR(loc.buf26)) = MEM8(k + v6) | (MEM8(k + v6 + 8) << 8);
                }
            } else {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t4 = v12 + k;
                    MEM16(t4 + t4 + ADDR(loc.buf26)) = MEM8(k + v4) | (MEM8(k + v4 + 16) << 8);
                }
            }
            v12 += v0;
        }
        if ((int16_t)arg6 < 0 || v10 == 1) {
            if (v10 == 1) {
                arg6 = v0;
            } else {
                arg6 += v0;
            }
            if (i == 0 || i == arg0 + 2) {
                for (k = 0; (int16_t)(v0 - arg6 - 2) > (int16_t)k; k++) {
                    t5 = v12 + k;
                    MEM16(t5 + t5 + ADDR(loc.buf26)) = MEM8(k + arg6 + v6) | (MEM8(k + arg6 + v6 + 16) << 8);
                }
            } else if (MEM16(v8) <= 254 || i == arg0 + 1) {
                for (k = 0; (int16_t)(v0 - arg6 - 2) > (int16_t)k; k++) {
                    t6 = v12 + k;
                    MEM16(t6 + t6 + ADDR(loc.buf26)) = MEM8(k + arg6 + v6) | (MEM8(k + arg6 + v6 + 8) << 8);
                }
            } else {
                for (k = 0; (int16_t)(v0 - arg6 - 2) > (int16_t)k; k++) {
                    t7 = v12 + k;
                    MEM16(t7 + t7 + ADDR(loc.buf26)) = MEM8(k + arg6 + v4) | (MEM8(k + arg6 + v4 + 16) << 8);
                }
            }
            v12 += v0 - arg6;
            arg6 = 0;
            v10 = 0;
        }
        if (i != 0 && i != arg0 + 1 && i != arg0 + 2) {
            v8 += 2;
        }
        if ((int16_t)v12 > 130) {
            break;
        }
    }
    oled_draw_bitmap16(ADDR(loc.buf26), arg4, arg5, v12, 0);
}

/* 0x021304 */
void draw_hint_scroll(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3, uint8_t arg4, uint8_t arg5, uint16_t arg6)
{
    uint8_t v0;
    uint16_t v2, v4, v6, v8, v10, v12, j, k, i, t0;
    uint16_t t1, t2, t3, t4, t5, t6, t7;
    volatile struct { uint8_t buf26[301], buf327[33]; } loc __attribute__((aligned(2)));

    v12 = 0;
    v10 = 0;
    v8 = arg1;
    v6 = 8742;
    v4 = 0x38be;
    fill_bytes(ADDR(loc.buf26), 0, 300);
    v2 = 0;
    loc.buf26[300] = 0;
    if ((int16_t)arg6 <= 14) {
        arg6 = 0;
    } else {
        arg6 -= 15;
    }
    v2 = arg0 + arg2;
    if (arg0 != 0) {
        v2++;
    }
    if (arg2 != 0) {
        v2 += 2;
    }
    for (i = 0; i < v2; i++) {
        fill_bytes(ADDR(loc.buf327), 0, 20);
        v0 = 0;
        if (i == arg0 || i == arg0 + 2) {
            extflash_read(0x400, 0, 0x10, 0);
            v6 = 0x38be;
            v8 = arg3;
        } else if (i == arg0 + 1) {
            v6 = 0xd64eu;
        } else if (MEM16(v8) <= 254) {
            if (g8_3829 == 0) {
                v6 = (MEM16(v8) << 4) + 8230;
            } else {
                t0 = MEM16(v8);
                extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
                v6 = 0x38be;
            }
        } else {
            t1 = MEM16(v8);
            extflash_read(t1 << 5, t1 >> 11, 0x20, 0);
            v4 = 0x38be;
        }
        if (i == arg0 + 1) {
            for (j = 31; (int16_t)j > 0; j--) {
                if (MEM8(j + v6) != 0 || MEM8(j + v6 + 32) != 0) {
                    goto L_0214ce;
                }
            }
        } else if (MEM16(v8) <= 254 || i == arg0 || i == arg0 + 2) {
            for (j = 7; (int16_t)j > 0; j--) {
                if (MEM8(j + v6) != 0 || MEM8(j + v6 + 8) != 0) {
                    goto L_0214ce;
                }
            }
        } else {
            for (j = 15; (int16_t)j > 0; j--) {
                if (MEM8(j + v4) != 0) {
                    break;
                }
                if (MEM8(j + v4 + 16) != 0) {
                    break;
                }
            }
        }
L_0214ce: ;
        if (i == arg0) {
            v0 = 3;
        } else if (i == arg0 + 2) {
            v0 = 4;
        } else if (MEM16(v8) == 32) {
            v0 = 4;
        } else {
            v0 = j + 1;
        }
        v0 += 2;
        if ((int16_t)arg6 > 0) {
            arg6 -= v0;
            if (arg6 == 0) {
                v10 = 1;
            }
        } else {
            if (v10 != 0) {
                v10 = 0;
            }
            if (i == arg0 + 1) {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t2 = v12 + k;
                    MEM16(t2 + t2 + ADDR(loc.buf26)) = MEM8(k + v6) | (MEM8(k + v6 + 32) << 8);
                }
            } else if (MEM16(v8) <= 254 || i == arg0 || i == arg0 + 2) {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t3 = v12 + k;
                    MEM16(t3 + t3 + ADDR(loc.buf26)) = MEM8(k + v6) | (MEM8(k + v6 + 8) << 8);
                }
            } else {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t4 = v12 + k;
                    MEM16(t4 + t4 + ADDR(loc.buf26)) = MEM8(k + v4) | (MEM8(k + v4 + 16) << 8);
                }
            }
            v12 += v0;
        }
        if ((int16_t)arg6 < 0 || v10 == 1) {
            if (v10 == 1) {
                arg6 = v0;
            } else {
                arg6 += v0;
            }
            if (i == arg0 + 1) {
                for (k = 0; (int16_t)(v0 - arg6 - 2) > (int16_t)k; k++) {
                    t5 = v12 + k;
                    MEM16(t5 + t5 + ADDR(loc.buf26)) = MEM8(k + arg6 + v6) | (MEM8(k + arg6 + v6 + 32) << 8);
                }
            } else if (MEM16(v8) <= 254 || i == arg0 || i == arg0 + 2) {
                for (k = 0; (int16_t)(v0 - arg6 - 2) > (int16_t)k; k++) {
                    t6 = v12 + k;
                    MEM16(t6 + t6 + ADDR(loc.buf26)) = MEM8(k + arg6 + v6) | (MEM8(k + arg6 + v6 + 8) << 8);
                }
            } else {
                for (k = 0; (int16_t)(v0 - arg6 - 2) > (int16_t)k; k++) {
                    t7 = v12 + k;
                    MEM16(t7 + t7 + ADDR(loc.buf26)) = MEM8(k + arg6 + v4) | (MEM8(k + arg6 + v4 + 16) << 8);
                }
            }
            v12 += v0 - arg6;
            arg6 = 0;
            v10 = 0;
        }
        if (i != arg0 && i != arg0 + 2) {
            v8 += 2;
        }
        if ((int16_t)v12 > 130) {
            break;
        }
    }
    oled_draw_bitmap16(ADDR(loc.buf26), arg4, arg5, v12, 0);
}

/* 0x0217a8 */
void utf8_to_utf16(uint16_t len, uint16_t src, uint16_t dst)
{
    uint16_t v2, v4, i;

    v4 = src;
    v2 = dst;
    for (i = 0; i < len; i++) {
        if ((int8_t)MEM8(v4) >= 0) {
            MEM16(v2) = MEM8(v4) & 0x7fu;
            v4++;
        } else if ((MEM8(v4) & 0xe0u) == 0xc0) {
            MEM16(v2) = ((MEM8(v4) & 0x1fu) << 6) | (MEM8(v4 + 1) & 0x3fu);
            v4 += 2;
            i++;
        } else if ((MEM8(v4) & 0xf0u) == 0xe0) {
            MEM16(v2) = (((MEM8(v4) & 0x0fu) << 12) | ((MEM8(v4 + 1) & 0x3fu) << 6)) | (MEM8(v4 + 2) & 0x3fu);
            v4 += 3;
            i += 2;
        }
        v2 += 2;
    }
    MEM16(v2) = 0;
}

/* 0x02189a */
uint16_t wstrlen(uint16_t text)
{
    uint16_t v0, v2;

    v2 = 0;
    v0 = text;
    while (MEM16(v0) != 0) {
        v0 += 2;
        v2++;
    }
    return v2;
}

/* 0x0218be */
void oled_draw_text(uint16_t len, uint16_t text, uint8_t x, uint8_t y, uint16_t scroll, uint16_t clear_to)
{
    uint8_t v0;
    uint16_t v2, v4, v6, v8, v10, j, k, i, t0, t1;
    uint16_t t2, t3, t4, t5;
    volatile struct { uint8_t buf24[300], buf324[30]; } loc __attribute__((aligned(2)));

    v10 = 0;
    v8 = 0;
    v6 = text;
    v4 = 8742;
    v2 = 0x38be;
    fill_bytes(ADDR(loc.buf24), 0, 300);
    if ((int16_t)scroll <= 14) {
        scroll = 0;
    } else {
        scroll -= 15;
    }
    for (i = 0; i < len; i++) {
        fill_bytes(ADDR(loc.buf324), 0, 20);
        v0 = 0;
        if (MEM16(v6) <= 254) {
            if (g8_3829 == 0) {
                if (MEM16(v6) <= 127) {
                    v4 = (MEM16(v6) << 4) + 8230;
                } else {
                    v4 = (MEM16(v6) << 4) + 6695;
                }
            } else {
                t0 = MEM16(v6);
                extflash_read(t0 << 5, t0 >> 11, 0x10, 0);
                v4 = 0x38be;
            }
        } else {
            t1 = MEM16(v6);
            extflash_read(t1 << 5, t1 >> 11, 0x20, 0);
            v2 = 0x38be;
        }
        if (MEM16(v6) <= 254) {
            for (j = 7; (int16_t)j > 0; j--) {
                if (MEM8(j + v4) != 0 || MEM8(j + v4 + 8) != 0) {
                    goto L_0219f4;
                }
            }
        } else {
            for (j = 15; (int16_t)j > 0; j--) {
                if (MEM8(j + v2) != 0) {
                    break;
                }
                if (MEM8(j + v2 + 16) != 0) {
                    break;
                }
            }
        }
L_0219f4: ;
        if (MEM16(v6) == 32) {
            v0 = 4;
        } else {
            v0 = j + 1;
        }
        v0 += 2;
        if ((int16_t)scroll > 0) {
            scroll -= v0;
            if (scroll == 0) {
                v8 = 1;
            }
        } else {
            if (v8 != 0) {
                v8 = 0;
            }
            if (MEM16(v6) <= 254) {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t2 = v10 + k;
                    MEM16(t2 + t2 + ADDR(loc.buf24)) = MEM8(k + v4) | (MEM8(k + v4 + 8) << 8);
                }
            } else {
                for (k = 0; (int16_t)(v0 - 2u) > (int16_t)k; k++) {
                    t3 = v10 + k;
                    MEM16(t3 + t3 + ADDR(loc.buf24)) = MEM8(k + v2) | (MEM8(k + v2 + 16) << 8);
                }
            }
            v10 += v0;
        }
        if ((int16_t)scroll < 0 || v8 == 1) {
            if (v8 == 1) {
                scroll = v0;
            } else {
                scroll += v0;
            }
            if (MEM16(v6) <= 254) {
                for (k = 0; (int16_t)(v0 - scroll - 2) > (int16_t)k; k++) {
                    t4 = v10 + k;
                    MEM16(t4 + t4 + ADDR(loc.buf24)) = MEM8(k + scroll + v4) | (MEM8(k + scroll + v4 + 8) << 8);
                }
            } else {
                for (k = 0; (int16_t)(v0 - scroll - 2) > (int16_t)k; k++) {
                    t5 = v10 + k;
                    MEM16(t5 + t5 + ADDR(loc.buf24)) = MEM8(k + scroll + v2) | (MEM8(k + scroll + v2 + 16) << 8);
                }
            }
            v10 += v0 - scroll;
            scroll = 0;
            v8 = 0;
        }
        v6 += 2;
        if ((int16_t)v10 > 130) {
            break;
        }
    }
    oled_draw_bitmap16(ADDR(loc.buf24), x, y, v10, clear_to);
}
