/*
 * source.c -- Quellenwahl, Sleep, Standby.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x026dde */
uint16_t ir_volume_repeat(void)
{
    uint16_t key = 0, code;

    g_ir_code0 = g8_3ce0;
    g_ir_code1 = g8_3ce1;
    g_ir_code2 = g8_3ce2;
    g_ir_code3 = g8_3ce3;
    g_ir_code4 = g8_3ce4;
    g_ir_code5 = g8_3ce5;
    code = 0;
    if ((int16_t)g16_3830 >= 0) {
        g16_3830 = 2000;
    }
    if (g_standby_countdown > 0) {
        g_standby_countdown = 0x57e40ul;
    }
    if (g_ir_code0 == 0x54 && g_ir_code1 == 0x32 && g_ir_code2 == 0x50) {
        if ((g_ir_code3 & 0x0fu) == 9) {
            code = (g_ir_code4 << 8) | g_ir_code3;
            code >>= 4;
            g_link_flags |= 1;
            if (g_ui_page == PAGE_STANDBY) {
                return key;
            }
            if (g_ui_page == PAGE_WIFI_SHARING) {
                return key;
            }
            switch (code) {
            case IR_SOURCE:
                g_ir_hold_count = 0;
                menu_key_hold(0);
                return key;
            case IR_POWER:
                if (g_ui_page == PAGE_MENU) {
                    key = 0;
                    g_ir_hold_count = 0;
                    g8_3634++;
                    uart1_put_hex(TXT_VCOUNTER, g8_3634);
                    if (g8_3634 <= 8) {
                        return key;
                    }
                    menu_version();
                    return key;
                }
                key = 0;
                g_ir_hold_count = 0;
                return key;
            case IR_VOLUME_UP:
                if (g_ui_page == PAGE_HOME) {
                    g_ir_hold_count = 16;
                } else {
                    g_ir_hold_count = 0;
                }
                key_up();
                return key;
            case IR_VOLUME_DOWN:
                if (g_ui_page == PAGE_HOME) {
                    g_ir_hold_count = 16;
                } else {
                    g_ir_hold_count = 0;
                }
                key_down();
                return key;
            case IR_NEXT:
                key = 1036;
                if ((g_source == SRC_IPOD || g_source == 4) && g_ui_page == PAGE_HOME) {
                    if (g16_3700 != 0) {
                        return key;
                    }
                    uart1_puts(TXT_FF_FBB9);
                    g16_3700 = 1;
                    reg_write(REG_DRC, 0xc1, 0);
                    return key;
                }
                g_ir_hold_count = 0;
                return key;
            case IR_PREV:
                key = 1037;
                if ((g_source == SRC_IPOD || g_source == 4) && g_ui_page == PAGE_HOME) {
                    if (g16_3700 != 0) {
                        return key;
                    }
                    uart1_puts(TXT_FR_FBC0);
                    g16_3700 = 1;
                    reg_write(REG_DRC, 0xc2, 0);
                    return key;
                }
                g_ir_hold_count = 0;
                return key;
            default:
                g_link_flags &= ~1u;
                key = 0;
                return key;
            }
        }
        g_link_flags &= ~1u;
        key = 0;
    }
    return key;
}

/* 0x026fe0 */
void fn_026fe0(void)
{
}

/* 0x026fec */
void fn_026fec(void)
{
}

/* 0x026ff8 */
uint16_t get_text_buffer_a(void)
{
    return 0x3a2d;
}

/* 0x027000 */
uint16_t get_text_buffer_b(void)
{
    return 0x3a3f;
}

/* 0x027008 */
void fn_027008(uint16_t arg0)
{
}

/* 0x027012 */
void fn_027012(uint16_t arg0)
{
}

/* 0x02701a */
void fn_02701a(uint16_t arg0)
{
}

/* 0x027022 */
void set_sound_volume(uint16_t arg0)
{
    if (g_source != SRC_AIRPLAY && g_source != SRC_IPOD) {
        return;
    }
    uart1_puts(TXT_SETSOUNDVOLUME);
    g8_3a56 = arg0;
    cne_write(REG_REMOTE_COMMAND);
}

