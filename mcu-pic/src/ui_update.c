/*
 * ui_update.c -- Zyklische Anzeigeaktualisierung.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x0105ac -- Anzeigebereich w0 aktualisieren; w1 wirkt nur bei 0x60 */
void ui_refresh(uint8_t area, uint8_t value)
{
    uint8_t v0;
    uint16_t j, i, v22, v26;
    uint32_t t2, t7;

    memset_(sys_cmd, 0, 260);
    if (area * 1u - 1 <= 111) {
        switch (area * 1u) {
        case 0x36:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x37;
            if (g_net_link_a == 0 && g_net_link_b == 0) {
                goto L_0106f0;
            }
            if (g8_093b == 0) {
                g_sys_cmd3 = 1;
            } else {
L_0106f0: ;
                g_sys_cmd3 = 0;
            }
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            /* fallthrough */
        case 1:
            g_sys_cmd0 = 7;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 2;
            g_sys_cmd3 = g_volume;
            g8_0965 = g_volume;
            g8_0966 = 0;
            if (g_volume_max == 99 || g_volume_max == 0) {
                g8_0967 = 0;
            } else {
                g8_0967 = 1;
            }
            g8_0968 = g_volume_max;
            reg_write_block(REG_SYS_COMMAND, 8, sys_cmd);
            return;
        case 4:
            switch ((uint16_t)g_source) {
            case 6:
                g_sys_cmd0 = 0x0a;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 0x0b;
                copy_bytes(sys_cmd + 4, TXT_AIRPLAY, 8);
                reg_write_block(REG_SYS_COMMAND, 0x0b, sys_cmd);
                return;
            case 0:
                g_sys_cmd0 = strlen_(source_names) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 0;
                strcpy_(sys_cmd + 4, source_names);
                reg_write_block(REG_SYS_COMMAND, strlen_(source_names) + 4, sys_cmd);
                return;
            case 5:
                g_sys_cmd0 = strlen_(SOURCE_NAME(SRC_AUX)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 1;
                strcpy_(sys_cmd + 4, SOURCE_NAME(SRC_AUX));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(SRC_AUX)) + 4, sys_cmd);
                return;
            case 8:
                g_sys_cmd0 = strlen_(SOURCE_NAME(8)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 2;
                strcpy_(sys_cmd + 4, SOURCE_NAME(8));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(8)) + 4, sys_cmd);
                return;
            case 1:
                g_sys_cmd0 = strlen_(SOURCE_NAME(1)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 3;
                strcpy_(sys_cmd + 4, SOURCE_NAME(1));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(1)) + 4, sys_cmd);
                return;
            case 2:
                g_sys_cmd0 = strlen_(SOURCE_NAME(2)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 4;
                strcpy_(sys_cmd + 4, SOURCE_NAME(2));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(2)) + 4, sys_cmd);
                return;
            case 3:
                g_sys_cmd0 = strlen_(SOURCE_NAME(3)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 5;
                strcpy_(sys_cmd + 4, SOURCE_NAME(3));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(3)) + 4, sys_cmd);
                return;
            case 7:
                g_sys_cmd0 = strlen_(SOURCE_NAME(7)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 9;
                strcpy_(sys_cmd + 4, SOURCE_NAME(7));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(7)) + 4, sys_cmd);
                return;
            case 4:
                g_sys_cmd0 = strlen_(SOURCE_NAME(4)) + 3;
                g_sys_cmd1 = 0;
                g_sys_cmd2 = 5;
                g_sys_cmd3 = 0x0a;
                strcpy_(sys_cmd + 4, SOURCE_NAME(4));
                reg_write_block(REG_SYS_COMMAND, strlen_(SOURCE_NAME(4)) + 4, sys_cmd);
                return;
            default:
                break;
            }
            break;
        case 0x0b:
            i = 0;
            str_clear(sys_cmd);
            g_sys_cmd0 = 0xc2;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x0c;
            for (i = 0; (int16_t)i <= 11; i++) {
                t2 = (uint32_t)(int16_t)i * (uint32_t)1u;
                v22 = t2;
                if (U32(v22, (uint16_t)(t2 >> 16)) <= 0x0bul) {
                    switch (v22) {
                    case 0:
                        copy_bytes((i << 4) + 2404, TXT_AIRPLAY_BC87, 8);
                        break;
                    case 1:
                        strcpy_((i << 4) + 2404, source_names);
                        break;
                    case 2:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(1));
                        break;
                    case 3:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(2));
                        break;
                    case 4:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(3));
                        break;
                    case 5:
                        copy_bytes((i << 4) + 2404, 0xbc8fu, 9);
                        break;
                    case 6:
                        copy_bytes((i << 4) + 2404, 0xbc8fu, 9);
                        break;
                    case 7:
                        copy_bytes((i << 4) + 2404, 0xbc8fu, 9);
                        break;
                    case 8:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(4));
                        break;
                    case 9:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(8));
                        break;
                    case 0x0a:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(SRC_AUX));
                        break;
                    case 0x0b:
                        strcpy_((i << 4) + 2404, SOURCE_NAME(7));
                        break;
                    }
                }
            }
            reg_write_block(REG_SYS_COMMAND, 0xc3, sys_cmd);
            return;
        case 0x0e:
            g_sys_cmd0 = 6;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x0f;
            if (g_volume_max == 99) {
                g_sys_cmd3 = 0;
            } else {
                g_sys_cmd3 = 1;
            }
            g8_0965 = g_volume_max;
            g8_0966 = 0;
            g8_0967 = g_volume_max;
            reg_write_block(REG_SYS_COMMAND, 7, sys_cmd);
            return;
        case 0x11:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x12;
            if (g_contrast == 0) {
                g_sys_cmd3 = 0;
            } else if (g_contrast == 255) {
                g_sys_cmd3 = 3;
            } else if (g_contrast == 112) {
                g_sys_cmd3 = 2;
            } else if (g_contrast == 32) {
                g_sys_cmd3 = 1;
            }
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x14:
            t7 = (uint32_t)g_language * (uint32_t)1u;
            v26 = t7;
            if (U32(v26, (uint16_t)(t7 >> 16)) <= 9ul) {
                switch (v26) {
                case 0:
                    g_sys_cmd3 = 0;
                    break;
                case 1:
                    g_sys_cmd3 = 2;
                    break;
                case 2:
                    g_sys_cmd3 = 1;
                    break;
                case 3:
                    g_sys_cmd3 = 3;
                    break;
                case 4:
                    g_sys_cmd3 = 6;
                    break;
                case 5:
                    g_sys_cmd3 = 7;
                    break;
                case 6:
                    g_sys_cmd3 = 4;
                    break;
                case 7:
                    g_sys_cmd3 = 5;
                    break;
                case 8:
                    g_sys_cmd3 = 9;
                    break;
                case 9:
                    g_sys_cmd3 = 8;
                    break;
                }
            }
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x15;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x1c:
            j = 0;
            v0 = strlen_(friendly_name);
            g_sys_cmd0 = v0 + 2u;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x1d;
            for (j = 0; v0 > (int16_t)j; j++) {
                MEM8(sys_cmd + j + 3) = MEM8(friendly_name + j);
            }
            reg_write_block(REG_SYS_COMMAND, v0 + 3u, sys_cmd);
            return;
        case 0x23:
            g_sys_cmd0 = 6;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x24;
            if (g_start_volume > 99) {
                g_sys_cmd3 = 0;
                g8_0965 = 0;
                g8_0966 = 0;
                g8_0967 = 0;
            } else if (g_start_volume <= 99) {
                g_sys_cmd3 = 1;
                g8_0965 = g_start_volume;
                g8_0966 = 0;
                g8_0967 = g_start_volume;
            }
            reg_write_block(REG_SYS_COMMAND, 7, sys_cmd);
            return;
        case 0x38:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x39;
            if (((((uint16_t)g_model_flags >> 2) ^ 1) & 1) != 0) {
                g_sys_cmd3 = 1;
            } else {
                g_sys_cmd3 = 0;
            }
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x44:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x45;
            g_sys_cmd3 = 1;
            switch (g_model_flags & 3u) {
            case 0:
                g8_0965 = 6;
                break;
            case 2:
                g8_0965 = 4;
                break;
            case 1:
                g8_0965 = 1;
                break;
            case 3:
                g8_0965 = 2;
                break;
            default:
                break;
            }
            switch ((uint16_t)g_source) {
            case 0:
                g8_0966 = 2;
                break;
            case 1:
                g8_0966 = 1;
                break;
            case 2:
                g8_0966 = 1;
                break;
            case 3:
                g8_0966 = 1;
                break;
            case 4:
                g8_0966 = 3;
                break;
            case 5:
                g8_0966 = 5;
                break;
            case 6:
                g8_0966 = 0;
                break;
            case 7:
                g8_0966 = 6;
                break;
            case 8:
                g8_0966 = 1;
                break;
            default:
                break;
            }
            g8_0967 = 0;
            switch (g_model_flags & 4u) {
            case 0:
                g8_0968 = 0;
                break;
            case 4:
                g8_0968 = 1;
                break;
            default:
                break;
            }
            reg_write_block(REG_SYS_COMMAND, 8, sys_cmd);
            return;
        case 0x49:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            if (g_source != SRC_AUX) {
                if (g8_383e == 0) {
                    if (g_play_state == 1) {
                        g_sys_cmd3 = 0;
                    } else if (g_play_state == 0) {
                        g_sys_cmd3 = 1;
                    } else if (g_play_state == 2) {
                        g_sys_cmd3 = 2;
                    }
                    uart1_put_hex(TXT_STATE, g_play_state);
                    goto L_010ed8;
                }
                uart1_put_hex(TXT_BLOCK_STATE, g_play_state);
                return;
            }
            if (g_source == SRC_AUX) {
                if (((PORTB >> 8) & 1) == 0) {
                    g_sys_cmd3 = 2;
                    g8_383d = 0;
                } else {
                    g_sys_cmd3 = 0;
                    g8_383d = 1;
                }
            }
L_010ed8: ;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            ui_refresh(0x4f, 1);
            return;
        case 0x4a:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            if (g_ui_page == PAGE_HOME) {
                g_sys_cmd3 = 0;
            } else {
                g_sys_cmd3 = 1;
            }
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x4b:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            g_sys_cmd3 = 0;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x4c:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            g_sys_cmd3 = g8_0a69;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x4d:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            g_sys_cmd3 = g8_0a6a;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x4e:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            g_sys_cmd3 = 0;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x4f:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            if (g_source == SRC_IPOD && g_ipod_docked == 0) {
                copy_bytes(0x964, TXT_NO_CONNECTION, 14);
            } else if (g_source == SRC_IPOD && g_ipod_docked == 2) {
                copy_bytes(0x964, TXT_NOT_SUPPORTED, 14);
            } else if (g_source == 4 && (g_ipod_docked == 0 || g_ipod_docked == 1)) {
                copy_bytes(0x964, TXT_NO_CONNECTION, 14);
            } else if (g_source == 4 && g_ipod_docked == 2 && g8_0a75 == 1) {
                copy_bytes(0x964, TXT_NOT_SUPPORTED, 14);
            } else if (g_source != SRC_AUX) {
                if (g_play_state == 1) {
                    copy_bytes(0x964, TXT_NOW_PLAYING, 12);
                } else if (g_play_state == 0) {
                    copy_bytes(0x964, TXT_NOW_PLAYING, 12);
                } else if (g_play_state == 2) {
                    copy_bytes(0x964, TXT_STOP, 5);
                }
            } else if (g_source == SRC_AUX) {
                if (g8_383d == 0) {
                    g8_383d = 0;
                    copy_bytes(0x964, TXT_STOP, 5);
                } else {
                    copy_bytes(0x964, TXT_NOW_PLAYING, 12);
                }
            }
            reg_write_block(REG_SYS_COMMAND, 0x21, sys_cmd);
            return;
        case 0x50:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            strcpy_(0x964, 0x1ac8);
            reg_write_block(REG_SYS_COMMAND, 0x14, sys_cmd);
            return;
        case 0x17:
            g_sys_cmd0 = 4;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x18;
            if (g16_37fc == 0 || g_sleep_countdown == 0ul) {
                g_sys_cmd3 = 0;
            } else {
                g_sys_cmd3 = 1;
            }
            if (g16_37fc == 0) {
                g8_0965 = 0;
            } else if (g_sleep_countdown == 0ul) {
                g8_0965 = 0;
            } else {
                g8_0965 = (uint8_t)divsi3_(g16_3802, g16_3804, 0x2ee0, 0) + 1u;
            }
            reg_write_block(REG_SYS_COMMAND, 5, sys_cmd);
            return;
        case 0x53:
        case 0x54:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x54;
            g_sys_cmd3 = g_amp_mute_flag;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            sprintf_ram(text_buf, TXT_AMP_MUTE_FLAG, g_amp_mute_flag);
            uart1_puts(text_buf);
            return;
        case 0x34:
        case 0x35:
            g_sys_cmd0 = 6;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x35;
            if (g_auto_adjust == 1) {
                g_sys_cmd3 = 0;
            } else if (g_auto_adjust == 0) {
                g_sys_cmd3 = 1;
            }
            g8_0965 = g_rtc_hour;
            g8_0966 = g_rtc_minute;
            if (g_summer_time == 0) {
                g8_0967 = 0;
            } else if (g_summer_time == 1) {
                g8_0967 = 1;
            }
            reg_write_block(REG_SYS_COMMAND, 7, sys_cmd);
            return;
        case 0x57:
        case 0x58:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x58;
            g_sys_cmd3 = g_time_zone + 38u;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x59:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = area;
            g_sys_cmd3 = 1;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x63:
        case 0x64:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x64;
            g_sys_cmd3 = g8_384e;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x60:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x60;
            g_sys_cmd3 = value;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x65:
        case 0x66:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x66;
            g_sys_cmd3 = g_network_control;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x67:
        case 0x68:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x68;
            g_sys_cmd3 = g_auto_standby;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x69:
        case 0x6a:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x6a;
            if (g_clock_setup == 2) {
                g_sys_cmd3 = 0;
            } else {
                g_sys_cmd3 = 1;
            }
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x6b:
        case 0x6c:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x6c;
            if (g_language_setup == 2) {
                g_sys_cmd3 = 0;
            } else {
                g_sys_cmd3 = 1;
            }
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x70:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x70;
            g_sys_cmd3 = g_language;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            break;
        default:
            break;
        }
    }
}

