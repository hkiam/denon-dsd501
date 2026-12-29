/*
 * nowplaying.c -- Titel-, Status- und WLAN-Listen des Moduls.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x017124 -- XML-Statusseite des Moduls auswerten */
void parse_now_playing(uint16_t xml, uint16_t len)
{
    uint16_t v0, v2, i, v26;
    volatile struct { uint8_t buf6[4], buf10[18]; } loc __attribute__((aligned(2)));

    fill_bytes(ADDR(loc.buf6), 0, 4);
    if (STR_EQ_N(xml + 4, TXT_VIEW_ID_MSG, 15) && (g_source == 8 || g_source == 1 || g_source == 2 ||
        g_source == 3 || g_source == 4)) {
        for (i = 4; i < len + 19; i++) {
            if (TEXT_AT(i + xml, "t id=\"l") && MEM8(i + xml + 10) == '0') {
                g_xml_text_start = i + 13;
            }
            if (TEXT_AT(i + xml, "</") && g_xml_text_start != 0) {
                g_xml_text_end = i - 1;
                v2 = g_xml_text_start;
                v0 = 0;
                while ((int16_t)v2 <= (int16_t)g_xml_text_end) {
                    MEM8(text_buf + v0) = MEM8(v2 + xml);
                    v2++;
                    v0++;
                }
                MEM8(text_buf + v0) = 0;
                g_xml_text_start = 0;
                g_xml_text_end = 0;
                uart1_puts(TXT_LINE0);
                uart1_puts(text_buf);
                uart1_puts(TXT_CRLF);
                if ((g_ui_page == PAGE_UPDATE_INFO || g_ui_page == PAGE_UPDATE_RUN) &&
                    STR_EQ(text_buf, TXT_NETWORK_PROBLEM)) {
                    g_net_state = 6;
                    copy_bytes(text_buf, TXT_Q_CONNCTION_ERROR, 23);
                    g_update_error = 3;
                    g_update_state = 5;
                }
                if ((STR_EQ(text_buf, TXT_CONNECTION_DOWN) || STR_EQ(text_buf, TXT_SERVER_DISCONNECTED) ||
                    STR_EQ(text_buf, TXT_SERVER_ERROR) || STR_EQ(text_buf, TXT_NETWORK_PROBLEM)) &&
                    SOURCE_IS_NETWORK()) {
                    uart1_puts(TXT_GG);
                    g_connection_lost = 1;
                    g_display_text_shown = 0;
                    g_screen_timer = 4000;
                    g_buffering = 0;
                    g8_3812 = 0;
                    if (SOURCE_IS_NETWORK()) {
                        g_stream_running = 0;
                        g_play_state = 2;
                        ui_refresh(0x49, 1);
                    }
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                }
                if (STR_EQ(text_buf, TXT_NO_DEVICE)) {
                    g8_0a75 = 1;
                    ui_refresh(0x4f, 1);
                    g_screen_timer = 4000;
                }
            }
        }
    }
    for (i = 4; i < len + 4; i++) {
        if (TEXT_AT(i + xml, "id=\"ar") && MEM8(i + xml + 12) == '<') {
            uart1_puts(TXT_NO_ARTIST);
            if (g_source == SRC_AIRPLAY) {
                g16_20d0 = 0;
                g16_1dd0 = 0;
            }
        }
        if (TEXT_AT(i + xml, "id=\"re")) {
            if (MEM8(i + xml + 12) == 'r') {
                g8_0a69 = 2;
            } else if (MEM8(i + xml + 12) == 'e') {
                g8_0a69 = 0;
            } else if (MEM8(i + xml + 12) == 't') {
                g8_0a69 = 1;
            }
            ui_refresh(0x4c, 1);
        }
        if (TEXT_AT(i + xml, "id=\"sh")) {
            if (MEM8(i + xml + 13) == 'e') {
                g8_0a6a = 0;
            } else if (MEM8(i + xml + 13) == 't') {
                g8_0a6a = 1;
            }
            ui_refresh(0x4d, 1);
        }
        if (TEXT_AT(i + xml, "id=\"bi")) {
            g_xml_bitrate_start = i + 13;
        }
        if (TEXT_AT(i + xml, "</") && g_xml_bitrate_start != 0) {
            g_xml_bitrate_end = i - 1;
            str_clear(0x1ac8);
            v2 = g_xml_bitrate_start;
            v0 = 0;
            while ((int16_t)v2 <= (int16_t)g_xml_bitrate_end) {
                MEM8(80 + v0 + 6776) = MEM8(v2 + xml);
                v2++;
                v0++;
            }
            g_xml_bitrate_start = 0;
            g_xml_bitrate_end = 0;
            if (g_source != SRC_AUX) {
                ui_refresh(0x50, 1);
            } else {
                str_clear(0x1ac8);
            }
        }
        if (SOURCE_IS_NETWORK()) {
            if (TEXT_AT(i + xml, "id=\"buf")) {
                g_xml_buffer_start = i + 30;
            }
            if (TEXT_AT(i + xml, "</") && g_xml_buffer_start != 0) {
                g_xml_buffer_end = i - 1;
                v2 = g_xml_buffer_start;
                v0 = 0;
                while ((int16_t)v2 <= (int16_t)g_xml_buffer_end) {
                    loc.buf6[v0] = MEM8(v2 + xml);
                    v2++;
                    v0++;
                }
                uart1_puts(TXT_BUFLVL);
                uart1_puts(ADDR(loc.buf6));
                uart1_puts(TXT_CRLF);
                if (STR_EQ(ADDR(loc.buf6), TXT_100)) {
                    g_buffering = 0;
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                } else {
                    g_buffering = 1;
                    g_anim_frame = 0;
                }
                g_xml_buffer_start = 0;
                g_xml_buffer_end = 0;
            }
        }
        if (TEXT_AT(i + xml, "n id=\"p")) {
            g_xml_text_start = i + 12;
        }
        if (TEXT_AT(i + xml, "</") && g_xml_text_start != 0) {
            g_xml_text_end = i - 1;
            fill_bytes(ADDR(loc.buf10), 0, 10);
            v2 = g_xml_text_start;
            v0 = 0;
            while ((int16_t)v2 <= (int16_t)g_xml_text_end) {
                loc.buf10[v0] = MEM8(v2 + xml);
                v2++;
                v0++;
            }
            g_xml_text_start = 0;
            g_xml_text_end = 0;
            if (strlen_(ADDR(loc.buf10)) == 4) {
                if (!SOURCE_IS_NETWORK()) {
                    goto L_017894;
                }
                if (g_net_link_a == 0 && g_net_link_b == 0) {
                    g_play_state = 2;
                    g_screen_timer = 4000;
                    if (g8_37e7 == 1) {
                        g8_37e7 = 0;
                    }
                    g_stream_running = 0;
                } else {
L_017894: ;
                    g_play_state = 1;
                }
            } else if (g_source == SRC_IPOD && g_ipod_docked != 1) {
                g_play_state = 2;
                g16_3ab6 = 0xffffu;
            } else if (STR_EQ(ADDR(loc.buf10), TXT_PAUSE)) {
                g_play_state = 0;
                g_screen_timer = 4000;
                if (g8_37e7 == 1) {
                    g8_37e7 = 0;
                }
                g_scroll_pos = 0;
                v26 = g_source;
                if (v26 != 7) {
                    if ((int16_t)v26 <= 7) {
                        if (v26 - 1 > 2) {
                            goto L_0179a0;
                        }
                        goto L_017906;
                    }
                    if (v26 == 8) {
                        goto L_017906;
                    }
                } else {
                    g_stream_running = 0;
                    goto L_0179a0;
L_017906: ;
                    g_stream_running = 0;
                }
            } else if (STR_EQ(ADDR(loc.buf10), TXT_EMPTY)) {
                g_play_state = 2;
                g_screen_timer = 4000;
                if (g8_37e7 == 1) {
                    g8_37e7 = 0;
                }
                g_stream_running = 0;
                switch ((uint16_t)g_source) {
                case 7:
                    g_stream_running = 0;
                    g_scroll_pos = 0;
                    break;
                case 1:
                case 2:
                case 3:
                case 8:
                    g_stream_running = 0;
                    if (g_net_link_a != 0 && g_net_link_b != 0) {
                        g_scroll_pos = 0;
                    }
                    break;
                case 6:
                    g_stream_running = 0;
                    g_scroll_pos = 0;
                    break;
                case 0:
                    g_scroll_pos = 0;
                    break;
                default:
                    g_scroll_pos = 0;
                    break;
                }
            }
L_0179a0: ;
            if (g_play_state == 2) {
                set_status_led(0);
            }
            ui_refresh(0x49, 1);
        }
    }
}