/* 0x02704e */
void source_select_by_priority(uint8_t source, uint16_t mode)
{
    switch ((uint16_t)source) {
    case 3:
        if (g_ipod_docked == 0) {
            source_select_by_priority(5, 0);
        } else {
            uart1_puts(TXT_IPOD_SOURCE);
            g_source = source;
            source_changed_noop();
        }
        break;
    case 2:
        if (g16_370e == 0) {
            switch (mode) {
            case 0:
                uart1_puts(TXT_SEQUENCE);
                source_select_by_priority(6, 0);
                goto L_0270f8;
            case 1:
                uart1_puts(TXT_PRIORITY);
                source_select_by_priority(0, 0);
                goto L_0270f8;
            default:
                goto L_0270f8;
            }
        }
        uart1_puts(TXT_AUX_IN_SOURCE);
        g_source = source;
        source_changed_noop();
        break;
    case 1:
        if (g16_370c == 0) {
            switch (mode) {
            case 0:
                source_select_by_priority(0, 0);
                break;
            case 1:
                source_select_by_priority(0, 0);
                break;
            default:
                break;
            }
        } else {
            uart1_puts(TXT_AIRPLAY_SOURCE);
            g_source = source;
            source_changed_noop();
        }
        break;
    default:
        break;
    }
L_0270f8: ;
    uart1_puts(TXT_END_COLOR);
}

/* 0x027102 */
void enter_sleep_mode(void)
{
    g8_3a57 = 1;
    if (g_source == SRC_AIRPLAY) {
        reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
    } else if (g_source == SRC_IPOD) {
        if (g16_3a68 == 1) {
            uart1_puts(TXT_SLEEP_MODE_IPODPLAYSTATUS_1);
            reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
        } else {
            uart1_puts(TXT_SLEEP_MODE_IPODPLAYSTATUS_0);
            reg_write(REG_DRC, DRC_PLAY, 0);
        }
    }
    g_prev_source = SRC_IPOD;
    g8_3a62 = g_source;
    g_source = 255;
    uart1_puts(TXT_SLEEP_MODE_F532);
}

/* 0x02716e */
void enter_standby_mode(void)
{
    g_prev_source = SRC_IPOD;
    g8_3a62 = g8_3a62;
    g8_3a57 = 2;
    g_source = 255;
    PIN_LOW(RAIL_E0);
    uart1_puts(TXT_STANDBY_MODE);
}

/* 0x027196 */
void set_device_on(void)
{
    uart1_puts(TXT_SETDEVICEON);
    if (g8_3a57 == 1) {
        uart1_puts(TXT_TURN_UNIT_ON_FROM_SLEEP_MODE);
        if ((uint16_t)g_source != (uint16_t)g8_3a62) {
            uart1_puts(TXT_TURN_UNIT_ON_FROM_SLEEP_MODE_AND_TOG);
            g_prev_source = g8_3a62;
            g16_3a52 = 1;
            source_changed();
        } else if ((uint16_t)g_source == (uint16_t)g8_3a62 && g16_3702 == 1) {
            uart1_puts(TXT_DOCK_ON_FROM_IPOD_SLEEP_MODE);
        }
    } else if (g8_3a57 == 2) {
        uart1_puts(TXT_TURN_UNIT_ON_FROM_STAND_BY_MODE);
        PIN_HIGH(RAIL_E0);
        if ((uint16_t)g_source != (uint16_t)g8_3a62 && g_source != SRC_AIRPLAY) {
            g_prev_source = g8_3a62;
            source_changed();
        }
    }
    g8_3a57 = 0;
}

/* 0x02722c */
void fn_02722c(void)
{
}

/* 0x027232 */
void fn_027232(void)
{
}

/* 0x027238 */
void fn_027238(void)
{
}

/* 0x02723e -- im Original leer */
void led_set_noop(uint16_t arg0, uint16_t arg1, uint16_t arg2, uint16_t arg3, uint16_t arg4, uint16_t arg5, uint16_t arg6, uint16_t arg7)
{
}

/* 0x027254 */
void set_status_led(uint16_t arg0)
{
    uint16_t v0;

    switch (arg0) {
    case 1:
    case 2:
        g16_3b5c = 255;
        g8_3c12 = 0;
        if (arg0 == 2) {
            g8_3c11 = 1;
        } else {
            g16_36fc = 0xffffu;
            g8_3c11 = 0;
        }
        break;
    case 4:
        g8_3c10 = 0;
        g8_3c11 = 0;
        break;
    case 0x0b:
        g8_3c10 = 1;
        break;
    case 3:
        g16_3b5c = 6;
        g8_3c12 = 0;
        break;
    default:
        break;
    }
    if (g16_3b5c == 6 && (uint16_t)g_source != g16_3b5c) {
        module_command(3, 5);
    }
    if ((uint16_t)g_source != g16_3b5c && g8_3c11 != 0 && g8_3c10 != 0) {
        v0 = 0;
        if (g_source == SRC_IPOD) {
            v0 = 1;
        } else {
            v0 = 0;
        }
        if (g_source == SRC_AIRPLAY) {
            g8_3c12 = 0;
        } else if (g8_3c12 == 0) {
            if (v0 == 1) {
                reg_write(REG_DRC, 0xc4, 0);
                uart1_puts(TXT_C4);
                g8_3c12 = 1;
            }
        } else if (g8_3c12 == 1 && v0 == 0) {
            reg_write(REG_DRC, 0xc4, 0);
            uart1_puts(TXT_C4);
            g8_3c12 = 0;
        }
        g16_3b5c = g_source;
    }
}

