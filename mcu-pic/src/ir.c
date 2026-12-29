/*
 * ir.c -- Fernbedienung.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x026468 -- CN fuer IR (RF6) und INT1 fuer Touch */
void ir_touch_int_init(void)
{
    uint16_t v0;

    BIT_SET(TRISF, 6);
    BIT_SET(PORTF, 6);
    BIT_SET(CNPU5, 8);
    BIT_SET(CNEN5, 8);
    v0 = 0xfffbu;
    cn_int_config(v0);
    BIT_SET(TRISD, 0);
    BIT_CLR(IFS1, 4);
    SFR8(0xae) = (SFR8(0xae) & 0xf8u) | ((v0 & 7) & 7);
    BIT_CLR(INTCON2, 1);
    BIT_SET(IEC1, 4);
}

/* 0x02649a */
void ISR_ATTR isr_int1_touch(void)
{
    if ((IFS1 & 0x10) != 0) {
        BIT_CLR(IFS1, 4);
        g_touch_irq = 1;
    }
}

/* 0x0264b4 -- IR-Dekoder */
void ISR_ATTR isr_cn_ir(void)
{
    uint8_t v0 = 0;
    uint16_t v2;

    BIT_CLR(IFS1, 3);
    v2 = g_ir_ticks;
    g_ir_ticks = 0;
    switch ((uint16_t)g_ir_state) {
    case 0:
        g_ir_state = 1;
        break;
    case 1:
        if (v2 > 216) {
            g_ir_state = 2;
        } else {
            g8_3cdc = g_ir_state;
            g_ir_state = 0x0a;
        }
        break;
    case 2:
        if (v2 > 100) {
            if ((g_ir_flags & 2) == 0) {
                g_ir_state = 3;
            } else {
                g_ir_state = 9;
            }
        } else {
            g8_3cdc = g_ir_state;
            g_ir_state = 0x0a;
        }
        break;
    case 3:
        if (v2 <= 91) {
            g_ir_state = 4;
        } else {
            g8_3cdc = g_ir_state;
            g_ir_state = 0x0a;
        }
        break;
    case 4:
        if (v2 <= 69) {
            v0 = 0;
            g_ir_state = 3;
        } else if (v2 > 70) {
            v0 = 128;
            g_ir_state = 3;
        } else {
            g8_3cdc = g_ir_state;
            g_ir_state = 0x0a;
        }
        switch ((uint16_t)g_ir_bit) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
            g_ir_flags &= ~1u;
            MEM8(ir_rx + g_ir_byte) |= v0;
            MEM8(ir_rx + g_ir_byte) = (uint16_t)MEM8(ir_rx + g_ir_byte) >> 1;
            g_ir_bit++;
            break;
        case 7:
            MEM8(ir_rx + g_ir_byte) |= v0;
            g_ir_bit = 0;
            g_ir_flags |= 1;
            if (g_ir_byte > 4) {
                g_ir_state = 5;
            }
            break;
        default:
            break;
        }
        break;
    case 5:
        if (v2 <= 91) {
            g_ir_state = 0;
        } else {
            g8_3cdc = g_ir_state;
            g_ir_state = 0x0a;
        }
        break;
    case 9:
        g_ir_hold_count += 4;
        g_ir_flags |= 4;
        g_ir_flags &= ~1u;
        g_ir_byte = 0;
        g_ir_bit = 0;
        g_ir_state = 0;
        break;
    default:
        g_ir_flags &= ~1u;
        g_ir_byte = 0;
        g_ir_bit = 0;
        g_ir_state = 0;
        break;
    }
    if ((g_ir_flags & 1) != 0) {
        g_ir_flags &= ~1u;
        if (g_ir_byte <= 4) {
            g_ir_byte++;
        } else {
            g_ir_flags |= 2;
            g_ir_flags &= ~8u;
            g_ir_byte = 0;
            g_ir_flags &= ~1u;
            g_ir_bit = 0;
            g_ir_hold_count = 0;
        }
    }
}