/* 0x0179c6 */
void str_clear(uint16_t str)
{
    uint16_t v0, i;

    v0 = strlen_(str);
    for (i = 0; (int16_t)i < (int16_t)v0; i++) {
        MEM8(i + str) = 0;
    }
}

/* 0x0179f4 -- WLAN-Liste des Moduls auswerten */
void parse_wifi_list(uint16_t xml, uint16_t len)
{
    uint16_t i;
    volatile struct { uint8_t buf[34]; } loc __attribute__((aligned(2)));

    for (i = 0; i < len; i++) {
        if (g8_18ec == 0) {
            MEM8(g8_190b + 6381u) = MEM8(i + xml);
            g8_190b++;
            if (MEM8(i + xml) == '>') {
                g8_18ec = 255;
                g8_190b = 0;
                g8_193e = 0;
                if (STR_EQ_N(TXT_SSID_D417, 0x18ed, 6)) {
                    g8_18ec = 1;
                } else if (STR_EQ_N(TXT_QUALITY, 0x18ed, 9)) {
                    g8_18ec = 2;
                } else if (STR_EQ_N(TXT_SUPPORTED, 0x18ed, 5)) {
                    g8_18ec = 3;
                } else if (STR_EQ_N(TXT_BSS_LIST, 0x18ed, 5)) {
                    g8_190b = 0;
                    g8_193e = 0;
                    g_menu_wps_item = 0;
                    g8_36fa = 1;
                }
            }
        } else if (MEM8(i + xml) == '<') {
            if (g8_193e != 0 && (g8_18ec == 1 || g8_18ec == 2 || g8_18ec == 3)) {
                fill_bytes(ADDR(loc.buf), 0, 30);
                strncpy_(ADDR(loc.buf), 0x190c, g8_193e);
                uart1_puts(ADDR(loc.buf));
                uart1_puts(TXT_CRLF);
                if (g8_18ec == 1) {
                    strcpy_(0x20dc, ADDR(loc.buf));
                }
                if (g8_18ec == 2) {
                    if (g8_193e == 1) {
                        g8_210e = loc.buf[0] + 208u;
                    } else if (g8_193e == 2) {
                        g8_210e = loc.buf[0] * 10u + loc.buf[1] - 16;
                    } else if (g8_193e == 3) {
                        g8_210e = 100;
                    }
                }
                if (g8_18ec == 3 && STR_EQ(ADDR(loc.buf), TXT_TRUE)) {
                    strcpy_(g8_3729 * 73u + 0x2bd2, 0x20dc);
                    MEM8(50 + g8_3729 * 73u + 0x2bd2) = g8_210e;
                    g8_3729++;
                }
            }
            g8_18ec = 0;
            i--;
        } else if (MEM8(i + xml) > 0x20) {
            MEM8(g8_193e + 6412u) = MEM8(i + xml);
            g8_193e++;
        }
    }
}

/* 0x017c00 */
void usb_autoplay_start(void)
{
    g16_380e = 800;
    uart1_puts(TXT_USBAUTOPLAYSTART);
    g_text_x = 128 - oled_text_width(WTXT_LOADING + g_language * 24u) >> 1;
    if (oled_text_width(WTXT_LOADING + g_language * 24u) > 128) {
        g_text_x = 0;
    }
    oled_draw_text(wstrlen(WTXT_LOADING + g_language * 24u), WTXT_LOADING + g_language * 24u, g_text_x, 0, 0, 0);
    reg_write(0x30, 0x35, 0x31);
    delay(60000u);
    reg_write(REG_DRC, 0x9a, 0);
    reg_write(REG_DRC, 1, 0);
    reg_write(REG_DRC, 0x1e, 0);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    delay(60000u);
    uart1_puts(TXT_REG_WR_72);
    reg_write(REG_DRC, 0x27, 0);
    g8_0a6e = 0;
}
