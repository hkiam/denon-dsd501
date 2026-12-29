/*
 * console.c -- Debug-Konsole UART1 und DSP-Update.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x024bcc */
void uart1_putc(uint8_t arg0)
{
    while (((U1STA >> 8) & 2) != 0) {
    }
    U1TXREG = arg0;
}

/* 0x024be0 */
void uart1_init(void)
{
    uart1_close();
    uart1_int_config(0xff4cu);
    uart1_open(0xcc08u, 0x875du, 8);
    g8_3c72 = 0;
}

/* 0x024c0c -- DSP-Firmware ueber UART/Netz nachladen */
void dsp_update(void)
{
    uint8_t v8, v18, v22;
    uint16_t v0, v2, v6, v10, v12, v14, i, v20, v24;
    uint32_t t24, t27, t33, t36;

    i = 0;
    v14 = 0;
    v12 = 0;
    v10 = 0;
    v8 = 0;
    v6 = 0;
    v2 = 0;
    v0 = 0;
    g16_3c76 = 0xffffu;
    g_u2_count = 0;
    g_u2_expected = 0;
    v14 = (g8_27c1 << 8) + g8_27c0;
    sprintf_ram(text_buf, TXT_DATA_LENGTH, v14);
    uart1_puts(text_buf);
    v10 = (g8_27be << 8) + (g8_27bd << 2) + (g8_27bc << 8) + g8_27bb;
    sprintf_ram(text_buf, TXT_DATA_INDEX, v10);
    uart1_puts(text_buf);
    if (g_dl_target == 2) {
        if ((v10 - 1) % 10 == 0) {
            sprintf_ram(text_buf, TXT_DSP_MIN, g_dl_percent, g_dl_minutes - (uint8_t)((uint16_t)g_dl_percent / 20));
            draw_text_centered(text_buf, 0, 0, 0);
            if (g_dl_percent <= 99) {
                g_dl_percent++;
            }
        }
        if (v10 == 992) {
            sprintf_ram(text_buf, TXT_DSP_MIN, 0x64, g_dl_minutes);
            draw_text_centered(text_buf, 0, 0, 0);
            uart1_puts(text_buf);
        }
    } else if (g_dl_target == 1) {
        if ((v10 - 1) % 9 == 0) {
            sprintf_ram(text_buf, TXT_SYS_MIN, g_dl_percent, g_dl_minutes - (uint8_t)((uint16_t)g_dl_percent / 35));
            draw_text_centered(text_buf, 0, 0, 0);
            if (g_dl_percent <= 69) {
                g_dl_percent++;
            }
        }
        if (v10 == 604) {
            sprintf_ram(text_buf, TXT_SYS_MIN, 0x46, 1);
            draw_text_centered(text_buf, 0, 0, 0);
            uart1_puts(text_buf);
        }
    }
    v8 = g8_27bf;
    sprintf_ram(text_buf, TXT_DATA_TYPE_0X_02X, v8);
    uart1_puts(text_buf);
    v14 += 10;
    if (v14 <= 1039 && v10 != 0) {
        v12 = v14 - 3;
        for (i = 0; i < v12; i++) {
            v2 += MEM8(u2_packet + i);
        }
        v6 = (MEM8(u2_packet + v14 - 2) << 8) + MEM8(u2_packet + v14 - 3);
        if (g8_3c74 == 1) {
            uart1_puts(TXT_UART2_TIMEOUT_ASK_SMSC_TO_RESEND_PAC);
            v2 = 255;
            g8_3c74 = 0;
        }
        if (v6 == v2) {
            g16_3c7c = 0;
            switch ((uint16_t)v8) {
            case 0:
            case 3:
                switch ((uint16_t)g_dl_target) {
                case 1:
                    if (g_dl_address != 0ul) {
                        t24 = extflash_write(g16_3c7e, g16_3c80, 0x27c2, v14 - 10);
                        g_dl_address += t24;
                    }
                    g_dl_address = 0ul;
                    break;
                case 2:
                    g_dl_address = dsp_flash_write(g16_3c7e, g16_3c80, 0x27c2, v14 - 10);
                    dsp_boot_start();
                    dsp_boot_check();
                    g_dl_address = 0ul;
                    if (g_update_state == 11) {
                        g_update_step++;
                        g_update_state = 4;
                    }
                    break;
                case 5:
                    if (g_dl_address != 0ul) {
                        t27 = extflash_verify(g16_3c7e, g16_3c80, 0x27c2, v14 - 10);
                        g_dl_address += t27;
                    }
                    g_dl_address = 0ul;
                    break;
                default:
                    break;
                }
                g_dl_retries = 0;
                copy_bytes(text_buf, TXT_DOWNLOAD_COMPLETED, 23);
                uart1_puts(text_buf);
                if (g_dl_target == 2) {
                    copy_bytes(text_buf, TXT_DSP_CHECK_OK, 13);
                    draw_text_centered(text_buf, 0, 0, 0);
                }
                if (g_dl_target == 3) {
                    copy_bytes(text_buf, TXT_EIMG_CHECK_OK, 14);
                    draw_text_centered(text_buf, 0, 0, 0);
                }
                if (g_dl_target != 1) {
                    return;
                }
                uart1_puts(TXT_0X26_FOR_APP_GOTO_BL2_F1BB);
                bootflag_write(0);
                for (i = 0; i <= 9; i++) {
                    delay(60000u);
                }
                timer2_stop();
                timer3_stop();
                timer4_stop();
                timer5_stop();
                uart1_close();
                uart2_close();
                OSCTUN = 0;
                delay(30000u);
                jump_to(0x200);
                /* fallthrough */
            case 1:
            case 2:
                g_dl_retries++;
                switch ((uint16_t)g_dl_target) {
                case 1: goto L_0250e2;
                case 2: goto L_025116;
                case 5: goto L_025140;
                default: goto L_025174;
                }
                break;
            default:
                goto L_02532c;
            }
L_0250e2: ;
            t33 = extflash_write(g16_3c7e, g16_3c80, 0x27c2, v14 - 10);
            g_dl_address += t33;
            memset_(u2_packet, 0, 1024);
            update_download_start(0x200, g_dl_retries);
            return;
L_025116: ;
            g_dl_address = dsp_flash_write(g16_3c7e, g16_3c80, 0x27c2, v14 - 10);
            memset_(u2_packet, 0, 1024);
            update_download_start(0x400, g_dl_retries);
            return;
L_025140: ;
            t36 = extflash_verify(g16_3c7e, g16_3c80, 0x27c2, v14 - 10);
            g_dl_address += t36;
            memset_(u2_packet, 0, 1024);
            update_download_start(0x200, g_dl_retries);
            return;
L_025174: ;
            memset_(u2_packet, 0, 1024);
            update_download_start(0x400, g_dl_retries);
        } else {
            v24 = g16_3c7c;
            v22 = 0;
            if (v24 <= 39) {
                v22 = 1;
            }
            g16_3c7c = v24 + 1;
            if (v22 != 0) {
                sprintf_ram(text_buf, TXT_CHECKSUM_NOT_MATCH_DOWNLOAD_PACKET_A, g_dl_retries);
                uart1_puts(text_buf);
                g8_3c73++;
                if ((int16_t)((uint8_t)((uint16_t)g8_3c73 >> 1) + 11u) > 31) {
                    uart1_puts(TXT_OSC_REACHED_THE_MAX_VALUE_FAILED);
                } else {
                    sprintf_ram(text_buf, TXT_DO_COMPENSATION_BY_TUNING_OSC_AND_TR, g8_3c73);
                    uart1_puts(text_buf);
                    v0 = 74u - (uint8_t)((uint16_t)g8_3c73 >> 1);
                    if (((g8_3c73 ^ 1u) & 1) != 0) {
                        if ((int16_t)v0 > 63) {
                            OSCTUN = (uint8_t)(v0 + 192);
                        } else {
                            OSCTUN = (uint8_t)v0;
                        }
                    } else {
                        OSCTUN = (uint8_t)(((uint16_t)g8_3c73 >> 1) + 11);
                    }
                    (void)OSCTUN;
                    sprintf_ram(text_buf, TXT_FINE_TUNED_OSC_TO, OSCTUN);
                    uart1_puts(text_buf);
                    delay(200);
                }
                memset_(u2_packet, 0, 1024);
                if (g_dl_target == 2) {
                    update_download_start(0x400, g_dl_retries);
                } else {
                    if (g_dl_target != 1) {
                        return;
                    }
                    update_download_start(0x200, g_dl_retries);
                }
            } else {
                sprintf_ram(text_buf, TXT_DOWNLOAD_PACKET_FAILED_FOR_TIMES_STO, g_dl_retries, g16_3c7c);
                uart1_puts(text_buf);
                g16_3c7c = 0;
                OSCTUN = 0;
                delay(200);
            }
        }
    } else {
        v20 = g16_3c7c;
        v18 = 0;
        if (v20 <= 9) {
            v18 = 1;
        }
        g16_3c7c = v20 + 1;
        if (v18 != 0) {
            sprintf_ram(text_buf, TXT_L_DA, g_dl_retries);
            uart1_puts(text_buf);
            memset_(u2_packet, 0, 1024);
            if (g_dl_target == 1) {
                update_download_start(0x200, g_dl_retries);
            } else {
                update_download_start(0x400, g_dl_retries);
            }
        } else {
            g16_3c7c = 0;
            sprintf_ram(text_buf, TXT_DOWNLOAD_PACKET_FAILED_FOR_TIMES_STO, g_dl_retries, g16_3c7c);
            uart1_puts(text_buf);
        }
    }
L_02532c: ;
}