/* 0x01133c -- Befehle aus Register 0x40 ausfuehren */
void handle_remote_command(void)
{
    uint8_t v27, v28, v29, v30;
    uint16_t v2 = 0, v6, v8, v18, v20, v22, v24, v38, v40, v44;
    uint16_t v48, v54, t61, t62, t63, t64;
    uint32_t t10, t11, t12, t13, t14, t60;

    v30 = g_rx_data2;
    if (g_rx_data2 * 1u <= 113) {
        switch (g_rx_data2 * 1u) {
        default:
            ui_refresh(g_rx_data2, 0);
            return;
        case 0x1e:
            sys_command_ack(v30);
            str_clear(0x1fce);
            if (g_source == SRC_AUX) {
                return;
            }
            strncpy_(0x1fce, 0x1951, g_rx_data0 - 2u);
            uart1_puts(TXT_TRACK);
            uart1_puts(0x1fce);
            uart1_puts(0xbd30u);
            utf8_to_utf16(strlen_(0x1fce), 0x1fce, 0x1bd2);
            g16_20ce = oled_text_width(0x1bd2);
            g_scroll_pos = 0;
            g16_3716 = 100;
            g16_3718 = 0;
            g8_37e7 = 0;
            g_screen_timer = 4000;
            if (g_connection_lost == 0) {
                g_display_text_shown = 1;
            }
            g8_3812 = 0;
            if (g8_37f2 != 1 || (g_source != SRC_AIRPLAY && g_source != 7)) {
                return;
            }
            g_display_text_shown = 0;
            return;
        case 0x1f:
            sys_command_ack(v30);
            str_clear(0x1ad2);
            if (g_source == SRC_AUX) {
                return;
            }
            strncpy_(0x1ad2, 0x1951, g_rx_data0 - 2u);
            uart1_puts(TXT_ARTIST);
            uart1_puts(0x1ad2);
            uart1_puts(0xbd30u);
            utf8_to_utf16(strlen_(0x1ad2), 0x1ad2, 0x1dd0);
            g16_20d0 = oled_text_width(0x1dd0);
            return;
        case 0:
            sys_command_ack(v30);
            if (g_aux_muted == 1) {
                amp_unmute();
                draw_text_centered(SOURCE_NAME(SRC_AUX), 0, 0, 0);
                g_aux_muted = 0;
            } else if (g_net_muted == 1) {
                amp_unmute();
                g_display_text_shown = 1;
                g_net_muted = 0;
            }
            if (g_rx_data3 > 0x63 || g_volume_max <= 0) {
                return;
            }
            g_volume = g_rx_data3;
            if (g_volume > g_volume_max) {
                g_volume = g_volume_max;
            }
            volume_set(g_volume);
            g8_3a54 = 240u - (int16_t)(g_volume * 240u) / g_volume_max;
            g8_3a55 = (int16_t)(g_volume * 255u) / g_volume_max;
            g8_3a6a = (int16_t)(g_volume * 100u) / g_volume_max;
            if (g_source == SRC_AIRPLAY || g_source == SRC_IPOD || g_source == 81 || g_source == 7) {
                cne_write(REG_REMOTE_COMMAND);
            }
            ui_refresh(1, 1);
            return;
        case 3:
            sys_command_ack(v30);
            v29 = g_rx_data3;
            sprintf_ram(text_buf, TXT_REG240_CMD_SETINPUTSOURCE_0X, v29);
            uart1_puts(text_buf);
            switch ((uint16_t)v29) {
            case 0:
                g_prev_source = g_source;
                if (g_source != SRC_IPOD) {
                    g_redraw_home = 1;
                    g_source = SRC_IPOD;
                    source_changed();
                }
                break;
            case 1:
                g_prev_source = g_source;
                if (g_source != SRC_AUX) {
                    g_redraw_home = 1;
                    g_source = SRC_AUX;
                    source_changed();
                }
                break;
            case 2:
                g_prev_source = g_source;
                if (g_source != 8) {
                    g_redraw_home = 1;
                    g_source = 8;
                    source_changed();
                }
                break;
            case 3:
                g_prev_source = g_source;
                if (g_source != 1) {
                    g_redraw_home = 1;
                    g_source = 1;
                    source_changed();
                }
                break;
            case 4:
                g_prev_source = g_source;
                if (g_source != 2) {
                    g_redraw_home = 1;
                    g_source = 2;
                    source_changed();
                }
                break;
            case 5:
                g_prev_source = g_source;
                if (g_source != 3) {
                    g_redraw_home = 1;
                    g_source = 3;
                    source_changed();
                }
                break;
            case 9:
                g_prev_source = g_source;
                if (g_source != 7) {
                    g_redraw_home = 1;
                    g_source = 7;
                    source_changed();
                }
                break;
            default:
                break;
            }
            if (g_ui_page != PAGE_STANDBY) {
                return;
            }
            g_ui_page = g8_3ab3;
            g16_37fc = 0;
            g_sleep_countdown = 0xfffffffful;
            standby_control(0);
            return;
        case 6:
            v38 = g_rx_data3 - 17u;
            if (v38 <= 15 && (SHL(1, v38 & 0x1f) & 0xe001u) != 0) {
                uart1_put_hex(TXT_PLAY_CMD, g_rx_data3);
                g16_385a = 1;
            }
            sys_command_ack(v30);
            uart1_puts(TXT_COMMAND_SETNETCONTROL);
            t10 = (uint32_t)g_rx_data3 * (uint32_t)1u;
            v40 = t10;
            if (U32(v40, (uint16_t)(t10 >> 16)) > 0x20ul) {
                return;
            }
            switch (v40) {
            case 0:
                reg_write(REG_DRC, 0x25, 0);
                return;
            case 1:
                reg_write(REG_DRC, 0x27, 0);
                return;
            case 2:
                reg_write(REG_DRC, 0x26, 0);
                return;
            case 3:
                reg_write(REG_DRC, 0x28, 0);
                return;
            case 4:
                reg_write(REG_DRC, 0x29, 0);
                return;
            case 5:
                reg_write(REG_DRC, 0x97, 0);
                return;
            case 6:
                reg_write(REG_DRC, 0x98, 0);
                return;
            case 7:
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                return;
            case 8:
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                return;
            case 9:
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                return;
            case 0x0a:
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                return;
            case 0x0b:
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x26, 0);
                delay(60000u);
                return;
            case 0x0c:
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                return;
            case 0x0d:
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                return;
            case 0x0e:
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                return;
            case 0x0f:
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                return;
            case 0x10:
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                reg_write(REG_DRC, 0x28, 0);
                delay(60000u);
                return;
            case 0x11:
                uart1_puts(TXT_COMMAND_0X11);
                if (g_ui_page != PAGE_HOME && g_ui_page != PAGE_STANDBY) {
                    return;
                }
                playback_control(2);
                return;
            case 0x12:
                reg_write(REG_DRC, DRC_STOP, 0);
                return;
            case 0x13:
                if (g_source == SRC_AUX || g_source == 7) {
                    return;
                }
                uart1_puts(TXT_FF);
                reg_write(REG_DRC, DRC_NEXT, 0);
                return;
            case 0x14:
                if (g_source == SRC_AUX || g_source == 7) {
                    return;
                }
                uart1_puts(TXT_FR);
                reg_write(REG_DRC, DRC_PREV, 0);
                return;
            case 0x15:
                if (g_source == SRC_AUX || (g_source == SRC_IPOD && (g_ipod_docked == 0 || g_ipod_docked == 2)) ||
                    (g_source == 4 && (g_ipod_docked == 0 || g_ipod_docked == 1))) {
                    return;
                }
                reg_write(REG_DRC, 0xc0, 0);
                return;
            case 0x16:
                if (g_source == SRC_AUX || (g_source == SRC_IPOD && (g_ipod_docked == 0 || g_ipod_docked == 2)) ||
                    (g_source == 4 && (g_ipod_docked == 0 || g_ipod_docked == 1))) {
                    return;
                }
                reg_write(REG_DRC, 0xdc, 0);
                return;
            case 0x18:
                if (!SOURCE_IS_NETWORK()) {
                    return;
                }
                reg_write(0x53, 0, 0);
                return;
            case 0x19:
                if (!SOURCE_IS_NETWORK()) {
                    return;
                }
                reg_write(0x53, 1, 0);
                return;
            case 0x1a:
                if (!SOURCE_IS_NETWORK()) {
                    return;
                }
                reg_write(0x53, 2, 0);
                return;
            case 0x1e:
                if (g_amp_mute_flag == 1) {
                    amp_unmute();
                } else if (g_amp_mute_flag == 0) {
                    amp_mute();
                }
                if (!SOURCE_IS_NETWORK()) {
                    return;
                }
                if (g_amp_mute_flag != 0) {
                    g_net_muted = 1;
                    return;
                }
                g_net_muted = 0;
                return;
            case 0x1f:
                playback_control(0);
                return;
            case 0x20:
                playback_control(1);
                return;
            default:
                goto L_0137ce;
            }
            break;
        case 7:
            memset_(sys_cmd, 0, 255);
            g_sys_cmd0 = 0xfb;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 8;
            if (g_play_state == 1) {
                g_sys_cmd3 = 0;
            } else if (g_play_state == 0) {
                g_sys_cmd3 = 1;
            } else if (g_play_state == 2) {
                g_sys_cmd3 = 2;
            }
            if (g_ui_page == PAGE_HOME) {
                g8_0965 = 0;
            } else {
                g8_0965 = 1;
            }
            g8_0966 = 0;
            g8_0967 = 0;
            g8_0968 = g8_0a69;
            g8_0969 = g8_0a6a;
            if (g_source == SRC_IPOD && (g_ipod_docked == 0 || (int16_t)g16_3810 > 0)) {
                copy_bytes(0x96b, TXT_NO_CONNECTION, 14);
            } else if (g_source == SRC_IPOD && g_ipod_docked == 2) {
                copy_bytes(0x96b, TXT_NOT_SUPPORTED, 14);
            } else if (g_source == 4 && (g_ipod_docked == 0 || g_ipod_docked == 1)) {
                copy_bytes(0x96b, TXT_NO_CONNECTION, 14);
            } else if (g_play_state == 1) {
                copy_bytes(0x96b, TXT_NOW_PLAYING, 12);
                if (strlen_(0x1fce) > 70) {
                    strncpy_(0x97a, 0x1fce, 70);
                } else {
                    strcpy_(0x97a, 0x1fce);
                }
                if (strlen_(0x1ad2) > 70) {
                    strncpy_(0x9c0, 0x1ad2, 70);
                } else {
                    strcpy_(0x9c0, 0x1ad2);
                }
                if (strlen_(0x1a78) > 70) {
                    strncpy_(0xa06, 0x1a78, 70);
                } else {
                    strcpy_(0xa06, 0x1a78);
                }
                strcpy_(0xa4c, 0x1ac8);
            } else if (g_play_state == 0) {
                copy_bytes(0x96b, TXT_NOW_PLAYING, 12);
                if (strlen_(0x1fce) > 70) {
                    strncpy_(0x97a, 0x1fce, 70);
                } else {
                    strcpy_(0x97a, 0x1fce);
                }
                if (strlen_(0x1ad2) > 70) {
                    strncpy_(0x9c0, 0x1ad2, 70);
                } else {
                    strcpy_(0x9c0, 0x1ad2);
                }
                if (strlen_(0x1a78) > 70) {
                    strncpy_(0xa06, 0x1a78, 70);
                } else {
                    strcpy_(0xa06, 0x1a78);
                }
                strcpy_(0xa4c, 0x1ac8);
            } else if (g_play_state == 2) {
                copy_bytes(0x96b, TXT_STOP, 5);
            }
            reg_write_block(REG_SYS_COMMAND, 0xfc, sys_cmd);
            return;
        case 0x0a:
            sys_command_ack(v30);
            t11 = (uint32_t)g_rx_data3 * (uint32_t)1u;
            v44 = t11;
            if (U32(v44, (uint16_t)(t11 >> 16)) <= 0x0aul) {
                switch (v44) {
                case 0:
                    strncpy_(source_names, 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + g_rx_data0 - 3u) = 0;
                    break;
                case 1:
                    strncpy_(SOURCE_NAME(SRC_AUX), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 180 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 2:
                    strncpy_(SOURCE_NAME(8), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 288 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 3:
                    strncpy_(SOURCE_NAME(1), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 36 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 4:
                    strncpy_(SOURCE_NAME(2), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 72 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 5:
                    strncpy_(SOURCE_NAME(3), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 108 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 9:
                    strncpy_(SOURCE_NAME(7), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 252 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 0x0a:
                    strncpy_(SOURCE_NAME(4), 0x1952, g_rx_data0 - 3u);
                    MEM8(source_names + 144 + (g_rx_data0 - 3u)) = 0;
                    break;
                case 6:
                case 7:
                case 8:
                    break;
                }
            }
            draw_source_name();
            ui_refresh(0x0b, 1);
            return;
        case 0x0d:
            sys_command_ack(v30);
            if (g_rx_data3 == 0) {
                g_volume_max_edit = 99;
            } else if (g_rx_data3 == 1) {
                if ((int8_t)g_volume_max_edit > 99) {
                    g_volume_max = g_volume_max;
                } else {
                    g_volume_max = g_volume_max_edit;
                }
                if (g_volume > g_volume_max) {
                    g_volume = g_volume_max;
                    volume_set(g_volume);
                }
                if (g_ui_page == PAGE_MAX_VOLUME) {
                    draw_max_volume_item(g_volume_max);
                }
            } else if (g_rx_data3 == 2) {
                if (g_rx_data4 > 0x63) {
                    g_volume_max_edit = g_volume_max;
                } else {
                    g_volume_max_edit = g_rx_data4;
                }
            }
            ui_refresh(0x0e, 1);
            ui_refresh(1, 1);
            return;
        case 0x10:
            sys_command_ack(v30);
            if (g_rx_data3 == 0) {
                g8_2229 = g_contrast;
                g_contrast = 0;
                g8_0a6b = 1;
                oled_off();
            } else if (g_rx_data3 == 1) {
                g_contrast = 32;
                g8_0a6b = 0;
                oled_on();
            } else if (g_rx_data3 == 2) {
                g_contrast = 112;
                g8_0a6b = 0;
                oled_on();
            } else if (g_rx_data3 == 3) {
                g_contrast = 255;
                g8_0a6b = 0;
                oled_on();
            }
            oled_contrast(g_contrast);
            ui_refresh(0x11, 1);
            return;
        case 0x13:
            sys_command_ack(v30);
            t12 = (uint32_t)g_rx_data3 * (uint32_t)1u;
            v48 = t12;
            if (U32(v48, (uint16_t)(t12 >> 16)) <= 9ul) {
                switch (v48) {
                case 0:
                    g_language = 0;
                    break;
                case 1:
                    g_language = 2;
                    break;
                case 2:
                    g_language = 1;
                    break;
                case 3:
                    g_language = 3;
                    break;
                case 4:
                    g_language = 6;
                    break;
                case 5:
                    g_language = 7;
                    break;
                case 6:
                    g_language = 4;
                    break;
                case 7:
                    g_language = 5;
                    break;
                case 8:
                    g_language = 9;
                    break;
                case 9:
                    g_language = 8;
                    break;
                }
            }
            ui_refresh(0x14, 1);
            g_language_setup = 1;
            ui_refresh(0x6c, 1);
            return;
        case 0x16:
            sys_command_ack(v30);
            g16_37fc = g_rx_data3;
            if ((int16_t)g16_37fc > 0) {
                t13 = (uint32_t)(int16_t)g16_37fc * (uint32_t)1u;
                t14 = (uint32_t)(uint16_t)t13 * (uint32_t)0x2ee0u;
                g16_37fe = t14;
                g16_3800 = (uint16_t)(t14 >> 16) + (uint16_t)(t13 >> 16) * 0x2ee0;
                g_sleep_countdown = U32(g16_37fe, g16_3800);
                return;
            }
            g_sleep_countdown = 0xfffffffful;
            return;
        case 0x1b:
            sys_command_ack(v30);
            str_clear(friendly_name);
            strncpy_(friendly_name, 0x1951, g_rx_data0 - 2u);
            sprintf_ram(text_buf, TXT_SETFRIENDLYNAME, g_rx_data0 - 2u);
            uart1_puts(text_buf);
            copy_bytes(0x372e, TXT_FRIENDLY_NAME, 16);
            strcat_(0x372e, friendly_name);
            g16_25c2 = oled_text_width_ram(0x372e);
            cne_command(TXT_KEY_FRIENDYNAME, 0, friendly_name);
            link_send_long(0x58, strlen_(friendly_name), friendly_name);
            ui_refresh(0x1c, 1);
            return;
        case 0x20:
            sys_command_ack(v30);
            volume_up();
            return;
        case 0x21:
            sys_command_ack(v30);
            volume_down();
            return;
        case 0x22:
            sys_command_ack(v30);
            if (g_rx_data3 == 0) {
                g_start_volume = 100;
            } else if (g_rx_data3 <= 0x63) {
                g_start_volume = g_rx_data4;
            }
            ui_refresh(0x23, 1);
            return;
        case 0x25:
            sys_command_ack(v30);
            if (g_rx_data3 == 0) {
                sprintf_ram(text_buf, TXT_BE4E, 0);
                cne_command(TXT_NETWORKING_IPCFG_CONFIG1_DHCPCLIENT, 0, text_buf);
                return;
            }
            if (g_rx_data3 != 1) {
                return;
            }
            sprintf_ram(text_buf, TXT_BE4E, 1);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_DHCPCLIENT, 0, text_buf);
            return;
        case 0x26:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE75, g_rx_data3 * 100u + g_rx_data4 * 10u + g_rx_data5 + 0xeb30u,
                        g8_1955 * 100u + g8_1956 * 10u + g8_1957 + 0xeb30u,
                        g8_1959 * 100u + g8_195a * 10u + g8_195b + 0xeb30u,
                        g8_195d * 100u + g8_195e * 10u + g8_195f + 0xeb30u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_IP, 0, text_buf);
            return;
        case 0x27:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE75, g_rx_data3 * 100u + g_rx_data4 * 10u + g_rx_data5 + 0xeb30u,
                        g8_1955 * 100u + g8_1956 * 10u + g8_1957 + 0xeb30u,
                        g8_1959 * 100u + g8_195a * 10u + g8_195b + 0xeb30u,
                        g8_195d * 100u + g8_195e * 10u + g8_195f + 0xeb30u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_MASK, 0, text_buf);
            return;
        case 0x28:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE75, g_rx_data3 * 100u + g_rx_data4 * 10u + g_rx_data5 + 0xeb30u,
                        g8_1955 * 100u + g8_1956 * 10u + g8_1957 + 0xeb30u,
                        g8_1959 * 100u + g8_195a * 10u + g8_195b + 0xeb30u,
                        g8_195d * 100u + g8_195e * 10u + g8_195f + 0xeb30u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_DEFGW, 0, text_buf);
            return;
        case 0x29:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE75, g_rx_data3 * 100u + g_rx_data4 * 10u + g_rx_data5 + 0xeb30u,
                        g8_1955 * 100u + g8_1956 * 10u + g8_1957 + 0xeb30u,
                        g8_1959 * 100u + g8_195a * 10u + g8_195b + 0xeb30u,
                        g8_195d * 100u + g8_195e * 10u + g8_195f + 0xeb30u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_DNSSRV1, 0, text_buf);
            return;
        case 0x2a:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE75, g_rx_data3 * 100u + g_rx_data4 * 10u + g_rx_data5 + 0xeb30u,
                        g8_1955 * 100u + g8_1956 * 10u + g8_1957 + 0xeb30u,
                        g8_1959 * 100u + g8_195a * 10u + g8_195b + 0xeb30u,
                        g8_195d * 100u + g8_195e * 10u + g8_195f + 0xeb30u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_DNSSRV2, 0, text_buf);
            return;
        case 0x2b:
            sys_command_ack(v30);
            if (g_rx_data3 == 0) {
                sprintf_ram(text_buf, TXT_BE4E, 0);
                cne_command(TXT_NETWORKING_IPCFG_CONFIG1_PROXY, 0, text_buf);
                return;
            }
            if (g_rx_data3 != 1) {
                return;
            }
            sprintf_ram(text_buf, TXT_BE4E, 1);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_PROXY, 0, text_buf);
            return;
        case 0x2c:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE75, g_rx_data3 * 100u + g_rx_data4 * 10u + g_rx_data5 + 0xeb30u,
                        g8_1955 * 100u + g8_1956 * 10u + g8_1957 + 0xeb30u,
                        g8_1959 * 100u + g8_195a * 10u + g8_195b + 0xeb30u,
                        g8_195d * 100u + g8_195e * 10u + g8_195f + 0xeb30u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_PROXYSERVER, 0, text_buf);
            return;
        case 0x2d:
            sys_command_ack(v30);
            str_clear(sys_cmd);
            strncpy_(sys_cmd, 0x1951, g_rx_data0 - 2u);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_PROXYSERVER, 0, sys_cmd);
            return;
        case 0x2e:
            sys_command_ack(v30);
            sprintf_ram(text_buf, TXT_BE4E, (g_rx_data3 << 8) | g_rx_data4);
            cne_command(TXT_NETWORKING_IPCFG_CONFIG1_PROXYSERVER_BF60, 0, text_buf);
            delay(60000u);
            reg_write(0x28, 0x24, 0x20);
            return;
        case 0x2f:
            g_sys_cmd0 = 3;
            g_sys_cmd1 = 0;
            g_sys_cmd2 = 0x30;
            g_sys_cmd3 = 1;
            reg_write_block(REG_SYS_COMMAND, 4, sys_cmd);
            return;
        case 0x31:
            sys_command_ack(v30);
            if (g_rx_data3 == 1) {
                g_auto_adjust = 1;
                reg_write(REG_NTP, 0x20, time_zone_to_code(g_time_zone));
                reg_write(REG_NTP, 0x22, 0);
                uart1_puts(TXT_AUTOADJUST_1);
            } else if (g_rx_data3 == 0) {
                v28 = 0;
                v27 = 0;
                uart1_puts(TXT_AUTOADJUST_0);
                g_auto_adjust = 0;
                g_rtc_hour = g_rx_data4;
                g_rtc_minute = g_rx_data5;
                v28 = (uint16_t)g_rtc_hour / 10;
                v27 = (uint16_t)g_rtc_hour % 10;
                rtc_write(4, (v28 << 4) | v27);
                v28 = (uint16_t)g_rtc_minute / 10;
                v27 = (uint16_t)g_rtc_minute % 10;
                rtc_write(3, (v28 << 4) | v27);
                rtc_write(2, 0);
                oled_show_clock(0);
            }
            ui_refresh(0x35, 1);
            g_clock_setup = 1;
            ui_refresh(0x6a, 1);
            return;
        case 0x32:
            v24 = 0;
            v22 = 0;
            v20 = 0;
            v18 = 0;
            sys_command_ack(v30);
            v24 = time_zone_to_offset(g_time_zone);
            g_time_zone = g_rx_data3 + 218u;
            v22 = time_zone_to_offset(g_time_zone);
            v20 = v22 - v24;
            v18 = g_rtc_hour;
            v18 += v20;
            if (v18 == 24) {
                v18 = 0;
            } else if ((int16_t)v18 > 24) {
                v18 -= 24;
            } else if ((int16_t)v18 < 0) {
                v18 += 24;
            }
            g_rtc_hour = v18;
            rtc_write(4, ((uint16_t)g_rtc_hour / 10 << 4) | ((uint16_t)g_rtc_hour % 10));
            ui_refresh(0x58, 1);
            return;
        case 0x33:
            sys_command_ack(v30);
            if (g_rx_data3 == 1) {
                g_summer_time = 1;
            } else {
                g_summer_time = 0;
            }
            ui_refresh(0x35, 1);
            return;
        case 0x41:
            sys_command_ack(v30);
            str_clear(0x3330);
            strncpy_(0x3330, 0x1951, g_rx_data0 - 2u);
            return;
        case 0x42:
            sys_command_ack(v30);
            if (STR_EQ_N(0x1951, TXT_HTTP, 7)) {
                memset_(0x3430, 0, 512);
                strncpy_(0x3430, 0x1951, g_rx_data0 - 2u);
                return;
            }
            if (STR_EQ_N(0x1951, TXT_MMS, 6)) {
                memset_(0x3430, 0, 512);
                strncpy_(0x3430, 0x1951, g_rx_data0 - 2u);
                return;
            }
            strncat_(0x3430, 0x1951, g_rx_data0 - 2u);
            return;
        case 0x43:
            sys_command_ack(v30);
            g_prev_source = g_source;
            if (g_source != 8) {
                uart1_puts(TXT_TRIGGERSOURCECHANGE);
                g_redraw_home = 1;
                g16_3a52 = 1;
                g_source = 8;
                source_changed();
                g16_382a = 400;
            } else {
                g16_382a = 10;
            }
            g8_3630 = g_rx_data3 + 48u;
            g_stream_running = 0;
            g16_382e = 0xffffu;
            g16_382c = 0xffffu;
            return;
        case 0x46:
            sys_command_ack(v30);
            str_clear(0x1a78);
            if (g_source == SRC_AUX) {
                return;
            }
            strncpy_(0x1a78, 0x1951, g_rx_data0 - 2u);
            uart1_puts(TXT_ALBUM);
            uart1_puts(0x1a78);
            uart1_puts(0xbfe7u);
            return;
        case 0x48:
            sys_command_ack(v30);
            uart1_puts(TXT_GET_AMX_0X48);
            if (g_source == 4) {
                draw_progress_dots((uint16_t)g8_0a6e % 6 + 1);
                g8_0a6e++;
                sprintf_ram(text_buf, TXT_GET_AMX_0X48_0X_0X_0X_0X_0X, g_rx_data3, g_rx_data4, g_rx_data5, g8_1954,
                            g8_1955);
                uart1_puts(text_buf);
            }
            if (g_source != 4) {
                return;
            }
            g16_0a70 = (g_rx_data4 << 8) + g_rx_data5;
            g16_0a72 = (g8_1954 << 8) + g8_1955;
            if (g_rx_data3 == 0) {
                if (g16_0a70 == 0) {
                    g8_0a74 = 1;
                    g8_0a6e = 0;
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                    g_screen_timer = 4000;
                }
                if (g16_0a70 - 1 > g16_0a72) {
                    uart1_puts(TXT_GET_NEXT);
                    g16_380e = 800;
                    reg_write(REG_DRC, 0x25, 0);
                    reg_write(REG_DRC, 0x28, 0);
                    reg_write(REG_DRC, 0x27, 0);
                    return;
                }
                g8_0a74 = 1;
                g8_0a6e = 0;
                draw_icon8(0x14, 0x2296, 0x32, 0);
                g_screen_timer = 4000;
                return;
            }
            if (g_rx_data3 != 1) {
                return;
            }
            g8_0a6e = 0;
            g16_0a70 = 0;
            g16_0a72 = 0;
            draw_icon8(0x14, 0x2296, 0x32, 0);
            return;
        case 0x52:
            uart1_puts(TXT_CLEAR_DISPLAY_BUFFER);
            str_clear(0x1fce);
            str_clear(0x1ad2);
            str_clear(0x1a78);
            g16_20ce = 0;
            if (g_source == SRC_AIRPLAY) {
                return;
            }
            g16_20d0 = 0;
            g16_1dd0 = 0;
            return;
        case 0x55:
            sys_command_ack(v30);
            if (g_rx_data3 == 1) {
                amp_mute();
                return;
            }
            amp_unmute();
            return;
        case 0x5b:
            sys_command_ack(v30);
            g_network_control = g_rx_data3;
            ui_refresh(0x66, 1);
            return;
        case 0x5c:
            sys_command_ack(v30);
            g_auto_standby = g_rx_data3;
            ui_refresh(0x68, 1);
            return;
        case 0x62:
            sys_command_ack(v30);
            if (g_rx_data3 != 0) {
                if (g_ui_page != PAGE_STANDBY) {
                    return;
                }
                ui_set_page(g8_3ab3);
                g16_37fc = 0;
                g_sleep_countdown = 0xfffffffful;
                standby_control(0);
                return;
            }
            if (g_network_control == 0 || g_ui_page == 38) {
                if (g_ui_page == 38) {
                    system_power_off(1, 0);
                    return;
                }
                if (g_amp_mute_flag == 0) {
                    amp_mute();
                }
                reg_write(REG_ENABLE, 0, 0);
                g_power_off_timer = 600;
                return;
            }
            system_power_off(1, 1);
            return;
        case 0x61:
            sys_command_ack(v30);
            switch ((uint16_t)g_rx_data3) {
            case 0:
                g_menu_exit = 1;
                return;
            case 2:
                if (g8_0a68 == 0) {
                    copy_bytes(text_buf, TXT_DPMS_ENTERBSL, 16);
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
                return;
            default:
                goto L_0137ce;
            }
            break;
        case 0x71:
            t60 = (uint32_t)g_rx_data4 * (uint32_t)1u;
            v54 = t60;
            if (U32(v54, (uint16_t)(t60 >> 16)) <= 0x38ul) {
                switch (v54) {
                case 0:
                    g16_0c7c = 0;
                    g16_0c7e = 0;
                    g16_0c80 = 0;
                    g16_0c82 = 0;
                    g16_0c84 = 0;
                    g16_0c86 = 0;
                    g16_0c88 = 0;
                    g16_0c8a = 0;
                    g16_0c8c = 0;
                    g16_0c8e = 0;
                    g16_0c90 = 0;
                    g16_0c92 = 0;
                    v2 = 3196;
                    break;
                case 1:
                    g16_0c94 = 0;
                    g16_0c96 = 0;
                    g16_0c98 = 0;
                    g16_0c9a = 0;
                    g16_0c9c = 0;
                    g16_0c9e = 0;
                    g16_0ca0 = 0;
                    g16_0ca2 = 0;
                    g16_0ca4 = 0;
                    g16_0ca6 = 0;
                    g16_0ca8 = 0;
                    g16_0caa = 0;
                    g16_0cac = 0;
                    g16_0cae = 0;
                    g16_0cb0 = 0;
                    g16_0cb2 = 0;
                    g16_0cb4 = 0;
                    g16_0cb6 = 0;
                    g16_0cb8 = 0;
                    g16_0cba = 0;
                    g16_0cbc = 0;
                    g16_0cbe = 0;
                    g16_0cc0 = 0;
                    g16_0cc2 = 0;
                    g16_0cc4 = 0;
                    g16_0cc6 = 0;
                    v2 = 3220;
                    break;
                case 2:
                    g16_0cc8 = 0;
                    g16_0cca = 0;
                    g16_0ccc = 0;
                    g16_0cce = 0;
                    g16_0cd0 = 0;
                    g16_0cd2 = 0;
                    g16_0cd4 = 0;
                    g16_0cd6 = 0;
                    g16_0cd8 = 0;
                    g16_0cda = 0;
                    g16_0cdc = 0;
                    g16_0cde = 0;
                    g16_0ce0 = 0;
                    g16_0ce2 = 0;
                    g16_0ce4 = 0;
                    g16_0ce6 = 0;
                    g16_0ce8 = 0;
                    g16_0cea = 0;
                    g16_0cec = 0;
                    g16_0cee = 0;
                    g16_0cf0 = 0;
                    g16_0cf2 = 0;
                    g16_0cf4 = 0;
                    g16_0cf6 = 0;
                    g16_0cf8 = 0;
                    g16_0cfa = 0;
                    v2 = 3272;
                    break;
                case 3:
                    g16_0cfc = 0;
                    g16_0cfe = 0;
                    g16_0d00 = 0;
                    g16_0d02 = 0;
                    g16_0d04 = 0;
                    g16_0d06 = 0;
                    g16_0d08 = 0;
                    g16_0d0a = 0;
                    g16_0d0c = 0;
                    g16_0d0e = 0;
                    g16_0d10 = 0;
                    g16_0d12 = 0;
                    g16_0d14 = 0;
                    g16_0d16 = 0;
                    g16_0d18 = 0;
                    g16_0d1a = 0;
                    g16_0d1c = 0;
                    g16_0d1e = 0;
                    g16_0d20 = 0;
                    g16_0d22 = 0;
                    g16_0d24 = 0;
                    g16_0d26 = 0;
                    g16_0d28 = 0;
                    g16_0d2a = 0;
                    g16_0d2c = 0;
                    v2 = 3324;
                    break;
                case 4:
                    g16_0d2e = 0;
                    g16_0d30 = 0;
                    g16_0d32 = 0;
                    g16_0d34 = 0;
                    g16_0d36 = 0;
                    g16_0d38 = 0;
                    g16_0d3a = 0;
                    g16_0d3c = 0;
                    g16_0d3e = 0;
                    g16_0d40 = 0;
                    g16_0d42 = 0;
                    g16_0d44 = 0;
                    g16_0d46 = 0;
                    g16_0d48 = 0;
                    g16_0d4a = 0;
                    g16_0d4c = 0;
                    g16_0d4e = 0;
                    g16_0d50 = 0;
                    g16_0d52 = 0;
                    g16_0d54 = 0;
                    g16_0d56 = 0;
                    g16_0d58 = 0;
                    g16_0d5a = 0;
                    g16_0d5c = 0;
                    g16_0d5e = 0;
                    g16_0d60 = 0;
                    v2 = 3374;
                    break;
                case 5:
                    g16_0d62 = 0;
                    g16_0d64 = 0;
                    g16_0d66 = 0;
                    g16_0d68 = 0;
                    g16_0d6a = 0;
                    g16_0d6c = 0;
                    g16_0d6e = 0;
                    g16_0d70 = 0;
                    g16_0d72 = 0;
                    g16_0d74 = 0;
                    g16_0d76 = 0;
                    g16_0d78 = 0;
                    g16_0d7a = 0;
                    g16_0d7c = 0;
                    g16_0d7e = 0;
                    g16_0d80 = 0;
                    g16_0d82 = 0;
                    g16_0d84 = 0;
                    g16_0d86 = 0;
                    g16_0d88 = 0;
                    g16_0d8a = 0;
                    g16_0d8c = 0;
                    g16_0d8e = 0;
                    v2 = 3426;
                    break;
                case 6:
                    memset_(0xd90, 0, 102);
                    v2 = 3472;
                    break;
                case 7:
                    memset_(0xdf6, 0, 122);
                    v2 = 3574;
                    break;
                case 8:
                    g16_0e70 = 0;
                    g16_0e72 = 0;
                    g16_0e74 = 0;
                    g16_0e76 = 0;
                    g16_0e78 = 0;
                    g16_0e7a = 0;
                    g16_0e7c = 0;
                    g16_0e7e = 0;
                    g16_0e80 = 0;
                    g16_0e82 = 0;
                    g16_0e84 = 0;
                    g16_0e86 = 0;
                    g16_0e88 = 0;
                    g16_0e8a = 0;
                    g16_0e8c = 0;
                    g16_0e8e = 0;
                    g16_0e90 = 0;
                    g16_0e92 = 0;
                    g16_0e94 = 0;
                    v2 = 3696;
                    break;
                case 9:
                    memset_(0xe96, 0, 160);
                    v2 = 3734;
                    break;
                case 0x0a:
                    memset_(0xf36, 0, 60);
                    v2 = 3894;
                    break;
                case 0x0b:
                    memset_(0xf7c, 0, 80);
                    v2 = 3964;
                    break;
                case 0x0c:
                    memset_(0xfcc, 0, 92);
                    v2 = 4044;
                    break;
                case 0x0d:
                    memset_(0x1028, 0, 80);
                    v2 = 4136;
                    break;
                case 0x0e:
                    g16_1078 = 0;
                    g16_107a = 0;
                    g16_107c = 0;
                    g16_107e = 0;
                    g16_1080 = 0;
                    g16_1082 = 0;
                    g16_1084 = 0;
                    g16_1086 = 0;
                    g16_1088 = 0;
                    g16_108a = 0;
                    g16_108c = 0;
                    g16_108e = 0;
                    g16_1090 = 0;
                    g16_1092 = 0;
                    g16_1094 = 0;
                    g16_1096 = 0;
                    g16_1098 = 0;
                    g16_109a = 0;
                    g16_109c = 0;
                    g16_109e = 0;
                    g16_10a0 = 0;
                    g16_10a2 = 0;
                    g16_10a4 = 0;
                    g16_10a6 = 0;
                    v2 = 4216;
                    break;
                case 0x0f:
                    g16_10a8 = 0;
                    g16_10aa = 0;
                    g16_10ac = 0;
                    g16_10ae = 0;
                    g16_10b0 = 0;
                    g16_10b2 = 0;
                    g16_10b4 = 0;
                    g16_10b6 = 0;
                    g16_10b8 = 0;
                    g16_10ba = 0;
                    g16_10bc = 0;
                    g16_10be = 0;
                    g16_10c0 = 0;
                    g16_10c2 = 0;
                    g16_10c4 = 0;
                    g16_10c6 = 0;
                    g16_10c8 = 0;
                    g16_10ca = 0;
                    g16_10cc = 0;
                    g16_10ce = 0;
                    g16_10d0 = 0;
                    g16_10d2 = 0;
                    g16_10d4 = 0;
                    v2 = 4264;
                    break;
                case 0x10:
                    memset_(0x10d6, 0, 84);
                    v2 = 4310;
                    break;
                case 0x11:
                    g16_112a = 0;
                    g16_112c = 0;
                    g16_112e = 0;
                    g16_1130 = 0;
                    g16_1132 = 0;
                    g16_1134 = 0;
                    g16_1136 = 0;
                    g16_1138 = 0;
                    g16_113a = 0;
                    g16_113c = 0;
                    g16_113e = 0;
                    g16_1140 = 0;
                    g16_1142 = 0;
                    g16_1144 = 0;
                    g16_1146 = 0;
                    g16_1148 = 0;
                    g16_114a = 0;
                    g16_114c = 0;
                    g16_114e = 0;
                    v2 = 4394;
                    break;
                case 0x12:
                    g16_1150 = 0;
                    g16_1152 = 0;
                    g16_1154 = 0;
                    g16_1156 = 0;
                    g16_1158 = 0;
                    g16_115a = 0;
                    g16_115c = 0;
                    g16_115e = 0;
                    g16_1160 = 0;
                    g16_1162 = 0;
                    g16_1164 = 0;
                    g16_1166 = 0;
                    v2 = 4432;
                    break;
                case 0x14:
                    g16_1168 = 0;
                    g16_116a = 0;
                    g16_116c = 0;
                    g16_116e = 0;
                    g16_1170 = 0;
                    g16_1172 = 0;
                    g16_1174 = 0;
                    g16_1176 = 0;
                    g16_1178 = 0;
                    v2 = 4456;
                    break;
                case 0x15:
                    g16_117a = 0;
                    g16_117c = 0;
                    g16_117e = 0;
                    g16_1180 = 0;
                    g16_1182 = 0;
                    g16_1184 = 0;
                    g16_1186 = 0;
                    g16_1188 = 0;
                    g16_118a = 0;
                    g16_118c = 0;
                    g16_118e = 0;
                    g16_1190 = 0;
                    g16_1192 = 0;
                    g16_1194 = 0;
                    g16_1196 = 0;
                    g16_1198 = 0;
                    g16_119a = 0;
                    g16_119c = 0;
                    g16_119e = 0;
                    g16_11a0 = 0;
                    g16_11a2 = 0;
                    g16_11a4 = 0;
                    g16_11a6 = 0;
                    v2 = 4474;
                    break;
                case 0x16:
                    memset_(0x11a8, 0, 70);
                    v2 = 4520;
                    break;
                case 0x17:
                    memset_(0x11ee, 0, 72);
                    v2 = 4590;
                    break;
                case 0x18:
                    g16_1236 = 0;
                    g16_1238 = 0;
                    g16_123a = 0;
                    g16_123c = 0;
                    g16_123e = 0;
                    g16_1240 = 0;
                    g16_1242 = 0;
                    g16_1244 = 0;
                    g16_1246 = 0;
                    g16_1248 = 0;
                    g16_124a = 0;
                    g16_124c = 0;
                    g16_124e = 0;
                    g16_1250 = 0;
                    g16_1252 = 0;
                    v2 = 4662;
                    break;
                case 0x19:
                    g16_1254 = 0;
                    g16_1256 = 0;
                    g16_1258 = 0;
                    g16_125a = 0;
                    g16_125c = 0;
                    g16_125e = 0;
                    g16_1260 = 0;
                    g16_1262 = 0;
                    g16_1264 = 0;
                    g16_1266 = 0;
                    g16_1268 = 0;
                    g16_126a = 0;
                    g16_126c = 0;
                    g16_126e = 0;
                    g16_1270 = 0;
                    g16_1272 = 0;
                    g16_1274 = 0;
                    g16_1276 = 0;
                    g16_1278 = 0;
                    g16_127a = 0;
                    g16_127c = 0;
                    g16_127e = 0;
                    g16_1280 = 0;
                    g16_1282 = 0;
                    g16_1284 = 0;
                    v2 = 4692;
                    break;
                case 0x1a:
                    g16_1286 = 0;
                    g16_1288 = 0;
                    g16_128a = 0;
                    g16_128c = 0;
                    g16_128e = 0;
                    g16_1290 = 0;
                    g16_1292 = 0;
                    g16_1294 = 0;
                    g16_1296 = 0;
                    g16_1298 = 0;
                    g16_129a = 0;
                    g16_129c = 0;
                    g16_129e = 0;
                    g16_12a0 = 0;
                    g16_12a2 = 0;
                    g16_12a4 = 0;
                    g16_12a6 = 0;
                    g16_12a8 = 0;
                    g16_12aa = 0;
                    g16_12ac = 0;
                    g16_12ae = 0;
                    g16_12b0 = 0;
                    g16_12b2 = 0;
                    g16_12b4 = 0;
                    g16_12b6 = 0;
                    g16_12b8 = 0;
                    g16_12ba = 0;
                    g16_12bc = 0;
                    v2 = 4742;
                    break;
                case 0x1b:
                    g16_12be = 0;
                    g16_12c0 = 0;
                    g16_12c2 = 0;
                    g16_12c4 = 0;
                    g16_12c6 = 0;
                    g16_12c8 = 0;
                    g16_12ca = 0;
                    g16_12cc = 0;
                    g16_12ce = 0;
                    g16_12d0 = 0;
                    g16_12d2 = 0;
                    g16_12d4 = 0;
                    g16_12d6 = 0;
                    g16_12d8 = 0;
                    g16_12da = 0;
                    g16_12dc = 0;
                    g16_12de = 0;
                    g16_12e0 = 0;
                    g16_12e2 = 0;
                    g16_12e4 = 0;
                    v2 = 4798;
                    break;
                case 0x1c:
                    memset_(0x12e6, 0, 100);
                    v2 = 4838;
                    break;
                case 0x1d:
                    memset_(0x134a, 0, 100);
                    v2 = 4938;
                    break;
                case 0x1e:
                    g16_13ae = 0;
                    g16_13b0 = 0;
                    g16_13b2 = 0;
                    g16_13b4 = 0;
                    g16_13b6 = 0;
                    g16_13b8 = 0;
                    g16_13ba = 0;
                    g16_13bc = 0;
                    g16_13be = 0;
                    g16_13c0 = 0;
                    g16_13c2 = 0;
                    g16_13c4 = 0;
                    g16_13c6 = 0;
                    g16_13c8 = 0;
                    g16_13ca = 0;
                    g16_13cc = 0;
                    g16_13ce = 0;
                    g16_13d0 = 0;
                    g16_13d2 = 0;
                    g16_13d4 = 0;
                    g16_13d6 = 0;
                    g16_13d8 = 0;
                    v2 = 5038;
                    break;
                case 0x1f:
                    memset_(0x13da, 0, 66);
                    v2 = 5082;
                    break;
                case 0x22:
                    memset_(0x141c, 0, 108);
                    v2 = 5148;
                    break;
                case 0x23:
                    g16_1488 = 0;
                    g16_148a = 0;
                    g16_148c = 0;
                    g16_148e = 0;
                    g16_1490 = 0;
                    g16_1492 = 0;
                    g16_1494 = 0;
                    g16_1496 = 0;
                    g16_1498 = 0;
                    g16_149a = 0;
                    g16_149c = 0;
                    g16_149e = 0;
                    g16_14a0 = 0;
                    g16_14a2 = 0;
                    g16_14a4 = 0;
                    g16_14a6 = 0;
                    g16_14a8 = 0;
                    g16_14aa = 0;
                    g16_14ac = 0;
                    g16_14ae = 0;
                    v2 = 5256;
                    break;
                case 0x24:
                    g16_14b0 = 0;
                    g16_14b2 = 0;
                    g16_14b4 = 0;
                    g16_14b6 = 0;
                    g16_14b8 = 0;
                    g16_14ba = 0;
                    g16_14bc = 0;
                    g16_14be = 0;
                    g16_14c0 = 0;
                    g16_14c2 = 0;
                    g16_14c4 = 0;
                    g16_14c6 = 0;
                    v2 = 5296;
                    break;
                case 0x25:
                    g16_14c8 = 0;
                    g16_14ca = 0;
                    g16_14cc = 0;
                    g16_14ce = 0;
                    g16_14d0 = 0;
                    g16_14d2 = 0;
                    g16_14d4 = 0;
                    g16_14d6 = 0;
                    g16_14d8 = 0;
                    g16_14da = 0;
                    g16_14dc = 0;
                    g16_14de = 0;
                    g16_14e0 = 0;
                    g16_14e2 = 0;
                    g16_14e4 = 0;
                    v2 = 5320;
                    break;
                case 0x26:
                    g16_14e6 = 0;
                    g16_14e8 = 0;
                    g16_14ea = 0;
                    g16_14ec = 0;
                    g16_14ee = 0;
                    g16_14f0 = 0;
                    g16_14f2 = 0;
                    g16_14f4 = 0;
                    g16_14f6 = 0;
                    g16_14f8 = 0;
                    g16_14fa = 0;
                    v2 = 5350;
                    break;
                case 0x27:
                    g16_14fc = 0;
                    g16_14fe = 0;
                    g16_1500 = 0;
                    g16_1502 = 0;
                    g16_1504 = 0;
                    g16_1506 = 0;
                    g16_1508 = 0;
                    g16_150a = 0;
                    g16_150c = 0;
                    g16_150e = 0;
                    v2 = 5372;
                    break;
                case 0x28:
                    g16_1510 = 0;
                    g16_1512 = 0;
                    g16_1514 = 0;
                    g16_1516 = 0;
                    g16_1518 = 0;
                    g16_151a = 0;
                    g16_151c = 0;
                    g16_151e = 0;
                    g16_1520 = 0;
                    g16_1522 = 0;
                    g16_1524 = 0;
                    g16_1526 = 0;
                    g16_1528 = 0;
                    v2 = 5392;
                    break;
                case 0x29:
                    g16_152a = 0;
                    g16_152c = 0;
                    g16_152e = 0;
                    g16_1530 = 0;
                    g16_1532 = 0;
                    g16_1534 = 0;
                    g16_1536 = 0;
                    g16_1538 = 0;
                    g16_153a = 0;
                    g16_153c = 0;
                    g16_153e = 0;
                    v2 = 5418;
                    break;
                case 0x2a:
                    g16_1540 = 0;
                    g16_1542 = 0;
                    g16_1544 = 0;
                    g16_1546 = 0;
                    g16_1548 = 0;
                    g16_154a = 0;
                    g16_154c = 0;
                    g16_154e = 0;
                    g16_1550 = 0;
                    g16_1552 = 0;
                    g16_1554 = 0;
                    g16_1556 = 0;
                    g16_1558 = 0;
                    g16_155a = 0;
                    g16_155c = 0;
                    g16_155e = 0;
                    v2 = 5440;
                    break;
                case 0x2b:
                    g16_1560 = 0;
                    g16_1562 = 0;
                    g16_1564 = 0;
                    g16_1566 = 0;
                    g16_1568 = 0;
                    g16_156a = 0;
                    g16_156c = 0;
                    g16_156e = 0;
                    g16_1570 = 0;
                    g16_1572 = 0;
                    v2 = 5472;
                    break;
                case 0x2c:
                    g16_1574 = 0;
                    g16_1576 = 0;
                    g16_1578 = 0;
                    g16_157a = 0;
                    g16_157c = 0;
                    g16_157e = 0;
                    g16_1580 = 0;
                    g16_1582 = 0;
                    g16_1584 = 0;
                    g16_1586 = 0;
                    g16_1588 = 0;
                    g16_158a = 0;
                    v2 = 5492;
                    break;
                case 0x2d:
                    g16_158c = 0;
                    g16_158e = 0;
                    g16_1590 = 0;
                    g16_1592 = 0;
                    g16_1594 = 0;
                    g16_1596 = 0;
                    g16_1598 = 0;
                    g16_159a = 0;
                    g16_159c = 0;
                    g16_159e = 0;
                    g16_15a0 = 0;
                    v2 = 5516;
                    break;
                case 0x2e:
                    g16_15a2 = 0;
                    g16_15a4 = 0;
                    g16_15a6 = 0;
                    g16_15a8 = 0;
                    g16_15aa = 0;
                    g16_15ac = 0;
                    g16_15ae = 0;
                    g16_15b0 = 0;
                    g16_15b2 = 0;
                    g16_15b4 = 0;
                    g16_15b6 = 0;
                    g16_15b8 = 0;
                    g16_15ba = 0;
                    g16_15bc = 0;
                    g16_15be = 0;
                    v2 = 5538;
                    break;
                case 0x2f:
                    g16_15c0 = 0;
                    g16_15c2 = 0;
                    g16_15c4 = 0;
                    g16_15c6 = 0;
                    g16_15c8 = 0;
                    g16_15ca = 0;
                    g16_15cc = 0;
                    g16_15ce = 0;
                    g16_15d0 = 0;
                    g16_15d2 = 0;
                    g16_15d4 = 0;
                    g16_15d6 = 0;
                    g16_15d8 = 0;
                    g16_15da = 0;
                    g16_15dc = 0;
                    g16_15de = 0;
                    g16_15e0 = 0;
                    g16_15e2 = 0;
                    g16_15e4 = 0;
                    g16_15e6 = 0;
                    g16_15e8 = 0;
                    v2 = 5568;
                    break;
                case 0x30:
                    g16_15ea = 0;
                    g16_15ec = 0;
                    g16_15ee = 0;
                    g16_15f0 = 0;
                    g16_15f2 = 0;
                    g16_15f4 = 0;
                    g16_15f6 = 0;
                    g16_15f8 = 0;
                    g16_15fa = 0;
                    g16_15fc = 0;
                    g16_15fe = 0;
                    g16_1600 = 0;
                    g16_1602 = 0;
                    g16_1604 = 0;
                    g16_1606 = 0;
                    g16_1608 = 0;
                    g16_160a = 0;
                    v2 = 5610;
                    break;
                case 0x31:
                    g16_160c = 0;
                    g16_160e = 0;
                    g16_1610 = 0;
                    g16_1612 = 0;
                    g16_1614 = 0;
                    g16_1616 = 0;
                    g16_1618 = 0;
                    g16_161a = 0;
                    g16_161c = 0;
                    g16_161e = 0;
                    g16_1620 = 0;
                    g16_1622 = 0;
                    g16_1624 = 0;
                    g16_1626 = 0;
                    g16_1628 = 0;
                    g16_162a = 0;
                    g16_162c = 0;
                    g16_162e = 0;
                    g16_1630 = 0;
                    g16_1632 = 0;
                    g16_1634 = 0;
                    g16_1636 = 0;
                    g16_1638 = 0;
                    g16_163a = 0;
                    v2 = 5644;
                    break;
                case 0x32:
                    if (g_rx_data4 == g8_18e8) {
                        t61 = wstrlen(0x163c);
                        v2 = t61 + t61 + 5692;
                    } else {
                        memset_(0x163c, 0, 300);
                        v2 = 5692;
                    }
                    break;
                case 0x33:
                    memset_(0x1768, 0, 80);
                    v2 = 5992;
                    break;
                case 0x34:
                    memset_(0x17b8, 0, 62);
                    v2 = 6072;
                    break;
                case 0x35:
                    memset_(0x17f6, 0, 70);
                    v2 = 6134;
                    break;
                case 0x36:
                    g16_183c = 0;
                    g16_183e = 0;
                    g16_1840 = 0;
                    g16_1842 = 0;
                    g16_1844 = 0;
                    g16_1846 = 0;
                    g16_1848 = 0;
                    g16_184a = 0;
                    g16_184c = 0;
                    g16_184e = 0;
                    g16_1850 = 0;
                    g16_1852 = 0;
                    g16_1854 = 0;
                    g16_1856 = 0;
                    g16_1858 = 0;
                    g16_185a = 0;
                    g16_185c = 0;
                    g16_185e = 0;
                    g16_1860 = 0;
                    g16_1862 = 0;
                    v2 = 6204;
                    break;
                case 0x37:
                    memset_(0x1864, 0, 62);
                    v2 = 6244;
                    break;
                case 0x38:
                    memset_(0x18a2, 0, 70);
                    v2 = 6306;
                    break;
                case 0x13:
                case 0x20:
                case 0x21:
                    break;
                }
            }
            break;
        case 2:
        case 5:
        case 8:
        case 9:
        case 0x0c:
        case 0x0f:
        case 0x12:
        case 0x15:
        case 0x18:
        case 0x1d:
        case 0x24:
        case 0x30:
        case 0x37:
        case 0x39:
        case 0x3a:
        case 0x3b:
        case 0x3c:
        case 0x3d:
        case 0x3e:
        case 0x3f:
        case 0x40:
        case 0x45:
        case 0x47:
        case 0x51:
        case 0x54:
        case 0x56:
        case 0x5a:
        case 0x5d:
        case 0x5e:
        case 0x5f:
        case 0x60:
        case 0x6d:
        case 0x6e:
        case 0x6f:
        case 0x70:
            goto L_0137ce;
        }
        if (g_rx_data4 != 0x20 && g_rx_data4 != 0x13 && g_rx_data4 != 0x21) {
            v8 = 0;
            v6 = 0;
            while ((int16_t)(g_rx_data0 - 4u) > (int16_t)v8) {
                t62 = v6;
                MEM16(t62 + t62 + v2) = (MEM8(v8 + 9 + 6474) << 8) + MEM8(v8 + 10 + 6474);
                v6++;
                v8 += 2;
            }
        }
        if (g_rx_data4 == 0x12) {
            t63 = wstrlen(0x1150);
            MEM16(t63 + t63 + 4432) = 58;
            t64 = wstrlen(0x1150) + 1;
            MEM16(t64 + t64 + 4432) = 0;
        }
        g8_18e8 = g_rx_data4;
    }
