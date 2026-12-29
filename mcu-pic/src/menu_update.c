/*
 * menu_update.c -- Menues Update, Info, Test.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x01c2ea */
void menu_fw_update(void)
{
    uint16_t v0, t1;

    uart1_puts(TXT_ENTER_FIRMWAREUPDATE);
    g_fw_update_item = 0;
    g8_3876 = 1;
    ui_set_page(PAGE_FW_UPDATE);
    ui_refresh(0x4a, 0);
    link_request_and_dispatch(1, REG_VERSION);
    v0 = 0;
    while (g_unit_on == 1) {
        if (g8_3876 != 0) {
            g_scroll_text = 0;
            draw_fw_update_item();
            g8_3876 = 0;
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
                break;
            }
            ui_set_page(PAGE_MENU);
            g_menu_exit = 0;
            g_redraw_menu = 1;
            break;
        }
    }
}

/* 0x01c3b0 */
void fw_update_start(uint16_t arg0)
{
    uint8_t v4;
    uint16_t i, v2, v6, v8, t4;

    v2 = 0;
    v6 = arg0;
    uart1_puts(TXT_ENTER_FIRMWAREUPDATE_START);
    g_update_available = 0;
    g_update_error = 0;
    g_update_run_item = v6;
    g8_3878 = 1;
    v4 = g_ui_page;
    ui_set_page(PAGE_UPDATE_RUN);
    g_update_step = 0;
    g_anim_frame = 0;
    link_request_and_dispatch(1, REG_VERSION);
    g_ui_timeout = 4000;
    draw_icon8(8, 0xd566u, 0x14, 0);
    while (g_unit_on == 1) {
        if (g_ui_timeout == 0) {
            if (g_update_run_item == 0) {
                menu_show_navigation_hint();
                g_update_run_item = 1;
                g8_3878 = 1;
            }
            g_ui_timeout = 0xffffu;
        }
        if (g8_3878 != 0) {
            g_scroll_text = 0;
            draw_update_run_item();
            g8_3878 = 0;
            v2 = 0;
        }
        if (g_update_state != 255 && g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if (oled_text_width(g_scroll_text) + 14 > 128 && g_update_state == 255 && (g_tick_flags & 0x100) != 0) {
            v2++;
            if (g_update_run_item == 0) {
                oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0, 0, v2, 0);
            } else {
                oled_draw_text(wstrlen(g_scroll_text), g_scroll_text, 0x0e, 0, v2, 0x0e);
            }
            t4 = v2;
            if (t4 > oled_text_width(g_scroll_text) + 15) {
                v2 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        if (v6 == 1) {
            v6++;
            if (g8_0a68 == 0) {
                copy_bytes(text_buf, TXT_DPMS_ENTERBSL_E90C, 16);
                uart1_puts(text_buf);
                reg_write(0x28, 0x21, 0x20);
                g_update_state = 0;
                g_net_link_a = 0;
                g_net_link_b = 0;
                g_update_step = 0;
            } else if (g8_0a68 == 1) {
                g_update_state = 1;
                link_request_and_dispatch(0, REG_NET);
                g_update_step = 0;
            }
            g_text_x = oled_text_width(0x15a2);
            g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
            oled_draw_text(wstrlen(0x15a2), 0x15a2, g_text_x, 0, 0, 0);
        }
        switch ((uint16_t)g_update_state) {
        case 1:
            if (g_update_state == 1 && (g_net_link_a == 1 || g_net_link_b == 1)) {
                g_update_state = 2;
            }
            break;
        case 2:
            copy_bytes(text_buf, TXT_DPMS_LOGIN, 13);
            uart1_puts(text_buf);
            g_update_state = 3;
            update_send_credentials();
            break;
        case 4:
            delay(65530u);
            g16_387c = 0x5dc0;
            if (g_update_step == 0) {
                update_send_credentials();
                copy_bytes(text_buf, TXT_DPMS_GETADSPINFO, 19);
                memset_(0x2fcb, 0, 20);
                memset_(0x2fdf, 0, 260);
                uart1_puts(text_buf);
                g_update_state = 6;
                update_query_dsp();
                g_dl_target = 2;
            } else if (g_update_step == 1) {
                update_send_credentials();
                copy_bytes(text_buf, TXT_DPMS_GETMODULEINFO, 21);
                memset_(0x2fcb, 0, 20);
                memset_(0x2fdf, 0, 260);
                uart1_puts(text_buf);
                g_update_state = 6;
                update_query_module();
                g_dl_target = 3;
            } else if (g_update_step == 2) {
                update_send_credentials();
                copy_bytes(text_buf, TXT_GETMCU, 11);
                memset_(0x2fcb, 0, 20);
                memset_(0x2fdf, 0, 260);
                uart1_puts(text_buf);
                g_update_state = 6;
                update_query_mcu();
                g_dl_target = 1;
            }
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            break;
        case 5:
        case 0x0a:
            draw_icon8(0x14, 0x2296, 0x32, 0);
            g_update_state = 255;
            if (g_update_error == 1) {
                sprintf_ram(text_buf, TXT_LOGIN_FAILED_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            } else if (g_update_error == 2) {
                sprintf_ram(text_buf, TXT_SERVER_IS_BUSY_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            } else if (g_update_error == 3) {
                sprintf_ram(text_buf, TXT_CONNECTION_FAIL_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            } else {
                sprintf_ram(text_buf, TXT_CONNECTION_FAIL_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            }
            g_ui_timeout = 600;
            while (g_ui_timeout > 0) {
            }
            g_update_run_item = 0;
            copy_bytes(text_buf, TXT_WAIT_FOR_REBOOT, 19);
            oled_draw_text_ram(strlen_(text_buf), text_buf, 0x0a, 0, 0, 0);
            g_ui_timeout = 600;
            while (g_ui_timeout > 0) {
            }
            system_power_off(0, 0);
            delay(60000u);
            g8_372a = 1;
            system_boot();
            break;
        case 7:
            g_update_state = 8;
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            if (g_update_step == 0) {
                uart1_puts(0x2fcb);
                uart1_puts(TXT_CRLF_E9AA);
                uart1_puts(0x3cec);
                if ((int16_t)strcmp_(0x2fcb, 0x3cec) > 0 || g_dsp_absent == 1) {
                    g_update_available |= 1;
                    copy_bytes(text_buf, TXT_DSP_DOWNLOAD, 15);
                    uart1_puts(text_buf);
                    draw_text_centered(text_buf, 0, 0, 0);
                    g_dl_percent = 0;
                    update_report_url(0x2fdf);
                } else {
                    g_update_step++;
                    g_update_state = 4;
                }
            } else if (g_update_step == 1) {
                uart1_puts(0x3a83);
                uart1_puts(TXT_CRLF_E9AA);
                uart1_puts(0x2fcb);
                if ((g_update_available & 1u) != 0) {
                    g_dl_minutes -= 5;
                }
                if ((int16_t)strcmp_(0x2fcb, 0x3a83) > 0) {
                    g_update_available |= 2;
                    copy_bytes(text_buf, TXT_EIMG_DOWNLOAD, 16);
                    uart1_puts(text_buf);
                    draw_text_centered(text_buf, 0, 0, 0);
                    g_dl_percent = 0;
                    update_report_url(0x2fdf);
                } else {
                    g_update_step++;
                    g_update_state = 4;
                }
            } else if (g_update_step == 2) {
                v8 = g8_2fcc * 100u + (g8_2fcb + 0xffd0u) * 1000 + g8_2fce * 10u + g8_2fcf + 0xeb30u;
                if ((((uint16_t)g_update_available >> 1) & 1) != 0) {
                    g_dl_minutes--;
                }
                if ((uint16_t)(g8_371f << 8) + g16_3720 < v8 && g8_2fcb != 0) {
                    g_update_available |= 4;
                    copy_bytes(text_buf, TXT_SYSTEM_DOWNLOAD, 18);
                    uart1_puts(text_buf);
                    draw_text_centered(text_buf, 0, 0, 0);
                    g_dl_percent = 0;
                    update_report_url(0x2fdf);
                } else {
                    g_update_state = 255;
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                    sprintf_ram(text_buf, TXT_FSF, g_update_available);
                    uart1_puts(text_buf);
                    if (g_update_available != 0) {
                        for (i = 0; (int16_t)i <= 99; i++) {
                            delay(60000u);
                        }
                        oled_draw_text_ram(0x11, TXT_UPDATING_COMPLETE, 7, 0, 0, 0);
                        delay(60000u);
                        timer1_stop();
                        timer2_stop();
                        timer3_stop();
                        timer4_stop();
                        timer5_stop();
                        uart1_close();
                        uart2_close();
                        jump_to(0x5000);
                    }
                    g_update_run_item = 3;
                    g8_3878 = 1;
                }
            }
            break;
        case 9:
            g_update_state = 11;
            if (g_update_step == 1) {
                copy_bytes(text_buf, TXT_DPMS_STARTMODULEUPDATE, 25);
                uart1_puts(text_buf);
                reg_write(0x28, 0x23, 0x20);
            } else {
                copy_bytes(text_buf, TXT_DPMS_STARTUARTDOWNLOAD, 25);
                uart1_puts(text_buf);
                if (g_net_state == 20) {
                    g_dl_retries = 1;
                    memset_(u2_packet, 0, 1024);
                    switch ((uint16_t)g_dl_target) {
                    case 1:
                        g_dl_address = 0x300000ul;
                        extflash_write_block(0, 0x30, 0, 0x3e);
                        update_download_start(0x200, g_dl_retries);
                        break;
                    case 2:
                        g_dl_address = 0x8000ul;
                        dsp_init_flash();
                        dsp_flash_erase();
                        update_download_start(0x400, g_dl_retries);
                        break;
                    case 0:
                    case 3:
                        g_dl_address = 0ul;
                        update_download_start(0x400, g_dl_retries);
                        break;
                    default:
                        break;
                    }
                }
            }
            break;
        default:
            break;
        }
        if (g_update_state == 6 && g16_387c == 0) {
            g_update_state = 10;
            g_update_error = 3;
        }
        system_poll();
        if (g_menu_exit == 1) {
            ui_set_page(v4);
            g_update_step = 0;
            g_redraw_home = 1;
            break;
        }
    }
}

/* 0x01cc06 */
void menu_info(void)
{
    uint16_t i, v2, v4, t24, t25, t26;

    v4 = 0;
    g8_3846 = 0;
    g16_3848 = 0xac00u;
    g16_384a = 263;
    g_update_error = 0;
    g_update_info_item = 0;
    g8_387f = 0;
    g_update_available = 0;
    ui_set_page(PAGE_UPDATE_INFO);
    g_update_step = 0;
    g_anim_frame = 0;
    g8_3880 = 0;
    v2 = 0;
    if (g8_0a68 == 0) {
        g_update_state = 2;
    } else if (g8_0a68 == 1) {
        g_update_state = 1;
        link_request_and_dispatch(0, REG_NET);
    }
    g_update_step = 0;
    g_text_x = oled_text_width(0x15a2);
    g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
    oled_draw_text(wstrlen(0x15a2), 0x15a2, g_text_x, 0, 0, 0);
    link_request_and_dispatch(1, REG_VERSION);
    while (g_unit_on == 1) {
        if (g_update_state != 255 && g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        switch ((uint16_t)g_update_state) {
        case 1:
            if (g_update_state == 1 && (g_net_link_a == 1 || g_net_link_b == 1)) {
                g_update_state = 2;
            }
            break;
        case 2:
            copy_bytes(text_buf, TXT_DLI, 6);
            uart1_puts(text_buf);
            g_update_state = 3;
            update_send_credentials();
            break;
        case 4:
            delay(65530u);
            g16_387c = 0x5dc0;
            if (g_update_step == 0) {
                update_send_credentials();
                copy_bytes(text_buf, TXT_GETADSP, 12);
                memset_(0x2fcb, 0, 20);
                memset_(0x2fdf, 0, 260);
                uart1_puts(text_buf);
                g_update_state = 6;
                update_query_dsp();
                g_dl_target = 2;
            } else if (g_update_step == 1) {
                update_send_credentials();
                copy_bytes(text_buf, TXT_GETBCO, 11);
                memset_(0x2fcb, 0, 20);
                memset_(0x2fdf, 0, 260);
                uart1_puts(text_buf);
                g_update_state = 6;
                update_query_module();
                g_dl_target = 3;
            } else if (g_update_step == 2) {
                update_send_credentials();
                copy_bytes(text_buf, TXT_GETMCU, 11);
                memset_(0x2fcb, 0, 20);
                memset_(0x2fdf, 0, 260);
                uart1_puts(text_buf);
                g_update_state = 6;
                update_query_mcu();
                g_dl_target = 1;
            }
            break;
        case 5:
        case 0x0a:
            draw_icon8(0x14, 0x2296, 0x32, 0);
            g_update_state = 255;
            if (g_update_error == 1) {
                sprintf_ram(text_buf, TXT_LOGIN_FAILED_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            } else if (g_update_error == 2) {
                sprintf_ram(text_buf, TXT_SERVER_IS_BUSY_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            } else if (g_update_error == 3) {
                sprintf_ram(text_buf, TXT_CONNECTION_FAIL_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            } else {
                sprintf_ram(text_buf, TXT_CONNECTION_FAIL_0, g_update_error);
                draw_text_centered(text_buf, 0, 0, 0);
            }
            if (g8_0a68 == 1) {
                g_ui_timeout = 600;
                while (g_ui_timeout > 0) {
                }
                g_update_run_item = 0;
                copy_bytes(text_buf, TXT_WAIT_FOR_REBOOT, 19);
                oled_draw_text_ram(strlen_(text_buf), text_buf, 0x0a, 0, 0, 0);
                g_ui_timeout = 600;
                while (g_ui_timeout > 0) {
                }
                system_power_off(0, 0);
                delay(60000u);
                g8_372a = 1;
                system_boot();
            }
            break;
        case 7:
            if (g8_3880 == 0) {
                g_update_state = 8;
                delay(65530u);
                delay(65530u);
                delay(65530u);
                delay(65530u);
                delay(65530u);
                delay(65530u);
                if (g_update_step == 0) {
                    uart1_puts(0x2fcb);
                    uart1_puts(TXT_CRLF_E9AA);
                    uart1_puts(0x3cec);
                    if ((int16_t)strcmp_(0x2fcb, 0x3cec) > 0 || g_dsp_absent == 1) {
                        g_update_available |= 1;
                    }
                    g_update_step++;
                    g_update_state = 4;
                } else if (g_update_step == 1) {
                    uart1_puts(0x3a83);
                    uart1_puts(TXT_CRLF_E9AA);
                    uart1_puts(0x2fcb);
                    if ((int16_t)strcmp_(0x2fcb, 0x3a83) > 0) {
                        g_update_available |= 2;
                    }
                    g_update_step++;
                    g_update_state = 4;
                } else if (g_update_step == 2) {
                    v4 = g8_2fcc * 100u + (g8_2fcb + 0xffd0u) * 1000 + g8_2fce * 10u + g8_2fcf + 0xeb30u;
                    if ((uint16_t)(g8_371f << 8) + g16_3720 < v4 && g8_2fcb != 0) {
                        g_update_available |= 4;
                    }
                    g_update_state = 255;
                    sprintf_ram(text_buf, TXT_FSF, g_update_available);
                    uart1_puts(text_buf);
                    draw_icon8(0x14, 0x2296, 0x32, 0);
                    if (g_update_available != 0) {
                        g_dl_minutes = 0;
                        if ((g_update_available & 1u) != 0) {
                            g_dl_minutes += 5;
                        }
                        if ((((uint16_t)g_update_available >> 1) & 1) != 0) {
                            g_dl_minutes++;
                        }
                        if ((((uint16_t)g_update_available >> 2) & 1) != 0) {
                            g_dl_minutes += 3;
                        }
                        g_update_info_item = 0;
                        g8_387f = 1;
                    } else {
                        g_update_info_item = 255;
                        g8_387f = 1;
                    }
                }
            } else if (g8_3880 == 1) {
                g_update_state = 8;
                delay(65530u);
                if (g_update_step == 0) {
                    uart1_puts(0x2fcb);
                    uart1_puts(TXT_CRLF_E9AA);
                    uart1_puts(0x3cec);
                    if ((int16_t)strcmp_(0x2fcb, 0x3cec) > 0 || g_dsp_absent == 1) {
                        g_update_available |= 1;
                        copy_bytes(text_buf, TXT_DSP_DOWNLOAD, 15);
                        uart1_puts(text_buf);
                        draw_text_centered(text_buf, 0, 0, 0);
                        g_dl_percent = 0;
                        update_report_url(0x2fdf);
                    } else {
                        g_update_step++;
                        g_update_state = 4;
                    }
                } else if (g_update_step == 1) {
                    uart1_puts(0x3a83);
                    uart1_puts(TXT_CRLF_E9AA);
                    uart1_puts(0x2fcb);
                    if ((g_update_available & 1u) != 0) {
                        g_dl_minutes -= 5;
                    }
                    if ((int16_t)strcmp_(0x2fcb, 0x3a83) > 0) {
                        g_update_available |= 2;
                        copy_bytes(text_buf, TXT_EIMG_DOWNLOAD, 16);
                        uart1_puts(text_buf);
                        draw_text_centered(text_buf, 0, 0, 0);
                        g_dl_percent = 0;
                        update_report_url(0x2fdf);
                    } else {
                        g_update_step++;
                        g_update_state = 4;
                    }
                } else if (g_update_step == 2) {
                    v4 = g8_2fcc * 100u + (g8_2fcb + 0xffd0u) * 1000 + g8_2fce * 10u + g8_2fcf + 0xeb30u;
                    if ((((uint16_t)g_update_available >> 1) & 1) != 0) {
                        g_dl_minutes--;
                    }
                    if ((uint16_t)(g8_371f << 8) + g16_3720 < v4 && g8_2fcb != 0) {
                        g_update_available |= 4;
                        copy_bytes(text_buf, TXT_SYSTEM_DOWNLOAD, 18);
                        uart1_puts(text_buf);
                        draw_text_centered(text_buf, 0, 0, 0);
                        g_dl_percent = 0;
                        update_report_url(0x2fdf);
                    } else {
                        g_update_state = 255;
                        draw_progress_dots(6);
                        sprintf_ram(text_buf, TXT_FSF, g_update_available);
                        uart1_puts(text_buf);
                        if (g_update_available != 0) {
                            for (i = 0; (int16_t)i <= 99; i++) {
                                delay(60000u);
                            }
                            oled_draw_text_ram(0x11, TXT_UPDATING_COMPLETE, 7, 0, 0, 0);
                            delay(60000u);
                            timer1_stop();
                            timer2_stop();
                            timer3_stop();
                            timer4_stop();
                            timer5_stop();
                            uart1_close();
                            uart2_close();
                            jump_to(0x5000);
                            /* fallthrough */
                        }
                    }
                }
            }
            break;
        case 9:
            g_update_state = 11;
            if (g_update_step == 1) {
                copy_bytes(text_buf, TXT_DPMS_STARTMODULEUPDATE, 25);
                uart1_puts(text_buf);
                reg_write(0x28, 0x23, 0x20);
            } else {
                copy_bytes(text_buf, TXT_DPMS_STARTUARTDOWNLOAD, 25);
                uart1_puts(text_buf);
                if (g_net_state == 20) {
                    g_dl_retries = 1;
                    memset_(u2_packet, 0, 1024);
                    switch ((uint16_t)g_dl_target) {
                    case 1:
                        g_dl_address = 0x300000ul;
                        g_dl_percent = 0;
                        extflash_write_block(0, 0x30, 0, 0x3e);
                        update_download_start(0x200, g_dl_retries);
                        break;
                    case 2:
                        g_dl_address = 0x8000ul;
                        g_dl_percent = 0;
                        dsp_init_flash();
                        dsp_flash_erase();
                        update_download_start(0x400, g_dl_retries);
                        break;
                    case 0:
                    case 3:
                        g_dl_address = 0ul;
                        g_dl_percent = 0;
                        update_download_start(0x400, g_dl_retries);
                        break;
                    default:
                        break;
                    }
                }
            }
            break;
        default:
            break;
        }
        if (g8_387f != 0) {
            draw_update_info_item();
            g8_387f = 0;
            g_tick_flags &= ~0x100u;
            v2 = 0;
        }
        if (g_update_state == 255) {
            switch ((uint16_t)g_update_info_item) {
            case 0:
                if (oled_text_width(0xcc8) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
                    v2++;
                    oled_draw_text(wstrlen(0xcc8), 0xcc8, 0x0e, 0, v2, 0x0e);
                    t24 = v2;
                    if (t24 > oled_text_width(0xcc8) + 15) {
                        v2 = 0;
                    }
                    g_tick_flags &= ~0x100u;
                }
                break;
            case 1:
                if (oled_text_width(0xcfc) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
                    v2++;
                    oled_draw_text(wstrlen(0xcfc), 0xcfc, 0x0e, 0, v2, 0x0e);
                    t25 = v2;
                    if (t25 > oled_text_width(0xcfc) + 15) {
                        v2 = 0;
                    }
                    g_tick_flags &= ~0x100u;
                }
                break;
            case 0xff:
                if (oled_text_width(0x10d6) + 14 > 128 && (g_tick_flags & 0x100) != 0) {
                    v2++;
                    oled_draw_text(wstrlen(0x10d6), 0x10d6, 0, 0, v2, 0);
                    t26 = v2;
                    if (t26 > oled_text_width(0x10d6) + 15) {
                        v2 = 0;
                        g_menu_exit = 1;
                    }
                    g_tick_flags &= ~0x100u;
                }
                break;
            default:
                break;
            }
        }
        if (g_update_state == 6 && g16_387c == 0) {
            g_update_state = 10;
            g_update_error = 3;
        }
        system_poll();
        if (g_menu_exit == 1) {
            if (g_ui_page == PAGE_MESSAGE) {
                break;
            }
            g_update_step = 0;
            ui_set_page(PAGE_FW_UPDATE);
            g_menu_exit = 0;
            g8_3876 = 1;
            break;
        }
    }
}

/* 0x01d646 -- Schrittkette der Versionspruefung */
void update_check_task(void)
{
    uint16_t v0;

    v0 = 0;
    if (g_update_state == 255) {
        g_update_state = 2;
        link_request_and_dispatch(1, REG_VERSION);
    }
    switch ((uint16_t)g_update_state) {
    case 1:
        if (g_update_state != 1 || (g_net_link_a != 1 && g_net_link_b != 1)) {
            return;
        }
        g_update_state = 2;
        return;
    case 2:
        copy_bytes(text_buf, TXT_DLI, 6);
        uart1_puts(text_buf);
        g_update_state = 3;
        update_send_credentials();
        return;
    case 4:
        delay(65530u);
        if (g_update_step == 0) {
            update_send_credentials();
            copy_bytes(text_buf, TXT_GETADSP, 12);
            memset_(0x2fcb, 0, 20);
            memset_(0x2fdf, 0, 260);
            uart1_puts(text_buf);
            g_update_state = 6;
            update_query_dsp();
            g_dl_target = 2;
            return;
        }
        if (g_update_step == 1) {
            update_send_credentials();
            copy_bytes(text_buf, TXT_GETBCO, 11);
            memset_(0x2fcb, 0, 20);
            memset_(0x2fdf, 0, 260);
            uart1_puts(text_buf);
            g_update_state = 6;
            update_query_module();
            g_dl_target = 3;
            return;
        }
        if (g_update_step != 2) {
            return;
        }
        update_send_credentials();
        copy_bytes(text_buf, TXT_GETMCU, 11);
        memset_(0x2fcb, 0, 20);
        memset_(0x2fdf, 0, 260);
        uart1_puts(text_buf);
        g_update_state = 6;
        update_query_mcu();
        g_dl_target = 1;
        return;
    case 5:
    case 0x0a:
        g_update_state = 255;
        g8_3846 = 0;
        ui_refresh(0x60, 2);
        return;
    case 7:
        if (g8_3880 == 0) {
            g_update_state = 8;
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            delay(65530u);
            if (g_update_step == 0) {
                uart1_puts(0x2fcb);
                uart1_puts(TXT_CRLF_E9AA);
                uart1_puts(0x3cec);
                if ((int16_t)strcmp_(0x2fcb, 0x3cec) > 0 || g_dsp_absent == 1) {
                    g_update_available |= 1;
                }
                g_update_step++;
                g_update_state = 4;
            } else if (g_update_step == 1) {
                uart1_puts(0x3a83);
                uart1_puts(TXT_CRLF_E9AA);
                uart1_puts(0x2fcb);
                if ((int16_t)strcmp_(0x2fcb, 0x3a83) > 0) {
                    g_update_available |= 2;
                }
                g_update_step++;
                g_update_state = 4;
            } else if (g_update_step == 2) {
                v0 = g8_2fcc * 100u + (g8_2fcb + 0xffd0u) * 1000 + g8_2fce * 10u + g8_2fcf + 0xeb30u;
                if ((uint16_t)(g8_371f << 8) + g16_3720 < v0 && g8_2fcb != 0) {
                    g_update_available |= 4;
                }
                g_update_step = 0;
                g_update_state = 255;
                g8_3846 = 0;
                sprintf_ram(text_buf, TXT_FSF, g_update_available);
                uart1_puts(text_buf);
                if (g_update_available != 0) {
                    g_dl_minutes = 0;
                    if ((g_update_available & 1u) != 0) {
                        g_dl_minutes += 5;
                    }
                    if ((((uint16_t)g_update_available >> 1) & 1) != 0) {
                        g_dl_minutes++;
                    }
                    if ((((uint16_t)g_update_available >> 2) & 1) != 0) {
                        g_dl_minutes += 3;
                    }
                    g8_384c = 1;
                } else {
                    g8_384c = 0;
                }
                ui_refresh(0x60, g8_384c);
                if (g_update_available != 0 && g8_384d == 0) {
                    fw_update_start(0);
                }
                draw_icon8(0x14, 0x2296, 0x32, 0);
            }
        }
        break;
    default:
        break;
    }
}

/* 0x01d992 */
void menu_version(void)
{
    uint8_t v2;
    uint16_t v4, t7;

    v4 = 0;
    v2 = 0;
    ui_set_page(PAGE_VERSION);
    g_version_item = 0;
    g8_3882 = 1;
    link_request_and_dispatch(1, REG_VERSION);
    link_request_and_dispatch(1, 0x26);
    uart1_puts(0x3a83);
    g_ui_timeout = 1000;
    while (g_unit_on == 1) {
        if (g_ui_timeout == 0) {
            if (g_version_item == 0) {
                g_version_item = 1;
                g8_3882 = 1;
            }
            g_ui_timeout = 0xffffu;
        }
        if (g8_3882 != 0) {
            memset_(text_buf, 0, 100);
            switch ((uint16_t)(int8_t)g_version_item) {
            case 0:
                oled_draw_text_ram(7, TXT_VERSION_EA48, 0x2b, 0, 0, 0);
                break;
            case 1:
                copy_bytes(text_buf, TXT_DSD501, 8);
                switch (g_model_flags & 3u) {
                case 0:
                    strcat_(text_buf, TXT_CN);
                    break;
                case 1:
                    strcat_(text_buf, TXT_NA);
                    break;
                case 2:
                    strcat_(text_buf, TXT_JP);
                    break;
                case 3:
                    strcat_(text_buf, TXT_EU);
                    break;
                default:
                    break;
                }
                switch (g_model_flags & 4u) {
                case 0:
                    strcat_(text_buf, TXT_B);
                    break;
                case 4:
                    strcat_(text_buf, TXT_W);
                    break;
                default:
                    break;
                }
                oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, 0, 0);
                break;
            case 2:
                sprintf_ram(text_buf, TXT_SYS, g8_371f, g16_3720);
                oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, 0, 0);
                break;
            case 3:
                sprintf_ram(text_buf, TXT_SYS_BL, 1, v2);
                oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, 0, 0);
                break;
            case 4:
                if (g8_3cf9 <= 15) {
                    sprintf_ram(text_buf, TXT_DSP_0, g8_3cf8, g8_3cf9);
                } else {
                    sprintf_ram(text_buf, TXT_DSP, g8_3cf8, g8_3cf9);
                }
                oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, 0, 0);
                break;
            case 5:
                g_tick_flags &= ~0x100u;
                v4 = 0;
                copy_bytes(text_buf, TXT_NET_BL, 9);
                strcat_(text_buf, 0x3a6e);
                oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, 0, 0);
                break;
            case 6:
                g_tick_flags &= ~0x100u;
                v4 = 0;
                copy_bytes(text_buf, TXT_NET_IMG, 10);
                strcat_(text_buf, 0x3a83);
                oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, 0, 0);
                break;
            default:
                break;
            }
            g8_3882 = 0;
        }
        if ((g_version_item == 5 || g_version_item == 6) && (g_tick_flags & 0x100) != 0) {
            memset_(text_buf, 0, 100);
            v4++;
            if (g_version_item == 5) {
                copy_bytes(text_buf, TXT_NET_BL, 9);
                strcat_(text_buf, 0x3a6e);
            } else if (g_version_item == 6) {
                copy_bytes(text_buf, TXT_NET_IMG, 10);
                strcat_(text_buf, 0x3a83);
            }
            oled_draw_text_ram(strlen_(text_buf), text_buf, 1, 0, v4, 0);
            t7 = v4;
            if (t7 > oled_text_width_ram(text_buf) + 15) {
                v4 = 0;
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

/* 0x01dcba */
void menu_protection(void)
{
    ui_set_page(PAGE_PROTECTION);
    g8_3883 = 0;
    g8_3884 = 1;
    g_ui_timeout = 1000;
    while (g_unit_on == 1) {
        if (g_ui_timeout == 0) {
            if (g8_3883 == 0) {
                g8_3883 = 1;
                g8_3884 = 1;
            } else {
                g8_3883++;
                if ((int8_t)g8_3883 > 2) {
                    g8_3883 = 1;
                }
                g8_3884 = 1;
            }
            g_ui_timeout = 600;
        }
        if (g8_3884 != 0) {
            switch ((uint16_t)(int8_t)g8_3883) {
            case 0:
                copy_bytes(text_buf, TXT_DETECT_PROTECTION, 18);
                draw_text_centered(text_buf, 0, 0, 0);
                break;
            case 1:
                if (g_protect_code1 == 255 && g_protect_code2 == 255) {
                    copy_bytes(text_buf, TXT_NO_PROTECT, 11);
                    draw_text_centered(text_buf, 0, 0, 0);
                } else if (g_protect_code1 != 255 && g_protect_code2 == 255) {
                    copy_bytes(text_buf, TXT_OVER_CURRENT, 13);
                    draw_text_centered(text_buf, 0, 0, 0);
                } else if (g_protect_code1 == 255 && g_protect_code2 != 255) {
                    copy_bytes(text_buf, TXT_THERMAL, 8);
                    draw_text_centered(text_buf, 0, 0, 0);
                } else if (g_protect_code1 != 255 && g_protect_code2 != 255) {
                    copy_bytes(text_buf, TXT_OVER_CURRENT, 13);
                    draw_text_centered(text_buf, 0, 0, 0);
                }
                break;
            case 2:
                if (g_protect_code1 == 255 && g_protect_code2 == 255) {
                    copy_bytes(text_buf, TXT_NO_PROTECT, 11);
                    draw_text_centered(text_buf, 0, 0, 0);
                } else if (g_protect_code1 != 255 && g_protect_code2 == 255) {
                    copy_bytes(text_buf, TXT_OVER_CURRENT, 13);
                    draw_text_centered(text_buf, 0, 0, 0);
                } else if (g_protect_code1 == 255 && g_protect_code2 != 255) {
                    copy_bytes(text_buf, TXT_THERMAL, 8);
                    draw_text_centered(text_buf, 0, 0, 0);
                } else if (g_protect_code1 != 255 && g_protect_code2 != 255) {
                    copy_bytes(text_buf, TXT_THERMAL, 8);
                    draw_text_centered(text_buf, 0, 0, 0);
                }
                break;
            default:
                break;
            }
            g8_3884 = 0;
        }
        system_poll();
    }
}

/* 0x01dfc6 */
void menu_factory_reset_confirm(void)
{
    ui_set_page(PAGE_FACTORY_RESET_CONFIRM);
    g_ui_timeout = 800;
    draw_icon8(0x14, 0x2296, 0x32, 0);
    copy_bytes(text_buf, TXT_FACTORY_RESET, 14);
    uart1_puts(text_buf);
    draw_text_centered(text_buf, 0, 0, 0);
    reg_write(0x28, 0x24, 0x21);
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
    rtc_write(2, 0);
    rtc_write(3, 0);
    rtc_write(4, 0);
    system_power_off(0, 0);
    delay(60000u);
    g8_372a = 1;
    system_boot();
}

/* 0x01e08e */
void menu_dpms_mode(void)
{
    ui_set_page(PAGE_DPMS);
    g_ui_timeout = 800;
    copy_bytes(text_buf, TXT_DPMS_MODE, 10);
    uart1_puts(text_buf);
    draw_text_centered(text_buf, 0, 0, 0);
    while (g_ui_timeout > 0) {
    }
    fw_update_start(0);
}

/* 0x01e0e8 */
void menu_develop_mode(void)
{
    ui_set_page(PAGE_DEVELOP);
    g_ui_timeout = 800;
    copy_bytes(text_buf, TXT_DEVELOP_MODE, 13);
    uart1_puts(text_buf);
    draw_text_centered(text_buf, 0, 0, 0);
    while (g_ui_timeout > 0) {
    }
    g16_3826 = 1;
    fw_update_start(0);
    g16_3826 = 0;
}

/* 0x01e14a */
void menu_message_ok(void)
{
    uint16_t v0, v2, v4;

    v4 = 0;
    v0 = 0;
    ui_set_page(0x20);
    v2 = oled_text_width(0x1768);
    g8_389f = 0;
    g8_38a0 = 1;
    g_ui_timeout = 300;
    while (g_unit_on == 1) {
        if (g8_38a0 == 1) {
            draw_message_ok(0);
            g8_38a0 = 0;
        }
        if (v2 > 128 && g8_389f == 0 && (g_tick_flags & 0x100) != 0) {
            v4++;
            draw_message_ok(v4);
            if (v4 > v2 + 15) {
                v4 = 0;
                v0 = 1;
            }
            g_tick_flags &= ~0x100u;
        }
        if (v2 > 128 && v0 == 1) {
            g8_38a0 = 1;
            g8_389f = 1;
            v0 = 0;
            g_ui_timeout = 300;
        } else if (g_ui_timeout == 0 && g8_389f == 1) {
            g8_38a0 = 1;
            g8_389f = 0;
            g_ui_timeout = 300;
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

/* 0x01e23a */
void menu_wait_progress(void)
{
    uint16_t v0, v2;

    v2 = 0;
    v0 = 0;
    ui_set_page(0x21);
    g8_38b6 = 0;
    g8_38b7 = 1;
    v0 = oled_text_width_ram(0x38a1);
    while (g_unit_on == 1) {
        if (g8_38b6 == 0 && g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        if (g8_38b7 != 0) {
            if (g8_38b6 == 0) {
                oled_draw_text_ram(strlen_(0x38a1), 0x38a1, 0, 0, 0, 0);
            }
            g8_38b7 = 0;
        }
        if (g8_38b6 == 0 && v0 > 128 && g8_389f == 0 && (g_tick_flags & 0x100) != 0) {
            v2++;
            oled_draw_text_ram(strlen_(0x38a1), 0x38a1, 0, 0, v2, 0);
            if (v2 > v0) {
                v2 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g8_0a68 == 0) {
            g_menu_exit = 1;
        }
        if (g_menu_exit == 1) {
            g8_0a79 = 0;
            ui_set_page(PAGE_HOME);
            draw_icon8(0x14, 0x2296, 0x32, 0);
            g_menu_exit = 0;
            if (g_display_text_shown != 0) {
                break;
            }
            g_redraw_home = 1;
            break;
        }
    }
}

/* 0x01e34c */
void menu_network_standby(void)
{
    uint8_t v8;
    uint16_t v0, v2, v4, v6, v12;
    volatile struct { uint8_t buf[2]; } loc __attribute__((aligned(2)));

    v12 = 0;
    v6 = wstrlen(WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u);
    v4 = wstrlen(WTXT_NETWORK_ALWAYS_ON + g_language * 80u);
    v2 = oled_text_width(WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u);
    v0 = oled_text_width(WTXT_NETWORK_ALWAYS_ON + g_language * 80u);
    g_ui_timeout = 0xffffu;
    v8 = g_ui_page;
    g_ui_page = 38;
    menu_show_navigation_hint();
    g8_38b8 = 1;
    g_net_standby_item = 0;
    draw_icon16(0x0e, 0xd4e6u, 0, 0, 0);
    while (g_unit_on == 1) {
        if (g8_38b8 != 0) {
            MEM16(ADDR(loc.buf)) = g_net_standby_item;
            switch (MEM16(ADDR(loc.buf))) {
            case 0:
                oled_draw_text(wstrlen(WTXT_NETWORK_ALWAYS_ON + g_language * 80u),
                               WTXT_NETWORK_ALWAYS_ON + g_language * 80u, 0x0e, 0, 0, 0x0e);
                break;
            case 1:
                oled_draw_text(wstrlen(WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u),
                               WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u, 0x0e, 0, 0, 0x0e);
                break;
            default:
                break;
            }
            v12 = 0;
            g8_38b8 = 0;
        }
        if (g_net_standby_item == 1) {
            if ((int16_t)(v2 + 14) > 128 && (g_tick_flags & 0x100) != 0) {
                v12++;
                oled_draw_text(v6, WTXT_NETWORK_OFF_IN_STANDBY + g_language * 110u, 0x0e, 0, v12, 0x0e);
                if ((int16_t)(v2 + 15) < (int16_t)v12) {
                    v12 = 0;
                }
                g_tick_flags &= ~0x100u;
            }
        } else if (g_net_standby_item == 0 && (int16_t)(v0 + 14) > 128 && (g_tick_flags & 0x100) != 0) {
            v12++;
            oled_draw_text(v4, WTXT_NETWORK_ALWAYS_ON + g_language * 80u, 0x0e, 0, v12, 0x0e);
            if ((int16_t)(v0 + 15) < (int16_t)v12) {
                v12 = 0;
            }
            g_tick_flags &= ~0x100u;
        }
        system_poll();
        if (g_ui_timeout != 0 && g_menu_exit != 1) {
            continue;
        }
        if (g_network_control == 1) {
            sprintf_ram(ADDR(loc.buf), TXT_E2F5, g_network_control);
            cne_command(TXT_KEY_NETWORKSETUP_E3CB, 0, ADDR(loc.buf));
        }
        g_ui_page = v8;
        g_menu_exit = 0;
        break;
    }
}

/* 0x01e578 -- Tasten und Fernbedienung bedienen */
void poll_inputs(void)
{
    if ((g_key_flags & 4) == 0 && (g_ir_flags & 4) == 0) {
        g16_36ea = 0;
    }
    if ((g_key_flags & 1) != 0 && (g_key_flags & 2) != 0) {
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
    } else if ((g_key_flags & 4) != 0 && g_key_hold_count > 19) {
        g_key_flags &= ~1u;
        g_last_key = (uint8_t)button_hold();
    }
    if ((g_ir_flags & 2) != 0 && (g_ir_flags & 8) != 0) {
        g_ir_flags &= ~2u;
        if (g_ir_hold_count <= 19) {
            g_last_key = (uint8_t)ir_command();
        }
    }
}

/* 0x01e614 */
void menu_wifi_sharing(void)
{
    uart1_puts(TXT_MSG_WIFISHARING);
    g8_38bc = 1;
    g8_38ba = 0;
    g8_38bb = 1;
    ui_set_page(PAGE_WIFI_SHARING);
    g_ui_timeout = 0x2ee0;
    while (g_unit_on == 1) {
        if (g8_38bb != 0) {
            switch ((uint16_t)g8_38ba) {
            case 0:
                g_text_x = oled_text_width(0x160c);
                g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
                oled_draw_text(wstrlen(0x160c), 0x160c, g_text_x, 0, 0, 0);
                break;
            case 1:
                g_text_x = oled_text_width(WTXT_CONNECTED + g_language * 26u);
                g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
                oled_draw_text(wstrlen(WTXT_CONNECTED + g_language * 26u), WTXT_CONNECTED + g_language * 26u,
                               g_text_x, 0, 0, 0);
                g_ui_timeout = 600;
                break;
            case 2:
                g_text_x = oled_text_width(WTXT_CONNECTION_FAILED + g_language * 50u);
                if ((int16_t)g_text_x > 128) {
                    g_text_x = 0;
                    menu_scroll_text(g_language * 50u + 0xba0cu);
                } else {
                    g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
                    oled_draw_text(wstrlen(WTXT_CONNECTION_FAILED + g_language * 50u),
                                   WTXT_CONNECTION_FAILED + g_language * 50u, g_text_x, 0, 0, 0);
                }
                g_ui_timeout = 600;
                break;
            default:
                break;
            }
            g8_38bb = 0;
        }
        system_poll();
        if (g_ui_timeout == 0 && g8_38ba == 0) {
            g8_38ba = 2;
            g8_38bb = 1;
            g_ui_timeout = 600;
        }
        if (g_menu_exit != 1 && g_ui_timeout != 0) {
            continue;
        }
        g8_384f = 0;
        g8_38bc = 0;
        if (g_ui_page == PAGE_MESSAGE) {
            break;
        }
        ui_set_page(PAGE_HOME);
        g_menu_exit = 0;
        g_redraw_home = 1;
        break;
    }
}