/* 0x025336 */
void ISR_ATTR isr_uart1_rx(void)
{
    BIT_CLR(IFS0, 11);
    while ((U1STA & 1) == 0) {
    }
    g8_3a2c = uart1_getc();
    MEM8(console_line + g8_3c70) = g8_3a2c;
    if (g8_3a2c == 13) {
        g8_3c72 = 1;
        MEM8(console_line + g8_3c70) = 0;
        g8_3c71 = g8_3c70;
        g8_3c70 = 0;
        while (((U1STA >> 8) & 2) != 0) {
        }
        uart1_putc_raw(g8_3a2c);
        while (((U1STA >> 8) & 2) != 0) {
        }
        uart1_putc_raw(0x0a);
    } else if (g8_3a2c == 8) {
        if (g8_3c70 == 0) {
            return;
        }
        while (((U1STA >> 8) & 2) != 0) {
        }
        uart1_putc_raw(g8_3a2c);
        while (((U1STA >> 8) & 2) != 0) {
        }
        uart1_putc_raw(0x20);
        while (((U1STA >> 8) & 2) != 0) {
        }
        uart1_putc_raw(g8_3a2c);
        g8_3c70--;
    } else if (g8_3c70 <= 63) {
        g8_3c70++;
        while (((U1STA >> 8) & 2) != 0) {
        }
        uart1_putc_raw(g8_3a2c);
    }
}