L_0137ce: ;
}

/* 0x0137d4 -- WLAN-Symbol nach Signalstaerke */
void draw_wifi_strength(void)
{
    if (g_net_link_a != 0) {
        switch ((uint16_t)(int8_t)g_wifi_strength) {
        case 0:
        case 1:
            draw_icon8(8, 0xd54eu, 0, 0);
            return;
        case 2:
            draw_icon8(8, 0xd556u, 0, 0);
            return;
        case 3:
            draw_icon8(8, 0xd55eu, 0, 0);
            break;
        default:
            break;
        }
    }
}

/* 0x01382c -- Wiederhol- und Zufallsanzeige */
void set_play_mode_flags(uint8_t arg0)
{
    switch ((uint16_t)(int8_t)arg0) {
    case 1:
        g32_3814 = 0xfffffffful;
        g8_1949 = 0;
        break;
    case 3:
        g8_1949 = 1;
        break;
    case 2:
        g8_1949 = 0;
        g8_1948 = 0;
        break;
    case 5:
        g8_1948 = 1;
        break;
    case 4:
        g8_1948 = 0;
        break;
    default:
        break;
    }
    if (g32_3814 == 0xfffffffful && g8_1949 != 0 && g8_1948 != 0 && g_ui_page != PAGE_NETLINK) {
        if (g_auto_adjust == 1) {
            g32_3814 = 0x64ul;
        } else {
            g32_3814 = 0x107ac00ul;
        }
    }
}

