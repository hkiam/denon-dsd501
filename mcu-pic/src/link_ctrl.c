/*
 * link_ctrl.c -- Handshake und Zustaende des Modul-Links.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x00fe9a -- Pins und Status des Modul-Links */
void link_pins_init(void)
{
    PIN_HIGH(MODULE_CS);
    BIT_CLR(TRISD, 4);
    BIT_CLR(TRISD, 1);
    BIT_CLR(TRISD, 2);
    BIT_SET(TRISD, 3);
    g_link_flags &= ~8u;
    g_link_flags &= ~0x80u;
    g_link_flags &= ~4u;
    g16_3a52 = 1;
    g16_3a66 = 0;
    g8_3a57 = 0;
}

/* 0x00feca -- auf SPI_REQ (RD5) warten */
void link_wait_req_low_high(void)
{
    while ((PORTD & 0x20) != 0) {
        buffer_service();
    }
    g_anim_timer = 200;
    while ((PORTD & 0x20) == 0) {
        if (g_start_progress <= 98) {
            buffer_service();
        }
    }
}

/* 0x00ff00 -- Boot-Handshake des Moduls ueber SPI_REQ */
void link_wait_module_boot(void)
{
    uint16_t v0;
    uint32_t v2l;

    v2l = 0ul;
    v0 = 0;
    v2l = 0ul;
    uart1_put_hex(TXT_1_4_SPI_REQ_IO, ((uint16_t)(uint8_t)PORTD >> 5) & 1);
    while ((PORTD & 0x20) == 0) {
        if ((int32_t)v2l > 79) {
            break;
        }
        delay(120);
        v2l++;
    }
    uart1_put_hex(TXT_2_4_SPI_REQ_IO, ((uint16_t)(uint8_t)PORTD >> 5) & 1);
    v2l = 0ul;
    g_anim_timer = 200;
    g_text_x = oled_text_width(0x160c);
    g_text_x = (int16_t)(128 - g_text_x) / (int16_t)2u;
    oled_draw_text(wstrlen(0x160c), 0x160c, g_text_x, 0, 0, 0);
    while ((PORTD & 0x20) != 0) {
        if ((int32_t)v2l > 0x3fff) {
            break;
        }
        delay(120);
        v2l++;
    }
    uart1_put_hex(TXT_3_4_SPI_REQ_IO, ((uint16_t)(uint8_t)PORTD >> 5) & 1);
    v2l = 0ul;
    while ((PORTD & 0x20) == 0) {
        if ((int32_t)v2l > 8191) {
            break;
        }
        v2l++;
        if (g_anim_timer == 0) {
            g_anim_timer = 200;
            draw_progress_dots(g_anim_frame % 6 + 1);
            g_anim_frame++;
        }
        v0++;
        delay(1200);
    }
    uart1_put_hex(TXT_4_4_SPI_REQ_IO, ((uint16_t)(uint8_t)PORTD >> 5) & 1);
}

/* 0x01003e -- Netzwerkquelle beim Modul anwaehlen */
void server_connect(void)
{
    if ((int16_t)g16_382a < 0) {
        g_buffering = 1;
        g_connection_lost = 0;
        if (g_net_link_a == 0 && g_net_link_b == 0) {
            g_connection_lost = 1;
        }
        if (!SOURCE_IS_NETWORK()) {
            return;
        }
        g16_18ea = 1;
        switch ((uint16_t)g_source) {
        case 1:
            reg_write(0x52, 0, 0);
            return;
        case 2:
            reg_write(0x52, 1, 0);
            return;
        case 3:
            reg_write(0x52, 2, 0);
            return;
        case 8:
            uart1_puts(TXT_CRLF);
            if (g8_3330 != 0) {
                uart1_puts(0x3330);
                uart1_puts(TXT_CRLF);
            }
            if (g8_3430 != 0) {
                uart1_puts(0x3430);
                uart1_puts(TXT_CRLF);
            }
            sprintf_ram(text_buf, TXT_MIMETYPE_0X, g8_3630);
            uart1_puts(text_buf);
            if (g8_3330 != 0 && g8_3430 != 0 && g8_3630 != 0) {
                reg_write_block(0x4e, strlen_(0x3330), 0x3330);
                reg_write_block(0x4f, strlen_(0x3430), 0x3430);
                reg_write(0x50, g8_3630, 0);
            }
            break;
        default:
            break;
        }
    }
}

/* 0x01015a -- Wiedergabezustand der aktuellen Quelle */
uint16_t playback_state(void)
{
    uint16_t v0;

    v0 = 2;
    switch ((uint16_t)g_source) {
    case 4:
        v0 = g_play_state;
        return v0;
    case 0:
        v0 = g_play_state;
        return v0;
    case 1:
    case 2:
    case 3:
    case 8:
        if (g_play_state == 2 || g_play_state == 0 || g_stream_running == 0) {
            v0 = 2;
            return v0;
        }
        if (g_stream_running != 1) {
            return v0;
        }
        if (g_net_muted == 0) {
            v0 = 1;
            return v0;
        }
        if (g_net_muted != 1) {
            return v0;
        }
        v0 = 0;
        return v0;
    case 6:
    case 7:
        if (g_stream_running == 1) {
            v0 = 1;
            return v0;
        }
        if (g_play_state == 2) {
            v0 = 2;
            return v0;
        }
        v0 = 0;
        return v0;
    case 5:
        if (g_aux_muted == 0) {
            v0 = 1;
        } else if (g_aux_muted == 1) {
            v0 = 0;
        }
        /* fallthrough */
    default:
        return v0;
    }
}