/* 0x025434 -- Befehle der Debug-Konsole */
void console_command(void)
{
    if (g8_3c72 == 1) {
        g8_3c72 = 0;
        copy_bytes(text_buf, TXT_MCU_CMD, 11);
        uart1_puts(text_buf);
        if (g8_2778 != 0) {
            sprintf_ram(text_buf, TXT_PROCESS_CMD, 0x2778);
            uart1_puts(text_buf);
            if (STR_EQ(console_line, 0xf2d5u)) {
                copy_bytes(text_buf, TXT_DPMS_ENTERBSL_F2D7, 16);
                uart1_puts(text_buf);
                reg_write(0x28, 0x21, 0x20);
            } else if (STR_EQ(console_line, 0xf2e7u)) {
                copy_bytes(text_buf, TXT_DPMS_LOGIN_F2E9, 13);
                uart1_puts(text_buf);
                update_send_credentials();
            } else if (STR_EQ(console_line, 0xf2f6u)) {
                copy_bytes(text_buf, TXT_DPMS_GETALLINFO, 18);
                uart1_puts(text_buf);
                update_cmd(0, 0);
                g_dl_target = 0;
            } else if (STR_EQ(console_line, TXT_31)) {
                copy_bytes(text_buf, TXT_DPMS_GETMAININFO, 19);
                uart1_puts(text_buf);
                update_query_mcu();
                g_dl_target = 1;
            } else if (STR_EQ(console_line, TXT_32)) {
                copy_bytes(text_buf, TXT_DPMS_GETADSPINFO_F323, 19);
                uart1_puts(text_buf);
                update_query_dsp();
                g_dl_target = 2;
            } else if (STR_EQ(console_line, TXT_33)) {
                copy_bytes(text_buf, TXT_DPMS_GETMODULEINFO_F339, 21);
                uart1_puts(text_buf);
                update_query_module();
                g_dl_target = 3;
            } else if (STR_EQ(console_line, 0xf34eu)) {
                copy_bytes(text_buf, TXT_DPMS_DOWNLOADUPDATEDATA, 26);
                uart1_puts(text_buf);
                update_report_url(0x2fdf);
            } else if (STR_EQ(console_line, 0xf36au)) {
                copy_bytes(text_buf, TXT_DPMS_STARTMODULEUPDATE_F36C, 25);
                uart1_puts(text_buf);
                reg_write(0x28, 0x23, 0x20);
            } else if (STR_EQ(console_line, 0xf385u)) {
                copy_bytes(text_buf, TXT_DPMS_STARTUARTDOWNLOAD_F387, 25);
                uart1_puts(text_buf);
                if (g_net_state != 20) {
                    return;
                }
                g_dl_retries = 1;
                memset_(u2_packet, 0, 1024);
                switch ((uint16_t)g_dl_target) {
                case 1:
                    g_dl_address = 0x300000ul;
                    extflash_write_block(0, 0x30, 0, 0x3e);
                    update_download_start(0x200, g_dl_retries);
                    return;
                case 2:
                    g_dl_address = 0x8000ul;
                    dsp_init_flash();
                    dsp_flash_erase();
                    update_download_start(0x400, g_dl_retries);
                    return;
                case 0:
                case 3:
                    g_dl_address = 0ul;
                    update_download_start(0x400, g_dl_retries);
                    break;
                default:
                    break;
                }
            } else if (STR_EQ(console_line, 0xf3a0u)) {
                copy_bytes(text_buf, TXT_DPMS_VERIFYMCU, 17);
                uart1_puts(text_buf);
                if (g_net_state != 20) {
                    return;
                }
                g_dl_retries = 1;
                memset_(u2_packet, 0, 1024);
                g_dl_target = 5;
                g_dl_address = 0x300000ul;
                g16_39be = 0;
                g16_39c0 = 0;
                update_download_start(0x200, g_dl_retries);
            } else if (STR_EQ(console_line, TXT_DBG_MSG_ON)) {
                copy_bytes(text_buf, TXT_DBG_MSG_ON_F3BE, 13);
                uart1_puts(text_buf);
                g8_0a7a = 1;
            } else if (STR_EQ(console_line, TXT_DBG_MSG_OFF)) {
                copy_bytes(text_buf, TXT_DBG_MSG_OFF_F3D7, 14);
                uart1_puts(text_buf);
                g8_0a7a = 0;
            } else if (STR_EQ(console_line, TXT_UNMUTE)) {
                amp_write(AMP2, 2, 0);
            } else if (STR_EQ(console_line, TXT_MUTE)) {
                amp_write(AMP2, 2, 8);
            } else if (STR_EQ(console_line, TXT_MM)) {
                PIN_LOW(AMP_ENABLE);
                delay(1000);
                PIN_HIGH(AMP_ENABLE);
            } else if (STR_EQ(console_line, TXT_PLAY)) {
                uart1_puts(TXT_PLAY_F3F9);
                playback_control(0);
            } else if (STR_EQ(console_line, TXT_PAUSE_F400)) {
                uart1_puts(TXT_PAUSE_F406);
                playback_control(1);
            } else if (STR_EQ(console_line, TXT_GO_SLEEP)) {
                uart1_puts(TXT_GO_SLEEP_F417);
                g_sleep_countdown = 0xc8ul;
            } else if (STR_EQ(console_line, TXT_RESET)) {
                uart1_puts(TXT_RESET_F428);
                module_power_cycle();
            } else if (STR_EQ(console_line, TXT_CHECKFIRMWARE)) {
                uart1_puts(TXT_CHECKFIRMWARE_F43E);
                g8_3846 = 1;
            } else if (STR_EQ(console_line, TXT_SR)) {
                uart1_puts(TXT_SR_F451);
                SFR8(0x42) |= 0xe0;
            }
        }
    }
}