/* 0x027374 */
void ui_set_page(uint8_t page)
{
    g_ui_page = page;
    ui_refresh(0x4a, 1);
}

/* 0x027388 */
void source_changed(void)
{
    uint16_t v0, v2;

    sprintf_ram(text_buf, TXT_TSC_0X_0X, g_prev_source, g_source);
    uart1_puts(text_buf);
    g8_3812 = 0;
    g_screen_timer = 4000;
    g_connection_lost = 0;
    g_display_text_shown = 0;
    if (g_amp_mute_flag != 0) {
        g_net_muted = 1;
    } else {
        g_net_muted = 0;
    }
    g_aux_muted = 0;
    g16_0a76 = 0;
    g_buffering = 0;
    g_anim_frame = 0;
    g_scroll_pos = 0;
    g16_3716 = 0;
    g16_3718 = 0;
    g8_383d = 0;
    if ((uint16_t)g_source != (uint16_t)g_prev_source && g_amp_mute_flag == 0) {
        g16_3b5a = 200;
        amp_filter_off();
    }
    draw_icon8(0x14, 0x2296, 0x32, 0);
    if (g8_36ba == 0 && g_prev_source != 255) {
        if (g_prev_source == SRC_IPOD) {
            if ((int16_t)g16_36fc > 0) {
                module_command(4, 5);
                g16_3ab6 = 300;
            }
            g16_36fc = 0xffffu;
        } else {
            if (g_prev_source != 8 && g_prev_source != 1 && g_prev_source != 2 && g_prev_source != 3) {
                goto L_0274a4;
            }
            if (g16_18ea != 0) {
                if (g16_36fc == 99 && g_source == SRC_IPOD) {
                    reg_write(0x30, 0x34, 0x31);
                } else {
                    reg_write(REG_DRC, DRC_STOP, 0);
                    goto L_0274c6;
L_0274a4: ;
                    if (g_prev_source == SRC_AIRPLAY && g_source != SRC_AIRPLAY) {
                        module_command(3, 5);
                    } else {
                        reg_write(REG_DRC, DRC_STOP, 0);
                    }
                }
            }
        }
    }
L_0274c6: ;
    g16_18ea = 0;
    if (g_source != SRC_IPOD) {
        g16_3ab6 = 0xffffu;
    }
    if (g_prev_source == SRC_AIRPLAY) {
        g8_37f2 = 0;
        g16_36dc = 0xffffu;
    }
    if (g_source == 80) {
        dsp_testmode(1, g8_372c + 1u);
    } else if (g_source == 81) {
        dsp_testmode(0, g8_372c + 1u);
    } else if (g_source == SRC_AUX) {
        dsp_testmode(1, 0);
    } else {
        dsp_testmode(0, 0);
    }
    if (g_source == SRC_AUX) {
        g_stream_running = 0;
    }
    if (g_source == SRC_AIRPLAY) {
        PIN_LOW(RAIL_B13);
        PIN_LOW(RAIL_F1);
        delay(65500u);
        delay(65500u);
        delay(65500u);
        PIN_LOW(USB_TO_HOST);
        PIN_HIGH(RAIL_B13);
        PIN_HIGH(RAIL_F1);
        uart1_puts(TXT_USB_COMMUNICATION_LINE_IS_SWITCHED_T);
    } else if (g_prev_source == SRC_AIRPLAY) {
        PIN_LOW(RAIL_B13);
        PIN_LOW(RAIL_F1);
        delay(65500u);
        delay(65500u);
        delay(65500u);
        PIN_HIGH(USB_TO_HOST);
        PIN_HIGH(RAIL_B13);
        PIN_HIGH(RAIL_F1);
        uart1_puts(TXT_USB_COMMUNICATION_LINE_IS_SWITCHED_T_F677);
        uart1_puts(TXT_DELAY_IPOD_DETECTION_20S);
        g16_3858 = 1000;
    }
    g16_382a = 0xffffu;
    if (SOURCE_IS_NETWORK()) {
        g_stream_running = 0;
        g16_382a = 400;
        g16_382e = 0xffffu;
        g16_382c = 0xffffu;
    } else if (g_source == SRC_IPOD) {
        if (g16_36fc != 99) {
            reg_write(0x30, 0x34, 0x31);
        }
        g_stream_running = 0;
    } else if (g_source == 7) {
        reg_write(REG_DRC, 0x9a, 0);
        reg_write(REG_DRC, 4, 0);
        reg_write(REG_DRC, 0x1e, 0);
    }
    ui_refresh(4, 1);
    ui_refresh(0x44, 1);
    ui_refresh(0x4f, 1);
    v0 = g_source;
    if (v0 <= 8) {
        v2 = SHL(1, v0 & 0x1f);
        if ((v2 & 0x10e) == 0) {
            if ((v2 & 0xc0) != 0) {
                goto L_027682;
            }
            goto L_02769c;
        }
        if (g_stream_running != 0) {
            ui_refresh(0x49, 1);
        } else {
            g8_383e = 1;
            goto L_0276aa;
L_027682: ;
            if (g_stream_running != 0) {
                ui_refresh(0x49, 1);
            } else {
                g8_383e = 1;
            }
        }
    } else {
L_02769c: ;
        g8_383e = 0;
        ui_refresh(0x49, 1);
    }
L_0276aa: ;
    if (g8_383e != 0) {
        uart1_puts(TXT_STATUS_BLOCK);
    } else {
        uart1_puts(TXT_STATUS_OPEN);
    }
    if ((uint16_t)g_source != (uint16_t)g_prev_source) {
        if (g_source != SRC_AIRPLAY) {
            if (g_prev_source == SRC_AIRPLAY) {
                uart1_puts(TXT_TOGGLE_FROM_AIRPLAY);
                reg_write(REG_DRC, DRC_PAUSE, 0);
            } else if (g_prev_source == 7) {
                module_command(1, 5);
            } else if (g_prev_source == SRC_IPOD) {
                uart1_puts(TXT_TOGGLE_FROM_IPOD);
            }
        } else if (g_source == SRC_AIRPLAY) {
            if (g16_3a68 == 1) {
                reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
                reg_write(REG_DRC, DRC_PLAY, 0);
            } else {
                reg_write(REG_DRC, DRC_PLAY, 0);
            }
            if (g_prev_source == SRC_IPOD) {
                uart1_puts(TXT_TOGGLE_FROM_IPOD);
                if (g16_3a68 == 1) {
                    reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
                }
            } else if (g_prev_source == 7) {
                module_command(1, 5);
            }
        }
    }
    if (g_play_state == 2 || !SOURCE_IS_NETWORK()) {
        set_status_led(0);
    }
    if (g_source == SRC_IPOD) {
        uart1_puts(TXT_SET_IPODFLAG_800);
        g16_382e = 800;
        g16_382a = 0xffffu;
        g16_382c = 0xffffu;
    }
}