/* 0x0138d4 -- Empfangenen Frame auswerten (Registerverteiler) */
void link_dispatch(void)
{
    uint8_t v4, v5, v6, v7, v10, v11, i;
    uint16_t j, v16, t22, t26, t30, t34, t38;
    uint32_t t20, t21, t23, t25, t27, t29, t31, t33, t35, t37;
    uint32_t t39, t41, t42, t44, t45, t47, t48, t50, t51, t56;
    uint32_t t67;
    volatile struct { uint8_t buf20[20], buf40[20], buf60[330]; } loc __attribute__((aligned(2)));

    if (g_rx_type == 1) {
        MEM16(ADDR(loc.buf60) + 320) = g_rx_reg;
        switch (MEM16(ADDR(loc.buf60) + 320)) {
        case 0xe2:
            if (g_rx_v1 == 1) {
                uart1_puts(TXT_GET_REG_226);
                system_power_off(1, 0);
            }
            break;
        case 0x11:
            uart1_puts(TXT_GETSYSCOMMAND_11);
            sprintf_ram(text_buf, TXT_BCO_READY_AT, g_start_progress);
            uart1_puts(text_buf);
            g_stream_running = 0;
            MEM16(ADDR(loc.buf60) + 318) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 318)) {
            case 0x21:
                g8_18e9 = 0;
                g16_3844 = 0xffffu;
                PIN_HIGH(RAIL_B11);
                PIN_LOW(RAIL_B13);
                PIN_LOW(RAIL_F1);
                delay_poll(65500u);
                delay_poll(65500u);
                delay_poll(65500u);
                delay_poll(65500u);
                delay_poll(65500u);
                delay_poll(65500u);
                PIN_HIGH(USB_TO_HOST);
                PIN_HIGH(RAIL_B13);
                PIN_HIGH(RAIL_F1);
                rtc_write(0x0d, 0x80);
                g8_0a68 = 0;
                if (g_ui_page == PAGE_NETLINK) {
                    if (g_module_ready == 0) {
                        g_module_ready = 1;
                    }
                    if (g_netlink_item == 0) {
                        reg_write(REG_DRC, 0x9d, 0);
                    } else {
                        g_netlink_item = 3;
                        g16_386a = 0x6270;
                    }
                } else {
                    g_cne_step = 0;
                    reg_write(REG_DRC_LINES, 0, 1);
                    dsp_init_flash();
                    dsp_boot_check();
                    dsp_init();
                    amp_init();
                    touch_read(0x56, 4);
                    if (SOURCE_IS_NETWORK()) {
                        g16_382a = 800;
                    }
                    if (g_ui_page == PAGE_NETWORK) {
                        ui_set_page(PAGE_MESSAGE);
                        g_menu_exit = 1;
                    } else {
                        ui_set_page(PAGE_HOME);
                    }
                    g_module_ready = 1;
                    g_link_flags |= 0x80;
                    g_link_timer = 0;
                    if (g16_36c6 == 1) {
                        g16_3c2a = 1;
                        g16_36da = 1;
                    }
                    cne_command(TXT_KEY_CONTRAST, 1, 0xc7c0u);
                    cne_command(TXT_COMMUNICATIONSETTINGS_SHELL, 1, 0xc7c0u);
                    cne_command(TXT_KEY_MAXVOL, 1, 0xc7c0u);
                    cne_command(TXT_KEY_STARVOLUME, 1, 0xc7c0u);
                    cne_command(TXT_KEY_CURRENTVOLUME, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCE, 1, 0xc7c0u);
                    cne_command(TXT_KEY_AUTOADJUST, 1, 0xc7c0u);
                    cne_command(TXT_KEY_TIMEZONE, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SUMMERTIME, 1, 0xc7c0u);
                    cne_command(TXT_KEY_FRIENDYNAME, 1, 0xc7c0u);
                    cne_command(TXT_KEY_LANGUAGE, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SLEEPTIME, 1, 0xc7c0u);
                    cne_command(TXT_SYSTEMHOST_HOSTVERSION, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME1, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME2, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME3, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME4, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME5, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME6, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME7, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME8, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME9, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME10, 1, 0xc7c0u);
                    cne_command(TXT_KEY_SOURCENAME11, 1, 0xc7c0u);
                    cne_command(TXT_NETWORKING_IPCFG_DEVICENAME, 1, 0xc7c0u);
                    cne_command(TXT_KEY_COUNTRY, 1, 0xc7c0u);
                    cne_command(TXT_KEY_AUTOSTANDBY, 1, 0xc7c0u);
                    cne_command(TXT_KEY_NETWORKSETUP, 1, 0xc7c0u);
                    cne_command(TXT_KEY_LANGUAGESETUP, 1, 0xc7c0u);
                    cne_command(TXT_KEY_CLOCKSETUP, 1, 0xc7c0u);
                    oled_contrast(g_contrast);
                    if (g8_380d == 0) {
                        g8_380d = 1;
                        rtc_write(2, 0);
                        rtc_write(3, 0);
                        rtc_write(4, 0);
                    }
                    g16_37ea = rtc_read_clock();
                    set_status_led(4);
                    if (g16_3836 != 0) {
                        while (g_start_progress <= 98) {
                            buffer_service();
                        }
                        g16_3836 = 0;
                        g_start_progress = 0;
                    }
                }
                g16_37f4 = 800;
                g16_37f6 = 800;
                set_play_mode_flags(1);
                if (g_net_link_a == 0 && g_net_link_b == 0) {
                    draw_icon8(8, 0xd546u, 0, 0);
                }
                break;
            case 0x23:
                uart1_puts(TXT_BOOTLOADER_2);
                g8_0a68 = 1;
                if (g_module_ready == 0) {
                    g8_0a79 = 1;
                    g_module_ready = 1;
                }
                g_link_flags |= 0x80;
                g_link_timer = 0;
                if (g_update_state != 255 && g_update_state == 0) {
                    g_update_state = 1;
                }
                break;
            case 0x24:
                uart1_puts(TXT_SYSTEM_ERROR);
                led_set_noop(8, 0, 1, 0, 0, 0, 0, 0);
                break;
            case 0x25:
                uart1_puts(TXT_REQUEST_A_REBOOT);
                reg_write(0x28, 0x24, 0x20);
                if (g_ui_page != PAGE_NETLINK) {
                    link_wait_module_boot();
                    g_cne_step = 0;
                    if (g_ui_page == PAGE_NETWORK) {
                        draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
                    }
                }
                break;
            case 0x26:
                PIN_LOW(AMP_ENABLE);
                uart1_puts(TXT_0X26_FOR_APP_GOTO_BL2);
                reg_write(0x28, 0x21, 0x20);
                delay(60000u);
                timer2_stop();
                timer3_stop();
                timer4_stop();
                timer5_stop();
                uart1_close();
                uart2_close();
                delay(30000u);
                jump_to(0x200);
                /* fallthrough */
            default:
                uart1_puts(TXT_EXCEPTION);
                break;
            }
            break;
        case 0x32:
            sprintf_ram(text_buf, TXT_0X32_0X_0X, g_rx_v1, g_rx_v2);
            uart1_puts(text_buf);
            if (g_ui_page == PAGE_NETLINK && (g_rx_v1 == 0x31 || g_rx_v1 == 0x32 || g_rx_v1 == 0x33) &&
                g_rx_v2 == 0x32 && g_netlink_item == 3) {
                g_netlink_item = 4;
                g8_3868 = 1;
            }
            MEM16(ADDR(loc.buf60) + 316) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 316)) {
            case 0x30:
                uart1_puts(TXT_NO_IP_ADDRESS_ASSIGNED_AUTO_IP_OR_DH);
                if (SOURCE_IS_NETWORK() && (g_net_link_b != 0 || g_net_link_a != 0)) {
                    g_scroll_pos = 0;
                }
                g_net_link_b = 0;
                g_net_link_a = 0;
                g16_3c2a = 1;
                g8_093b = 0;
                draw_icon8(8, 0xd546u, 0, 0);
                set_play_mode_flags(4);
                if (g_ui_page == PAGE_WIFI_SHARING && g8_38ba == 0 && g8_38bc == 1) {
                    g8_38bc = 0;
                    g_ui_timeout = 0x2ee0;
                }
                if (SOURCE_IS_NETWORK()) {
                    g_connection_lost = 1;
                    g_display_text_shown = 0;
                    g_screen_timer = 4000;
                    g_buffering = 0;
                    g8_3812 = 0;
                }
                break;
            case 0x31:
                uart1_puts(TXT_STATIC_IP_ADDRESS_ASSIGNED);
                g16_36c6 = 0;
                g16_36c8 = 0;
                g8_093b = 0;
                uart1_puts(TXT_DHCP_OFF);
                copy_bytes(0x25c6, TXT_DHCP_OFF_CAFA, 10);
                g8_36ee = 1;
                if (g_rx_v2 == 0x31) {
                    g8_093a = 1;
                    g_net_link_b = 1;
                    draw_icon8(8, 0x222a, 0, 0);
                } else if (g_rx_v2 == 0x32) {
                    g8_093a = 0;
                    g_net_link_a = 1;
                    draw_wifi_strength();
                    g_ctl_reply0 = 0x11;
                    g_ctl_reply1 = 0;
                    g_ctl_reply2 = 0;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                }
                if (g_play_state == 2 && g_dsp_absent == 0 && g8_0a79 == 0 && g_ui_page != PAGE_STANDBY) {
                    server_connect();
                }
                g16_3848 = 600;
                g16_384a = 0;
                set_play_mode_flags(5);
                if (g_ui_page == PAGE_WIFI_SHARING && g8_38ba == 0) {
                    g8_38ba = 1;
                    g8_38bb = 1;
                }
                break;
            case 0x32:
                uart1_puts(TXT_DHCP_IP_ADDRESS_ASSIGNED);
                g16_36c6 = 0;
                g16_36c8 = 0;
                g16_3c2a = 0;
                g8_093b = 0;
                uart1_puts(TXT_DHCP_ON);
                copy_bytes(0x25c6, TXT_DHCP_ON_CB2A, 9);
                g8_36ee = 1;
                if (g_rx_v2 == 0x31) {
                    g8_093a = 1;
                    g_net_link_b = 1;
                    draw_icon8(8, 0x222a, 0, 0);
                } else if (g_rx_v2 == 0x32) {
                    g8_093a = 0;
                    g_net_link_a = 1;
                    draw_wifi_strength();
                    g_ctl_reply0 = 0x11;
                    g_ctl_reply1 = 0;
                    g_ctl_reply2 = 0;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                }
                if (g_play_state == 2 && g_ui_page != PAGE_STANDBY) {
                    server_connect();
                }
                g16_3848 = 600;
                g16_384a = 0;
                set_play_mode_flags(5);
                if (g_ui_page == PAGE_WIFI_SHARING && g8_38ba == 0) {
                    g8_38ba = 1;
                    g8_38bb = 1;
                }
                break;
            case 0x33:
                uart1_puts(TXT_AUTO_IP_ADDRESS_ASSIGNED);
                g16_36c6 = 0;
                g16_36c8 = 0;
                g8_093b = 1;
                uart1_puts(TXT_AUTO_IP);
                copy_bytes(0x25c6, TXT_DHCP_ON_CB2A, 9);
                g8_36ee = 1;
                if (g_rx_v2 == 0x31) {
                    g8_093a = 1;
                    g_net_link_b = 1;
                    draw_icon8(8, 0x222a, 0, 0);
                } else if (g_rx_v2 == 0x32) {
                    g8_093a = 0;
                    g_net_link_a = 1;
                    draw_wifi_strength();
                    g_ctl_reply0 = 0x11;
                    g_ctl_reply1 = 0;
                    g_ctl_reply2 = 0;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                }
                set_play_mode_flags(4);
                break;
            default:
                break;
            }
            ui_refresh(0x36, 1);
            break;
        case 0x51:
            sprintf_ram(text_buf, TXT_REGISTER_81_0X_0X, g_rx_v1, g_rx_v2);
            uart1_puts(text_buf);
            MEM16(ADDR(loc.buf60) + 314) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 314)) {
            case 0x2a:
                uart1_puts(TXT_STREAMFILETYPE_AIRPLAY);
                if (g_source == SRC_AIRPLAY) {
                    g_stream_running = 1;
                    if (g8_383e != 0) {
                        g8_383e = 0;
                        ui_refresh(0x49, 1);
                    }
                    key_enter();
                    key_enter();
                }
                g16_37f4 = 800;
                g16_0a76 = 42;
                break;
            case 0x27:
                uart1_puts(TXT_STREAMFILETYPE_IPOD_OVER_USB);
                g16_0a76 = 39;
                break;
            case 0x20:
                uart1_puts(TXT_STREAMFILETYPE_INTERNAL_RADIO);
                g16_37f8 = 400;
                if (SOURCE_IS_NETWORK()) {
                    if (g_net_muted == 0 && g_amp_mute_flag != 0) {
                        amp_unmute();
                    } else if (g_net_muted == 1 && g_amp_mute_flag == 0) {
                        amp_mute();
                    }
                    g_stream_running = 1;
                    if (g8_383e != 0) {
                        g8_383e = 0;
                        ui_refresh(0x49, 1);
                    }
                }
                g_buffering = 0;
                draw_icon8(0x14, 0x2296, 0x32, 0);
                g_anim_frame = 0;
                g16_0a76 = 32;
                reg_write(REG_DRC, 0xba, 0);
                break;
            case 0x22:
                uart1_puts(TXT_STREAMFILETYPE_USB);
                g16_0a76 = 34;
                draw_icon8(0x14, 0x2296, 0x32, 0);
                break;
            case 0x21:
                uart1_puts(TXT_STREAMFILETYPE_UPNP);
                g16_0a76 = 33;
                break;
            case 0x2f:
                uart1_puts(TXT_STREAMFILETYPE_DMR);
                if (g_source == 7) {
                    g_stream_running = 1;
                    if (g8_383e != 0) {
                        g8_383e = 0;
                        ui_refresh(0x49, 1);
                    }
                }
                draw_text_centered(SOURCE_NAME(g_source), 0, 0, 0);
                g16_37f6 = 400;
                g16_0a76 = 47;
                break;
            default:
                uart1_puts(TXT_STREAMFILETYPE_NONE);
                g16_0a76 = 0;
                break;
            }
            if (g_ui_page == PAGE_STANDBY) {
                g_ui_page = g8_3ab3;
                g16_37fc = 0;
                g_sleep_countdown = 0xfffffffful;
                uart1_puts(TXT_EXIST_STANDBY_MODE);
                standby_control(0);
            }
            break;
        case 0x6a:
            sprintf_ram(text_buf, TXT_REGISTER_106_0X_0X, g_rx_v1, g_rx_v2);
            uart1_puts(text_buf);
            if (g_rx_v2 == 0x30) {
                if (g_ui_page == PAGE_WPS) {
                    g_menu_wps_item = 16;
                    g_wps_timer = 0;
                    g8_36fa = 1;
                } else if (g_ui_page == PAGE_WPS_BUTTON) {
                    g_wps_button_state = 1;
                    g8_386d = 1;
                    g_wps_button_timer = 0;
                }
            } else if (g_ui_page == PAGE_WPS) {
                g_menu_wps_item = 17;
                g_wps_timer = 0;
                g8_36fa = 1;
            } else if (g_ui_page == PAGE_WPS_BUTTON) {
                if (g_rx_v2 == 0x35) {
                    uart1_puts(TXT_WPS_TIMEOUT_QQ);
                    g_wps_button_state = 2;
                    g8_386d = 1;
                    g_wps_button_timer = 0;
                } else {
                    g_wps_button_state = 3;
                    g8_386d = 1;
                    g_wps_button_timer = 0;
                }
            }
            if (g_rx_v2 == 0x40) {
                if (g_ui_page == PAGE_NETLINK) {
                    g_netlink_item = 1;
                    g8_3868 = 1;
                }
            } else if (g_rx_v2 == 0x42 && g_ui_page == PAGE_NETLINK) {
                g_netlink_item = 2;
                g8_3868 = 1;
            }
            if (g_rx_v2 == 0x33 || g_rx_v2 == 0x34) {
                g16_36c8 = 0;
                led_reset();
            } else if (g_rx_v2 == 0x41) {
                uart1_puts(TXT_0X41_JBC_FAILURE);
                g16_36c6 = 0;
                led_reset();
            } else if (g_rx_v2 == 0x20 || g_rx_v2 == 0x23 || g_rx_v2 == 0x24 || g_rx_v2 == 0x25) {
                led_reset();
            } else if (g_rx_v2 == 0x21 || g_rx_v2 == 0x22 || g_rx_v2 == 0x30 || g_rx_v2 == 0x40) {
                sprintf_ram(text_buf, TXT_READANSWERPACKET_3_0X, g_rx_v2);
                uart1_puts(text_buf);
                g16_36e2 = 0;
            } else if (g_rx_v2 == 0x44) {
                uart1_puts(TXT_THE_LAPTOP_OR_PC_IS_CONNECT_TO_THE_D);
                g16_386a = 0xffffu;
            } else if (g_rx_v2 == 0x42) {
                uart1_puts(TXT_JBC_SUCCESS);
            } else {
                sprintf_ram(text_buf, TXT_READANSWERPACKET_3_0X, g_rx_v2);
                uart1_puts(text_buf);
                if (g_rx_v2 == 0x81) {
                    g8_384f = 1;
                    if (g_ui_page != PAGE_HOME) {
                        g_menu_exit = 1;
                    }
                } else if (g_rx_v2 == 0x82 && g8_384f == 1 && g_ui_page == PAGE_WIFI_SHARING) {
                    g8_38ba = 2;
                    g8_38bb = 1;
                }
            }
            break;
        case 0x52:
            sprintf_ram(text_buf, TXT_REGISTER_82_0X_0X, g_rx_v1, g_rx_v2);
            uart1_puts(text_buf);
            break;
        case 0x7a:
            sprintf_ram(text_buf, TXT_REGISTER_122_0X, g_rx_v1);
            uart1_puts(text_buf);
            if (g_rx_v1 == 0) {
                g8_0a75 = 0;
                g8_0a74 = 0;
                g_ipod_docked = 0;
                uart1_puts(TXT_IPOD_UNDOCK);
                g16_3a68 = 0;
                g8_36fb = 0;
                if (g_source == SRC_IPOD) {
                    g16_3810 = 0;
                    g_display_text_shown = 0;
                }
                ui_refresh(0x4f, 1);
                set_status_led(1);
                if (g8_384f == 1 && g_ui_page == PAGE_WIFI_SHARING) {
                    g8_38ba = 2;
                    g8_38bb = 1;
                }
            } else if (g_rx_v1 == 1) {
                g8_0a75 = 0;
                g_ipod_docked = 2;
                if (g_source == SRC_IPOD || g_source == 4) {
                    g16_3810 = 1200;
                }
                ui_refresh(0x4f, 1);
            } else if (g_rx_v1 == 3 && ((int16_t)g16_3858 <= 0 || g_source == SRC_IPOD)) {
                g8_3812 = 0;
                g_screen_timer = 4000;
                g_ipod_docked = 1;
                uart1_puts(TXT_IPOD_DOCK);
                g16_3858 = 0xffffu;
                if (g_source == SRC_IPOD) {
                    g16_3810 = 0;
                }
                set_status_led(2);
                if (g_source == SRC_IPOD) {
                    g16_382e = 800;
                    g16_382a = 0xffffu;
                    g16_382c = 0xffffu;
                }
                if (g_source == 7) {
                    reg_write(REG_DRC, 0x9a, 0);
                    reg_write(REG_DRC, 4, 0);
                    reg_write(REG_DRC, 0x1e, 0);
                }
            }
            break;
        case 0xe3:
            if (g_rx_v1 == 1) {
                uart1_puts(TXT_PREVENT);
                if (g_source != SRC_AIRPLAY) {
                    reg_write(REG_DRC, DRC_RELEASE, 0);
                    uart1_puts(TXT_0XE1);
                }
            } else if (g_rx_v1 == 4) {
                uart1_puts(TXT_BUSY);
                if (g_source != SRC_AIRPLAY) {
                    uart1_puts(TXT_0XDF);
                    reg_write(REG_DRC, DRC_PLAY, 0);
                }
            } else if (g_rx_v1 == 0) {
                uart1_puts(TXT_ALLOW);
                if (g_source == SRC_AIRPLAY) {
                    uart1_puts(TXT_0XE2);
                    reg_write(REG_DRC, DRC_ENABLE, 0);
                } else if (g_source == SRC_IPOD && g16_3702 == 1) {
                    delay(65535u);
                    delay(65535u);
                    delay(65535u);
                    delay(35535u);
                    uart1_puts(TXT_IPOD_DOCK_CHANGE_TO_REMOTE);
                    g16_3702 = 0;
                }
            }
            break;
        case 0x37:
            if (g_rx_v1 == 0x31) {
                uart1_puts(TXT_DHCP_ON_CDC6);
                copy_bytes(0x25c6, TXT_DHCP_ON_CB2A, 9);
            } else if (g_rx_v1 == 0x30) {
                uart1_puts(TXT_DHCP_OFF_CDD1);
                copy_bytes(0x25c6, TXT_DHCP_OFF_CAFA, 10);
            }
            g8_36ee = 1;
            break;
        case 0x29:
            MEM16(ADDR(loc.buf60) + 312) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 312)) {
            case 0x20:
                uart1_puts(TXT_UPDATE_OK);
                goto L_014826;
            case 0x21:
                MEM16(ADDR(loc.buf60) + 310) = g_rx_v2;
                switch (MEM16(ADDR(loc.buf60) + 310)) {
                case 0x20:
                    uart1_puts(TXT_DOWNLOAD_OK);
                    if (g_update_state != 11) {
                        goto L_014826;
                    }
                    g_update_step++;
                    g_update_state = 4;
                    goto L_014826;
                case 0x21:
                    uart1_puts(TXT_DOWNLOAD_ERROR_CRC_ERROR);
                    goto L_014826;
                case 0x22:
                    uart1_puts(TXT_DECRYPTION_ERROR);
                    goto L_014826;
                case 0x23:
                    uart1_puts(TXT_NO_NETWORK_CONNECTION);
                    goto L_014826;
                case 0x24:
                    uart1_puts(TXT_NO_USB_MEDIA_PRESENT);
                    goto L_014826;
                case 0x25:
                    uart1_puts(TXT_FILE_NOT_FOUND);
                    goto L_014826;
                case 0x26:
                    uart1_puts(TXT_OUT_OF_MEMORY);
                    goto L_014826;
                default:
                    goto L_014826;
                }
                break;
            case 0x22:
                g8_38b6 = 1;
                sprintf_ram(text_buf, TXT_UPDATE_PROGRESS, g_rx_v2);
                uart1_puts(text_buf);
                sprintf_ram(text_buf, TXT_EIMG_MIN, g_rx_v2, g_dl_minutes);
                draw_text_centered(text_buf, 0, 0, 0);
                /* fallthrough */
            default:
                goto L_014826;
            }
            break;
        case 0x9b:
L_014826: ;
            MEM16(ADDR(loc.buf60) + 308) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 308)) {
            case 1:
                g_net_state = 3;
                copy_bytes(text_buf, TXT_DPMS_LOGIN_OK, 19);
                if (g_update_state == 3) {
                    g_update_state = 4;
                }
                break;
            case 2:
                g_net_state = 4;
                copy_bytes(text_buf, TXT_DPMS_LOGIN_NG, 19);
                g_update_error = 1;
                g_update_state = 5;
                break;
            case 3:
                g_net_state = 5;
                copy_bytes(text_buf, TXT_DPMS_BUSY, 15);
                g_update_error = 2;
                g_update_state = 5;
                break;
            case 4:
                g_net_state = 6;
                copy_bytes(text_buf, TXT_DPMS_CONNCTION_ERROR, 26);
                g_update_error = 3;
                g_update_state = 5;
                break;
            default:
                break;
            }
            uart1_puts(text_buf);
            break;
        case 0x9e:
            MEM16(ADDR(loc.buf60) + 306) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 306)) {
            case 1:
                g_net_state = 20;
                g_update_state = 9;
                copy_bytes(text_buf, TXT_DPMS_DOWNLOAD_OK, 22);
                break;
            case 2:
                g_net_state = 21;
                g_update_state = 10;
                copy_bytes(text_buf, TXT_DPMS_DOWNLOAD_NG, 22);
                break;
            case 3:
                g_net_state = 22;
                g_update_state = 10;
                copy_bytes(text_buf, TXT_DPMS_BUSY, 15);
                break;
            case 4:
                copy_bytes(text_buf, TXT_DPMS_CONNSCTION_ERROR, 27);
                g_net_state = 23;
                g_update_state = 10;
                break;
            default:
                break;
            }
            uart1_puts(text_buf);
            break;
        case 0xf7:
            uart1_puts(TXT_GET_IPOD_POWER_AND_BATTERY_STATUS);
            MEM16(ADDR(loc.buf60) + 304) = g_rx_v1;
            switch (MEM16(ADDR(loc.buf60) + 304)) {
            case 3:
                uart1_puts(TXT_EXTERNAL_POWER_NO_CHARGING);
                break;
            case 4:
                uart1_puts(TXT_EXTERNAL_POWER_BATTERY_CHARGING);
                break;
            case 5:
                uart1_puts(TXT_EXTERNAL_POWER_BATTERY_CHARGED);
                break;
            default:
                uart1_puts(TXT_UNKNOW);
                break;
            }
            uart1_puts(TXT_CRLF);
            break;
        default:
            break;
        }
        g_rx_type = 0;
        g_rx_reg = 0;
        g_rx_v1 = 0;
        g_rx_v2 = 0;
        g_link_flags &= ~8u;
    } else if (g_rx_type == 3) {
        v16 = 0;
        v16 = (g_rx_v2 << 8) + g_rx_v1;
        MEM16(ADDR(loc.buf60) + 302) = g_rx_reg;
        switch (MEM16(ADDR(loc.buf60) + 302)) {
        case 0xcf:
            fill_bytes(ADDR(loc.buf20), 0, 20);
            v11 = 0;
            v10 = 0;
            strncpy_(ADDR(loc.buf20), rx_data, v16);
            uart1_puts(TXT_NTP);
            uart1_puts(ADDR(loc.buf20));
            uart1_puts(0xbd30u);
            g_clock_seconds = 0ul;
            v11 = strlen_(ADDR(loc.buf20));
            for (i = 0; i < v11; i++) {
                t20 = (uint32_t)i * (uint32_t)1u;
                MEM16(ADDR(loc.buf60) + 322) = t20;
                MEM16(ADDR(loc.buf60) + 324) = t20 >> 16;
                if (U32(MEM16(ADDR(loc.buf60) + 322), MEM16(ADDR(loc.buf60) + 324)) <= 9ul) {
                    switch (MEM16(ADDR(loc.buf60) + 322)) {
                    case 0:
                        t21 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t22 = t21;
                        t23 = (uint32_t)t22 * (uint32_t)0xca00u;
                        g_clock_seconds += U32((uint16_t)t23,
                                               (uint16_t)(t23 >> 16) + t22 * 0x3b9a + (uint16_t)(t21 >> 16) * 0xca00u);
                        break;
                    case 1:
                        t25 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t26 = t25;
                        t27 = (uint32_t)t26 * (uint32_t)0xe100u;
                        g_clock_seconds += U32((uint16_t)t27,
                                               (uint16_t)(t27 >> 16) + t26 * 1525 + (uint16_t)(t25 >> 16) * 0xe100u);
                        break;
                    case 2:
                        t29 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t30 = t29;
                        t31 = (uint32_t)t30 * (uint32_t)0x9680u;
                        g_clock_seconds += U32((uint16_t)t31,
                                               (uint16_t)(t31 >> 16) + t30 * 152 + (uint16_t)(t29 >> 16) * 0x9680u);
                        break;
                    case 3:
                        t33 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t34 = t33;
                        t35 = (uint32_t)t34 * (uint32_t)0x4240u;
                        g_clock_seconds += U32((uint16_t)t35,
                                               (uint16_t)(t35 >> 16) + t34 * 15 + (uint16_t)(t33 >> 16) * 0x4240);
                        break;
                    case 4:
                        t37 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t38 = t37;
                        t39 = (uint32_t)t38 * (uint32_t)0x86a0u;
                        g_clock_seconds += U32((uint16_t)t39,
                                               (uint16_t)(t39 >> 16) + t38 + (uint16_t)(t37 >> 16) * 0x86a0u);
                        break;
                    case 5:
                        t41 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t42 = (uint32_t)(uint16_t)t41 * (uint32_t)0x2710u;
                        g_clock_seconds += U32((uint16_t)t42,
                                               (uint16_t)(t42 >> 16) + (uint16_t)(t41 >> 16) * 0x2710);
                        break;
                    case 6:
                        t44 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t45 = (uint32_t)(uint16_t)t44 * (uint32_t)0x3e8u;
                        g_clock_seconds += U32((uint16_t)t45, (uint16_t)(t45 >> 16) + (uint16_t)(t44 >> 16) * 1000);
                        break;
                    case 7:
                        t47 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t48 = (uint32_t)(uint16_t)t47 * (uint32_t)0x64u;
                        g_clock_seconds += U32((uint16_t)t48, (uint16_t)(t48 >> 16) + (uint16_t)(t47 >> 16) * 100);
                        break;
                    case 8:
                        t50 = (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        t51 = (uint32_t)(uint16_t)t50 * (uint32_t)0x0au;
                        g_clock_seconds += U32((uint16_t)t51, (uint16_t)(t51 >> 16) + (uint16_t)(t50 >> 16) * 10);
                        break;
                    case 9:
                        g_clock_seconds += (uint32_t)(int16_t)(loc.buf20[i] + 0xffd0u) * (uint32_t)1u;
                        break;
                    }
                }
            }
            g_clock_seconds = umodsi3_(g16_37c2, g16_37c4, 0x5180, 1);
            g_rtc_hour = udivsi3_(g16_37c2, g16_37c4, 0xe10, 0);
            t56 = umodsi3_(g16_37c2, g16_37c4, 0xe10, 0);
            g_rtc_minute = udivsi3_((uint16_t)t56, (uint16_t)(t56 >> 16), 0x3c, 0);
            g_rtc_second = umodsi3_(g16_37c2, g16_37c4, 0x3c, 0);
            v11 = (uint16_t)g_rtc_second / 10;
            v10 = (uint16_t)g_rtc_second % 10;
            rtc_write(2, (v11 << 4) | v10);
            v11 = (uint16_t)g_rtc_minute / 10;
            v10 = (uint16_t)g_rtc_minute % 10;
            rtc_write(3, (v11 << 4) | v10);
            v11 = (uint16_t)g_rtc_hour / 10;
            v10 = (uint16_t)g_rtc_hour % 10;
            rtc_write(4, (v11 << 4) | v10);
            if (g_ui_page == PAGE_CLOCK_4) {
                g_clock_sync_state = 1;
                g8_36f3 = 1;
            }
            if (g8_3812 == 1) {
                g_screen_timer = rtc_read_clock();
                oled_show_clock(0);
            }
            ui_refresh(0x35, 1);
            g_clock_setup = 1;
            ui_refresh(0x6a, 1);
            break;
        case 0x47:
            if (g8_0a7a != 0) {
                uart1_puts(TXT_BEGIN);
                for (j = 0; (int16_t)j < (int16_t)v16; j++) {
                    uart1_putc(MEM8(j + 4 + 6474));
                }
                uart1_puts(TXT_CRLF);
                uart1_puts(TXT_END);
            }
            parse_now_playing(0x194a, v16);
            break;
        case 0xf1:
            t67 = 0xfffffffeul + (uint32_t)g_rx_data0 * (uint32_t)1u;
            MEM16(ADDR(loc.buf60) + 326) = t67;
            MEM16(ADDR(loc.buf60) + 328) = t67 >> 16;
            if (U32(MEM16(ADDR(loc.buf60) + 326), MEM16(ADDR(loc.buf60) + 328)) <= 0x14ul) {
                switch (MEM16(ADDR(loc.buf60) + 326)) {
                case 0x10:
                    g_ctl_reply0 = 0x12;
                    g_ctl_reply1 = g8_3cf8;
                    g_ctl_reply2 = g8_3cf9;
                    g_ctl_reply3 = 0;
                    reg_write_block(REG_CTL_REPLY, 4, ctl_reply);
                    break;
                case 0x0c:
                    touch_read(0x56, 4);
                    g_ctl_reply0 = 0x0e;
                    g_ctl_reply1 = g8_3bfc;
                    g_ctl_reply2 = g8_3bfd;
                    g_ctl_reply3 = 0;
                    reg_write_block(REG_CTL_REPLY, 4, ctl_reply);
                    break;
                case 0x0e:
                    g_ctl_reply0 = 0x10;
                    g_ctl_reply1 = g8_3829;
                    g_ctl_reply2 = 0;
                    g_ctl_reply3 = 0;
                    reg_write_block(REG_CTL_REPLY, 4, ctl_reply);
                    break;
                case 0x0d:
                    rtc_read(2, 3);
                    g_ctl_reply0 = 0x0f;
                    g_ctl_reply1 = (g8_3c01 & 0x0fu) + ((int16_t)(g8_3c01 & 0x30u) >> 4) * 10u;
                    g_ctl_reply2 = (g8_3c00 & 0x0fu) + ((int16_t)(g8_3c00 & 0x70u) >> 4) * 10u;
                    g_ctl_reply3 = (g8_3bff & 0x0fu) + ((int16_t)(g8_3bff & 0x70u) >> 4) * 10u;
                    reg_write_block(REG_CTL_REPLY, 4, ctl_reply);
                    break;
                case 0x0f:
                    sprintf_ram(text_buf, TXT_WIFIQUALITY, g_rx_data1);
                    uart1_puts(text_buf);
                    g_wifi_strength = g_rx_data1;
                    draw_wifi_strength();
                    break;
                case 9:
                    if (g_rx_data1 == 1) {
                        g8_3c65 = 1;
                    } else {
                        g8_3c65 = 0;
                    }
                    break;
                case 0x0a:
                    if (g_rx_data1 == 1) {
                        g8_3c66 = 1;
                    } else {
                        g8_3c66 = 0;
                    }
                    break;
                case 8:
                    if (g_rx_data1 == 1) {
                        uart1_puts(TXT_TEST_MODE_ON);
                        g8_36ba = 1;
                    } else if (g_rx_data1 == 0) {
                        uart1_puts(TXT_TEST_MODE_OFF);
                        g8_36ba = 0;
                    }
                    break;
                case 1:
                    if (g_rx_data1 == 0) {
                        if (g8_36ba != 0) {
                            oled_clear();
                        }
                    } else if (g_rx_data1 == 1) {
                        if (g8_36ba != 0) {
                            oled_fill();
                        }
                    } else if (g_rx_data1 == 2 && g8_36ba != 0) {
                        oled_clear();
                        g_redraw_home = 1;
                        g_source = SRC_AUX;
                        source_changed();
                    }
                    break;
                case 5:
                    g_ctl_reply0 = 7;
                    g_ctl_reply1 = g8_371f;
                    g_ctl_reply2 = g16_3720;
                    g_ctl_reply3 = g8_3722;
                    reg_write_block(REG_CTL_REPLY, 4, ctl_reply);
                    break;
                case 6:
                    if (g_rx_data1 == 1) {
                        g8_36bf = 1;
                    } else if (g_rx_data1 == 0) {
                        g8_36bf = 0;
                    }
                    break;
                case 7:
                    if (g_rx_data1 == 1) {
                        g8_36c0 = 1;
                    } else if (g_rx_data1 == 0) {
                        g8_36c0 = 0;
                    }
                    break;
                case 2:
                    if (g_source != SRC_AUX) {
                        g_prev_source = g_source;
                        g_redraw_home = 1;
                        g_source = SRC_AUX;
                        source_changed();
                    }
                    g_ctl_reply0 = g_rx_data1;
                    g_ctl_reply1 = g_rx_data2;
                    volume_set(g_ctl_reply1);
                    break;
                case 0:
                    if (g_source != SRC_IPOD) {
                        g_prev_source = g_source;
                        g_redraw_home = 1;
                        g_source = SRC_IPOD;
                        source_changed();
                    }
                    g_ctl_reply0 = g_rx_data1;
                    g_ctl_reply1 = g_rx_data2;
                    volume_set(g_ctl_reply1);
                    break;
                case 3:
                    g_prev_source = g_source;
                    if (g_source != 4) {
                        g_redraw_home = 1;
                        g_source = 4;
                        source_changed();
                    }
                    g_ctl_reply0 = g_rx_data1;
                    g_ctl_reply1 = g_rx_data2;
                    volume_set(g_ctl_reply1);
                    break;
                case 0x14:
                    system_power_off(1, 0);
                    break;
                default:
                    break;
                }
            }
            break;
        case 0xf0:
            handle_remote_command();
            break;
        case 0x25:
            str_clear(0x3a2d);
            strncpy_(0x3a2d, rx_data, 13);
            g8_3a3a = 0;
            uart1_puts(0x3a2d);
            strcpy_(0x3a83, 0x3a2d);
            g16_36b6 = 1;
            break;
        case 0x26:
            str_clear(0x3a6e);
            strncpy_(0x3a6e, rx_data, 13);
            g8_3a7b = 0;
            break;
        case 0x33:
            fill_bytes(ADDR(loc.buf40), 0, 20);
            strncpy_(0x2656, rx_data, v16);
            g16_2676 = oled_text_width_ram(0x2656);
            uart1_puts(TXT_MAC_ADDRESS);
            uart1_puts(ADDR(loc.buf40));
            uart1_puts(TXT_CRLF);
            reg_read_req(0x37);
            g8_36ee = 1;
            break;
        case 0x38:
            fill_bytes(ADDR(loc.buf60), 0, 300);
            strncpy_(0x25ea, rx_data, v16);
            g16_260a = oled_text_width_ram(0x25ea);
            uart1_puts(TXT_IP_ADDRESS);
            uart1_puts(ADDR(loc.buf60));
            uart1_puts(TXT_CRLF);
            break;
        case 0x3e:
            fill_bytes(ADDR(loc.buf60), 0, 300);
            strncpy_(0x260e, rx_data, v16);
            g16_262e = oled_text_width_ram(0x260e);
            uart1_puts(TXT_PRIMARY_DNS);
            uart1_puts(ADDR(loc.buf60));
            uart1_puts(TXT_CRLF);
            g8_36ee = 1;
            break;
        case 0x3f:
            fill_bytes(ADDR(loc.buf60), 0, 300);
            strncpy_(0x2632, rx_data, v16);
            g16_2652 = oled_text_width_ram(0x2632);
            uart1_puts(TXT_SECONDARY_DNS);
            uart1_puts(ADDR(loc.buf60));
            uart1_puts(TXT_CRLF);
            g8_36ee = 1;
            break;
        case 0x69:
            fill_bytes(ADDR(loc.buf60), 0, 300);
            strncpy_(ADDR(loc.buf60), rx_data, v16);
            uart1_puts(0xbd30u);
            uart1_puts(ADDR(loc.buf60));
            uart1_puts(0xbd30u);
            parse_wifi_list(0x194e, v16);
            break;
        case 0x6c:
            fill_bytes(ADDR(loc.buf60), 0, 300);
            strncpy_(ADDR(loc.buf60), rx_data, v16);
            uart1_puts(0xbd30u);
            uart1_puts(ADDR(loc.buf60));
            uart1_puts(0xbd30u);
            strncpy_(0x193f, rx_data, v16);
            if (g_menu_wps_item != 16 && g_menu_wps_item != 17 && g_menu_wps_item != 18) {
                g_menu_wps_item = 15;
                g8_36fa = 1;
            }
            break;
        case 0x45:
            if (g_cne_step == 0) {
                uart1_puts(TXT_GET_CONTRAST);
                switch (v16) {
                case 1:
                    g_contrast = g_rx_data0 + 208u;
                    break;
                case 2:
                    g_contrast = g_rx_data0 * 10u + g_rx_data1 - 16;
                    break;
                case 3:
                    g_contrast = g_rx_data0 * 100u + g_rx_data1 * 10u + g_rx_data2 - 208;
                    break;
                default:
                    break;
                }
                g_cne_step = 1;
                g_saved_contrast = g_contrast;
            } else if (g_cne_step == 1) {
                fill_bytes(ADDR(loc.buf60), 0, 300);
                strncpy_(ADDR(loc.buf60), rx_data, v16);
                uart1_puts(TXT_GET_SHELL);
                if (STR_EQ(ADDR(loc.buf60), TXT_TELNET)) {
                    oled_fill_page();
                }
                g_cne_step = 2;
            } else if (g_cne_step == 2) {
                uart1_puts(TXT_GET_MAXVOL);
                switch (v16) {
                case 1:
                    g_volume_max = g_rx_data0 + 208u;
                    break;
                case 2:
                    g_volume_max = g_rx_data0 * 10u + g_rx_data1 - 16;
                    break;
                default:
                    break;
                }
                g_cne_step = 3;
                if (g_volume_max > 99) {
                    g_volume_max = 99;
                }
                g_saved_volume_max = g_volume_max;
            } else if (g_cne_step == 3) {
                uart1_puts(TXT_GET_STARTVOLUME);
                switch (v16) {
                case 1:
                    g_start_volume = g_rx_data0 + 0xffd0u;
                    break;
                case 2:
                    g_start_volume = g_rx_data0 * 10u + g_rx_data1 + 0xfdf0u;
                    break;
                default:
                    g_start_volume = 100;
                    break;
                }
                g_cne_step = 4;
                g_saved_start_volume = g_start_volume;
            } else if (g_cne_step == 4) {
                uart1_puts(TXT_GET_CURRENTVOL);
                switch (v16) {
                case 1:
                    g_volume = g_rx_data0 + 208u;
                    break;
                case 2:
                    g_volume = g_rx_data0 * 10u + g_rx_data1 - 16;
                    break;
                default:
                    break;
                }
                if (g_volume > g_volume_max) {
                    g_volume = g_volume_max;
                }
                g_cne_step = 5;
                g_saved_volume = g_volume;
                if (g_start_volume != 100 && g_start_volume <= 99) {
                    g_volume = g_start_volume;
                }
                volume_set(g_volume);
                amp_write(AMP1, 2, 0);
                amp_write(AMP2, 2, 0);
                if (g_dsp_input == 1) {
                    dsp_source(g_dsp_input);
                    draw_icon8(4, 0x2232, 0x0b, 0);
                    uart1_puts(TXT_LOUDNESS_ON);
                } else {
                    dsp_source(g_dsp_input);
                    draw_icon8(4, 0x2236, 0x0b, 0);
                    uart1_puts(TXT_LOUDNESS_OFF);
                }
                g8_36d5 = g_volume;
            } else if (g_cne_step == 5) {
                uart1_puts(TXT_GET_SOURCE);
                g_source = g_rx_data0 + 208u;
                if (g_source > 8) {
                    g_source = SRC_IPOD;
                }
                if (g_ipod_docked == 1 || g_source == SRC_AIRPLAY || g_source == 7) {
                    g_source = SRC_IPOD;
                }
                g_prev_source = g_source;
                g_redraw_home = 1;
                source_changed();
                g8_2eb0 = g_source;
                g_cne_step = 6;
                if (g_source == SRC_AIRPLAY) {
                    g16_37f4 = 800;
                }
                if (g_source == 7) {
                    g16_37f6 = 800;
                }
            } else if (g_cne_step == 6) {
                uart1_puts(TXT_GET_AUTOADJUST);
                g_auto_adjust = g_rx_data0 + 208u;
                g_saved_auto_adjust = g_auto_adjust;
                g_cne_step = 7;
            } else if (g_cne_step == 7) {
                uart1_puts(TXT_GET_TIMEZONE);
                switch (v16) {
                case 1:
                    g_time_zone = g_rx_data0 + 208u;
                    break;
                case 2:
                    g_time_zone = g_rx_data0 * 10u + g_rx_data1 - 16;
                    break;
                default:
                    break;
                }
                g_saved_time_zone = g_time_zone;
                g_cne_step = 8;
            } else if (g_cne_step == 8) {
                uart1_puts(TXT_GET_SUMMERTIME);
                g_summer_time = g_rx_data0 + 208u;
                g_saved_summer_time = g_summer_time;
                g_cne_step = 9;
            } else if (g_cne_step == 9) {
                str_clear(friendly_name);
                uart1_puts(TXT_GET_FRIENDLY_NAME);
                strncpy_(friendly_name, rx_data, v16);
                strcpy_(saved_friendly_name, friendly_name);
                g_cne_step = 10;
            } else if (g_cne_step == 10) {
                uart1_puts(TXT_GET_LANGUAGE);
                g_language = g_rx_data0 + 208u;
                g_saved_language = g_language;
                g_cne_step = 11;
            } else if (g_cne_step == 11) {
                uart1_puts(TXT_GET_SLEEPTIME);
                g16_37fc = 0;
                g_cne_step = 12;
            } else if (g_cne_step == 12) {
                uart1_puts(TXT_GET_HOST_VERSION);
                strncpy_(0x3723, rx_data, v16);
                sprintf_ram(text_buf, TXT_BE4E, g16_3720);
                uart1_puts(text_buf);
                if (!STR_EQ(0x3723, text_buf)) {
                    uart1_puts(TXT_REWRITE_HOST_VERSION);
                    sprintf_ram(text_buf, TXT_BE4E, g16_3720);
                    cne_command(TXT_SYSTEMHOST_HOSTVERSION, 0, text_buf);
                }
                g_cne_step = 13;
            } else if (g_cne_step == 13) {
                uart1_puts(TXT_GET_SNAME1);
                str_clear(source_names);
                strncpy_(source_names, rx_data, v16);
                strcpy_(saved_source_names, source_names);
                g_cne_step = 14;
            } else if (g_cne_step == 14) {
                uart1_puts(TXT_GET_SNAME2);
                str_clear(SOURCE_NAME(SRC_AUX));
                strncpy_(SOURCE_NAME(SRC_AUX), rx_data, v16);
                strcpy_(0x2f0d, SOURCE_NAME(SRC_AUX));
                g_cne_step = 15;
            } else if (g_cne_step == 15) {
                uart1_puts(TXT_GET_SNAME3);
                str_clear(SOURCE_NAME(9));
                strncpy_(SOURCE_NAME(9), rx_data, v16);
                strcpy_(0x2f1e, SOURCE_NAME(9));
                g_cne_step = 16;
            } else if (g_cne_step == 16) {
                uart1_puts(TXT_GET_SNAME4);
                str_clear(SOURCE_NAME(1));
                strncpy_(SOURCE_NAME(1), rx_data, v16);
                strcpy_(0x2f2f, SOURCE_NAME(1));
                g_cne_step = 17;
            } else if (g_cne_step == 17) {
                uart1_puts(TXT_GET_SNAME5);
                str_clear(SOURCE_NAME(2));
                strncpy_(SOURCE_NAME(2), rx_data, v16);
                strcpy_(0x2f40, SOURCE_NAME(2));
                g_cne_step = 18;
            } else if (g_cne_step == 18) {
                uart1_puts(TXT_GET_SNAME6);
                str_clear(SOURCE_NAME(3));
                strncpy_(SOURCE_NAME(3), rx_data, v16);
                strcpy_(0x2f51, SOURCE_NAME(3));
                g_cne_step = 19;
            } else if (g_cne_step == 19) {
                g_cne_step = 20;
            } else if (g_cne_step == 20) {
                g_cne_step = 21;
            } else if (g_cne_step == 21) {
                g_cne_step = 22;
            } else if (g_cne_step == 22) {
                uart1_puts(TXT_GET_SNAME10);
                str_clear(SOURCE_NAME(7));
                strncpy_(SOURCE_NAME(7), rx_data, v16);
                strcpy_(0x2f95, SOURCE_NAME(7));
                g_cne_step = 23;
            } else if (g_cne_step == 23) {
                uart1_puts(TXT_GET_SNAME11);
                str_clear(SOURCE_NAME(4));
                strncpy_(SOURCE_NAME(4), rx_data, v16);
                strcpy_(0x2fa6, SOURCE_NAME(4));
                g_cne_step = 24;
            } else if (g_cne_step == 24) {
                uart1_puts(TXT_GET_DEVICE_NAME);
                memset_(text_buf, 0, 100);
                strncpy_(text_buf, rx_data, v16);
                if (!STR_EQ(friendly_name, text_buf)) {
                    uart1_puts(TXT_REWRITE_DEVICE_NAME);
                    link_send_long(0x58, strlen_(friendly_name), friendly_name);
                }
                g_cne_step = 25;
            } else if (g_cne_step == 25) {
                uart1_puts(TXT_GET_COUNTRY);
                if ((g_model_flags & 7u) != g_rx_data0 + 0xffd0u) {
                    MEM16(ADDR(loc.buf60) + 300) = g_model_flags & 3u;
                    switch (MEM16(ADDR(loc.buf60) + 300)) {
                    case 0:
                        g_language = 9;
                        break;
                    case 1:
                        g_language = 0;
                        break;
                    case 2:
                        g_language = 8;
                        break;
                    case 3:
                        g_language = 0;
                        break;
                    default:
                        break;
                    }
                    ui_refresh(0x70, 1);
                    g8_18e9 = 1;
                    uart1_puts(TXT_REWRITE_COUNTRY_CODE);
                    g_ctl_reply0 = 0x14;
                    g_ctl_reply1 = g_model_flags & 7u;
                    g_ctl_reply2 = 0;
                    g_ctl_reply3 = 0;
                    reg_write_block(REG_CTL_REPLY, 4, ctl_reply);
                } else {
                    ui_refresh(0x70, 1);
                }
                g_cne_step = 26;
            } else if (g_cne_step == 26) {
                v7 = 0;
                uart1_puts(TXT_GET_AUTOSTANDBY);
                v7 = g_rx_data0 + 208u;
                g_saved_auto_standby = v7;
                sprintf_ram(text_buf, TXT_BE4E, v7);
                uart1_puts(text_buf);
                if (v7 == 2) {
                    if ((g_model_flags & 3u) == 3) {
                        g_auto_standby = 1;
                    } else {
                        g_auto_standby = 0;
                    }
                } else {
                    g_auto_standby = v7;
                }
                if (g_auto_standby == 1) {
                    g_standby_countdown = 0x57e40ul;
                } else if (g_auto_standby == 0) {
                    g_standby_countdown = 0xfffffffful;
                }
                g_cne_step = 27;
            } else if (g_cne_step == 27) {
                v6 = 0;
                uart1_puts(TXT_GET_NETWORK_CONTROL);
                v6 = g_rx_data0 + 208u;
                g_saved_network_control = v6;
                sprintf_ram(text_buf, TXT_BE4E, v6);
                uart1_puts(text_buf);
                if (v6 == 2) {
                    if ((g_model_flags & 3u) == 3) {
                        g_network_control = 0;
                    } else {
                        g_network_control = 1;
                    }
                } else {
                    g_network_control = v6;
                }
                g_cne_step = 28;
            } else if (g_cne_step == 28) {
                v5 = 0;
                uart1_puts(TXT_GET_LANGUAGESETUP);
                v5 = g_rx_data0 + 208u;
                g_saved_language_setup = v5;
                sprintf_ram(text_buf, TXT_BE4E, v5);
                uart1_puts(text_buf);
                g_language_setup = v5;
                g_cne_step = 29;
            } else if (g_cne_step == 29) {
                v4 = 0;
                uart1_puts(TXT_GET_CLOCKSETUP);
                v4 = g_rx_data0 + 208u;
                g_saved_clock_setup = v4;
                sprintf_ram(text_buf, TXT_BE4E, v4);
                uart1_puts(text_buf);
                g_clock_setup = v4;
                g_cne_step = 30;
            }
            if (g_cne_step == 30) {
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
                set_status_led(0x0b);
                set_play_mode_flags(3);
                if (g8_384d == 1) {
                    draw_icon8(8, 0xd566u, 0x14, 0);
                }
                if (g_network_control == 0 && g16_3834 == 0 && (g_model_flags & 3u) == 3 && g8_18e9 == 0) {
                    menu_network_standby();
                }
                if (g8_18e9 == 1) {
                    g16_3834 = 0;
                } else {
                    g16_3834 = 1;
                }
            }
            break;
        case 0x5e:
            str_clear(0x37c6);
            strncpy_(0x37c6, rx_data, v16);
            uart1_puts(TXT_SSID);
            uart1_puts(0x37c6);
            uart1_puts(TXT_CRLF);
            break;
        case 0x40:
            sprintf_ram(text_buf, TXT_REG64, g_rx_data0, g_rx_data1, g_rx_data2, g_rx_data3);
            uart1_puts(text_buf);
            if (g_rx_data0 == 1 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 0) {
                g8_36de = 1;
            } else if (g_rx_data0 == 1 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 3) {
                g8_36de = 3;
            } else if (g_rx_data0 == 1 && g_rx_data1 == 5 && g_rx_data2 == 0 && g_rx_data3 == 0) {
                g_sys_cmd0 = 1;
                g_sys_cmd1 = 5;
                g_sys_cmd2 = 1;
                g_sys_cmd3 = g8_3a6a;
                reg_write_block(REG_REMOTE_COMMAND, 4, sys_cmd);
            }
            if (g_rx_data0 == 3 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 0) {
                g16_36dc = 1;
            } else if (g_rx_data0 == 3 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 3) {
                g16_36dc = 3;
            }
            if (g_rx_data0 == 4 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 0) {
                g16_36fc = 1;
            } else if (g_rx_data0 == 4 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 3) {
                g16_36fc = 3;
            } else if (g_rx_data0 == 4 && g_rx_data1 == 1 && g_rx_data2 == 1 && g_rx_data3 == 6) {
                g16_3a68 = 0;
            }
            if (g_source == 7 && g16_3632 == 0) {
                if (g_rx_data0 == 1 && g_rx_data1 == 3) {
                    g8_3a6a = g_rx_data3;
                    g_volume = (int16_t)((g_volume_max + 1u) * g8_3a6a) / (int16_t)0x64u;
                    if (g_volume > g_volume_max) {
                        g_volume = g_volume_max;
                    }
                    volume_set(g_volume);
                    ui_refresh(1, 1);
                }
            } else if (g_source == SRC_AIRPLAY && g16_3632 == 0) {
                if (g_rx_data0 == 3 && g_rx_data1 == 3) {
                    g8_3a54 = g_rx_data3;
                    if (g16_0a76 == 42) {
                        if (g8_3a54 > 240) {
                            g_volume = 0;
                        } else {
                            g_volume = (int16_t)((g_volume_max + 1u) * (240u - g8_3a54)) / (int16_t)0xf0u;
                            if (g_volume > g_volume_max) {
                                g_volume = g_volume_max;
                            }
                        }
                        volume_set(g_volume);
                        ui_refresh(1, 1);
                    }
                }
            } else if (g_source == SRC_IPOD && g16_3632 == 0 && g_rx_data0 == 4 && g_rx_data1 == 3) {
                g8_3a55 = g_rx_data3;
                sprintf_ram(text_buf, TXT_4_3_1, g8_3a55);
                uart1_puts(text_buf);
                g_volume = (int16_t)((g_volume_max + 1u) * g8_3a55) / (int16_t)0xffu;
                if (g_volume > g_volume_max) {
                    g_volume = g_volume_max;
                }
                volume_set(g_volume);
                ui_refresh(1, 1);
            }
            break;
        case 0x9c:
            update_xml_parse(0x194e, (g_rx_v2 << 8) + g_rx_v1);
            break;
        default:
            break;
        }
        g_link_flags &= ~8u;
        g_rx_type = 0;
        g_rx_reg = 0;
        g_rx_v1 = 0;
        g_rx_v2 = 0;
    } else if (g_rx_type != 255) {
        g_link_flags &= ~8u;
    }
}