/* 0x0266f4 */
uint16_t ir_poll(void)
{
    uint16_t v0;

    if ((g_ir_flags & 2) != 0 && (g_ir_flags & 8) != 0 && (g_link_flags & 1) == 0) {
        g_ir_flags &= ~2u;
        if (g_ir_code0 == 0x54 && g_ir_code1 == 0x32 && g_ir_code2 == 0x50 && g_ir_code3 == 0x39 &&
            g_ir_code4 == 0x40 && g_ir_code5 == 0x29) {
            uart1_puts(TXT_POWER_ON);
            v0 = 1;
        } else {
            if (g_ir_code0 != 0x54 || g_ir_code1 != 0x32 || g_ir_code2 != 0x50 || g_ir_code3 != 0xa9 ||
                g_ir_code4 != 0x40 || g_ir_code5 != 0xb9) {
                goto L_0267a4;
            }
            uart1_puts(TXT_POWER_ON);
            v0 = 1;
        }
    } else {
L_0267a4: ;
        v0 = 0;
    }
    return v0;
}

/* 0x0267ae -- IR-Codes 0x403..0x441 ausfuehren */
uint16_t ir_command(void)
{
    uint16_t code;

    code = 0;
    if (g8_3c6c == 1) {
        g8_3c6c = 0;
    }
    if (g_ui_page == 58) {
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
    if (g8_0a6b == 2 && (int16_t)g16_0a6c > 0) {
        g16_0a6c = 1000;
    }
    if (g_ir_code0 == 0x54 && g_ir_code1 == 0x32 && g_ir_code2 == 0x50) {
        if ((g_ir_code3 & 0x0fu) == 9) {
            code = (g_ir_code4 << 8) | g_ir_code3;
            code >>= 4;
            g_link_flags |= 1;
            if (g8_0a6b == 1) {
                oled_contrast(g8_2229);
                oled_on();
                g8_0a6b = 2;
                g16_0a6c = 1000;
                return 0;
            }
            if (g_ui_page == PAGE_WIFI_SHARING) {
                switch (code) {
                case IR_POWER:
                    uart1_puts(TXT_STANDBY_FAE2);
                    if (g_network_control == 0) {
                        system_power_off(1, 0);
                        return 0;
                    }
                    system_power_off(1, 1);
                    return 0;
                case IR_SOURCE:
                    g_menu_exit = 1;
                    return 0;
                default:
                    goto L_026dd8;
                }
            }
            if (g_ui_page == 58) {
                if (code == IR_POWER) {
                    uart1_puts(TXT_STANDBY_FAE2);
                    if (g_network_control == 0) {
                        reg_write(REG_ENABLE, 0, 0);
                        g_power_off_timer = 600;
                    } else {
                        system_power_off(1, 1);
                    }
                }
                g_menu_exit = 1;
                return 0;
            }
            if (g_ui_page == PAGE_UPDATE_RUN && g_update_run_item == 0 && g_ui_timeout > 0 && g_update_state == 255) {
                g_ui_timeout = 0;
                return 0;
            }
            if (g_ui_page == PAGE_MENU && g_ui_timeout > 0) {
                if (code != IR_POWER) {
                    return 0;
                }
                uart1_puts(TXT_STANDBY_FAE2);
                if (g_network_control == 0) {
                    reg_write(REG_ENABLE, 0, 0);
                    g_power_off_timer = 600;
                } else {
                    system_power_off(1, 1);
                }
                g_ui_timeout = 0xffffu;
                g_menu_exit = 1;
                return 0;
            }
            if (g8_36c0 == 1) {
                switch (code) {
                case IR_VOLUME_UP:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 0;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_VOLUME_DOWN:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 1;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_PREV:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 2;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_NEXT:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 3;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_PLAYPAUSE:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 4;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_SOURCE:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 5;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_MUTE:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 6;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_LIGHT:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 7;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                case IR_POWER:
                    g_ctl_reply0 = 9;
                    g_ctl_reply1 = 2;
                    g_ctl_reply2 = 8;
                    reg_write_block(REG_CTL_REPLY, 3, ctl_reply);
                    return 0;
                default:
                    goto L_026dd8;
                }
            }
            if (g8_372b == 0 && g_ui_page != 38 && g_ui_page != PAGE_STANDBY && g_module_ready == 1) {
                switch (code) {
                case IR_SOURCE:
                    uart1_puts(TXT_IR_SOURCE);
                    if (g8_3c64 != 0) {
                        g8_3c64 = 0;
                        return 0;
                    }
                    source_next();
                    return 0;
                case IR_VOLUME_UP:
                    uart1_puts(TXT_IR_VOLUME_UP);
                    key_up();
                    return 0;
                case IR_PREV:
                    uart1_puts(TXT_IR_PREVIOUS);
                    if (g_ui_page != PAGE_HOME || g_source == 8 || g_source == 1 || g_source == 2 ||
                        g_source == 3 || g_source == 7) {
                        return 0;
                    }
                    reg_write(REG_DRC, DRC_PREV, 0);
                    return 0;
                case IR_NEXT:
                    uart1_puts(TXT_IR_NEXT);
                    if (g_ui_page != PAGE_HOME || g_source == 8 || g_source == 1 || g_source == 2 ||
                        g_source == 3 || g_source == 7) {
                        return 0;
                    }
                    reg_write(REG_DRC, DRC_NEXT, 0);
                    return 0;
                case IR_VOLUME_DOWN:
                    uart1_puts(TXT_IR_VOLUME_DN);
                    key_down();
                    return 0;
                case IR_PLAYPAUSE:
                    key_enter();
                    return 0;
                case IR_LIGHT:
                    uart1_puts(TXT_IR_LIGHT);
                    copy_bytes(0x3330, TXT_BBC_RADIO_2, 12);
                    copy_bytes(0x3430, TXT_HTTP_WWW_BBC_CO_UK_RADIO_LISTEN_LIVE, 46);
                    reg_write_block(0x4e, strlen_(0x3330), 0x3330);
                    reg_write_block(0x4f, strlen_(0x3430), 0x3430);
                    reg_write(0x50, 0x3d, 0);
                    return 0;
                case IR_MUTE:
                    uart1_puts(TXT_IR_MUTE);
                    return 0;
                case IR_POWER:
                    if (g8_3634 <= 7) {
                        uart1_puts(TXT_IR_ONSTANDBY);
                        if (g_network_control == 0) {
                            if (g_amp_mute_flag == 0) {
                                amp_mute();
                            }
                            uart1_puts(TXT_SEND_REG_226);
                            reg_write(REG_ENABLE, 0, 0);
                            g_power_off_timer = 600;
                        } else {
                            system_power_off(1, 1);
                        }
                    }
                    g8_3634 = 0;
                    return 0;
                default:
                    g_link_flags &= ~1u;
                    return 0;
                }
            }
            if (g_ui_page == 38 && g_module_ready == 1) {
                switch (code) {
                case IR_VOLUME_UP:
                case IR_VOLUME_DOWN:
                    if (g_net_standby_item == 0) {
                        g_net_standby_item = 1;
                    } else if (g_net_standby_item == 1) {
                        g_net_standby_item = 0;
                    }
                    g8_38b8 = 1;
                    g_ui_timeout = 4000;
                    return 0;
                case IR_PLAYPAUSE:
                    g_ui_timeout = 0;
                    if (g_net_standby_item == 0) {
                        g_network_control = 1;
                        ui_refresh(0x66, 1);
                        return 0;
                    }
                    if (g_net_standby_item != 1) {
                        return 0;
                    }
                    g_network_control = 0;
                    ui_refresh(0x66, 1);
                    return 0;
                case IR_POWER:
                    uart1_puts(TXT_IR_ONSTANDBY);
                    system_power_off(1, 0);
                    return 0;
                case IR_SOURCE:
                    g_menu_exit = 1;
                    return 0;
                default:
                    goto L_026dd8;
                }
            }
            if (g_ui_page != PAGE_STANDBY || g_ui_page != PAGE_STANDBY) {
                return 0;
            }
            switch (code) {
            case IR_POWER:
            case IR_PLAYPAUSE:
                g_ui_page = g8_3ab3;
                g16_37fc = 0;
                g_sleep_countdown = 0xfffffffful;
                standby_control(0);
                return 0;
            default:
                goto L_026dd8;
            }
        }
        g_link_flags &= ~1u;
    }
L_026dd8: ;
    return 0;
}