/* 0x0277b6 */
void module_command(uint8_t cmd, uint8_t count)
{
    PIN_LOW(MODULE_CS);
    link_begin(2);
    spi1_send(0x40);
    spi1_send(4);
    spi1_send(0);
    spi1_send(cmd);
    spi1_send(1);
    spi1_send(1);
    spi1_send(count);
    PIN_HIGH(MODULE_CS);
}

/* 0x027832 */
void fn_027832(void)
{
}

/* 0x027838 -- im Original leer */
void source_changed_noop(void)
{
}

/* 0x02783e */
void cne_read_url(void)
{
    cne_command(0x3ab8, 1, 0x3b48);
}

/* 0x02784e */
void cne_write_url(void)
{
    cne_command(0x3ab8, 0, 0x3b49);
}

/* 0x02785e */
void module_wifi_reset(void)
{
    reg_write(0x28, 0x24, 0x20);
    uart1_puts(TXT_WIFIFWIDVER_RESET);
    g_unit_on = 0;
}

/* 0x027878 */
void led_reset(void)
{
    g16_36e0 = 0;
    g16_36e2 = 1;
    led_set_noop(0x28, 0, 0, 1, 1, 0, 0, 0);
}

/* 0x027898 */
void fn_027898(void)
{
}

/* 0x0278a0 */
void set_device_name(uint16_t name)
{
    strcpy_(0x3677, name);
    cne_write(REG_DEVICE_NAME);
}

/* 0x0278b8 -- Text und Hexwert ausgeben */
void uart1_put_hex(uint16_t text, uint16_t value)
{
    uint16_t v0, i;
    volatile struct { uint8_t buf[24]; } loc __attribute__((aligned(2)));

    loc.buf[19] = 0;
    uart1_puts(text);
    for (i = 18; (int16_t)i >= 0; i--) {
        v0 = value & 0x0f;
        if ((int16_t)v0 <= 9) {
            loc.buf[i] = v0 + 48;
        } else {
            loc.buf[i] = v0 + 55;
        }
        value >>= 4;
        if (value == 0) {
            break;
        }
    }
    uart1_puts(ADDR(loc.buf) + i);
    uart1_puts(TXT_CRLF_F742);
}