/* 0x010222 -- 0 = Start / 1 = Pause / 2 = umschalten */
void playback_control(uint16_t action)
{
    uint16_t v0;

    uart1_puts(TXT_PLAY_PAUSE);
    v0 = playback_state();
    if (g_standby_countdown > 0) {
        g_standby_countdown = 0x57e40ul;
    }
    if (g8_3812 == 1) {
        g8_3812 = 0;
        g_screen_timer = 4000;
        g16_380e = 400;
        if (g8_37e7 == 1) {
            g8_37e7 = 0;
        }
        g_scroll_pos = 0;
        switch ((uint16_t)g_source) {
        case 4:
            g16_380e = 400;
            break;
        case 5:
            oled_draw_text_ram(strlen_(SOURCE_NAME(SRC_AUX)), SOURCE_NAME(SRC_AUX), g8_2381, 0, 0, 0);
            break;
        default:
            break;
        }
    }
    switch ((uint16_t)g_source) {
    case 0:
        if (action == 2) {
            reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
            return;
        }
        if (v0 == 1 && action == 1) {
            reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
            return;
        }
        switch (v0) {
        case 0:
        case 2:
            if (action != 0) {
                return;
            }
            reg_write(REG_DRC, 0xfa, 0);
            return;
        default:
            break;
        }
        break;
    case 1:
    case 2:
    case 3:
    case 8:
        if (v0 == 2) {
            switch (action) {
            case 0:
            case 1:
            case 2:
                uart1_puts(TXT_333);
                switch (action) {
                case 0: case 2: goto L_010346;
                case 1: goto L_010354;
                default: goto L_010366;
                }
                break;
            default:
                goto L_01037e;
            }
L_010346: ;
            g_net_muted = 0;
            goto L_010366;
L_010354: ;
            g_net_muted = 1;
            if (g_amp_mute_flag == 0) {
                amp_mute();
            }
L_010366: ;
            if (g_net_link_b == 0 && g_net_link_a == 0) {
                g_connection_lost = 1;
                return;
            }
            server_connect();
            return;
        }
L_01037e: ;
        if (v0 == 1) {
            switch (action) {
            case 1:
            case 2:
                g_net_muted = 1;
                amp_mute();
                draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                g_display_text_shown = 0;
                break;
            default:
                goto L_0103b0;
            }
        } else {
L_0103b0: ;
            if (v0 == 0) {
                switch (action) {
                case 0:
                case 2:
                    g_net_muted = 0;
                    amp_unmute();
                    draw_text_centered(SOURCE_NAME(g_source), 0, 0, 0);
                    g_display_text_shown = 1;
                    break;
                default:
                    break;
                }
            }
        }
        g_screen_timer = 4000;
        return;
    case 6:
        if (v0 == 1) {
            switch (action) {
            case 1:
            case 2:
                reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
                g_stream_running = 0;
                return;
            default:
                break;
            }
        }
        switch (action) {
        case 0:
        case 2:
            reg_write(REG_DRC, 0xfa, 0);
            g_stream_running = 1;
            return;
        default:
            break;
        }
        break;
    case 7:
        if (v0 == 1) {
            switch (action) {
            case 1:
            case 2:
                reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
                g_stream_running = 0;
                return;
            default:
                break;
            }
        }
        switch (action) {
        case 0:
        case 2:
            reg_write(REG_DRC, DRC_PLAYPAUSE, 0);
            g_stream_running = 1;
            draw_text_centered(SOURCE_NAME(g_source), 0, 0, 0);
            g16_37f6 = 400;
            return;
        default:
            break;
        }
        break;
    case 5:
        if (v0 == 1) {
            switch (action) {
            case 1:
            case 2:
                g_aux_muted = 1;
                amp_mute();
                draw_icon16(0x0a, 0xd4c6u, 0x3c, 0, 0);
                break;
            default:
                goto L_010536;
            }
        } else {
L_010536: ;
            switch (action) {
            case 0:
            case 2:
                g_aux_muted = 0;
                amp_unmute();
                draw_text_centered(SOURCE_NAME(SRC_AUX), 0, 0, 0);
                break;
            default:
                break;
            }
        }
        g_screen_timer = 4000;
        break;
    default:
        break;
    }
}

/* 0x010584 -- Meldung 0x51 an Register 0xF0 */
void sys_command_ack(uint8_t arg0)
{
    volatile struct { uint8_t buf[8]; } loc __attribute__((aligned(2)));

    MEM16(ADDR(loc.buf)) = 0;
    MEM16(ADDR(loc.buf) + 2) = 0;
    loc.buf[4] = 0;
    loc.buf[0] = 3;
    loc.buf[1] = 0;
    loc.buf[2] = 0x51;
    loc.buf[3] = arg0;
    reg_write_block(REG_SYS_COMMAND, 4, ADDR(loc.buf));
}
