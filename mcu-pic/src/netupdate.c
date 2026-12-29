/*
 * netupdate.c -- Abfrage des Update-Servers.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x00778c -- Update-URL mit Zugangsdaten zusammensetzen */
void update_url_build(uint8_t arg0)
{
    switch (arg0 & 3u) {
    case 0:
        copy_bytes(0x3b5e, TXT_000300080000, 12);
        copy_bytes(0x3b6b, TXT_NHTZDMXZ, 8);
        return;
    case 1:
        copy_bytes(0x3b5e, TXT_000300080000, 12);
        copy_bytes(0x3b6b, TXT_NHTZDMXZ, 8);
        return;
    case 2:
        copy_bytes(0x3b5e, TXT_000300080000, 12);
        copy_bytes(0x3b6b, TXT_NHTZDMXZ, 8);
        return;
    case 3:
        copy_bytes(0x3b5e, TXT_000300080000, 12);
        copy_bytes(0x3b6b, TXT_NHTZDMXZ, 8);
        break;
    default:
        break;
    }
}

/* 0x007802 -- Antwort des Update-Servers auswerten */
void update_xml_parse(uint16_t arg0, uint16_t arg1)
{
    uint16_t v0, v10;

    if (arg0 != 0 && arg1 != 0) {
        v0 = arg0;
        for (;;) {
            arg1--;
            if (arg1 == 0xffffu) {
                break;
            }
            if (MEM8(v0) != '<') {
                if (MEM8(v0) == '>') {
                    MEM8(g16_3bce + 0x3129) = 0;
                    g16_3bce++;
                    if (g_xml_state == 1) {
                        if (STR_EQ(0x3129, TXT_ID)) {
                            g_xml_field = 0x2fbc;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_NAME)) {
                            g_xml_field = 0x2fc1;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_VERSION)) {
                            g_xml_field = 0x2fcb;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_FIRMWARE_URL)) {
                            g_xml_field = 0x2fdf;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_CHECKSUM)) {
                            g_xml_field = 0x30f7;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_HEAD_ADDR)) {
                            g_xml_field = 0x3101;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_START_ADDR)) {
                            g_xml_field = 0x310b;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_END_ADDR)) {
                            g_xml_field = 0x3115;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_CHECK_ADDR)) {
                            g_xml_field = 0x311f;
                            g_xml_field_len = 0;
                        } else if (STR_EQ(0x3129, TXT_ERROR_CODE)) {
                            g_xml_field = 0x30e3;
                            g_xml_field_len = 0;
                        } else {
                            g_xml_field = 0x3229;
                            g_xml_field_len = 0;
                        }
                        if (g8_3bcc == 47) {
                            g_xml_state = 4;
                            g8_39c8 = 10;
                            g8_39c9 = 13;
                            g8_39ca = 0;
                            uart1_puts(text_buf);
                        } else if (g8_3bcc == 63) {
                            g_xml_state = 4;
                            g8_39c8 = 10;
                            g8_39c9 = 13;
                            g8_39ca = 0;
                            uart1_puts(text_buf);
                        } else {
                            g_xml_state = 2;
                        }
                    } else if (g_xml_state == 3) {
                        g_xml_state = 4;
                    }
                } else if (MEM8(v0) == '/') {
                    if (g8_3bcc == 60) {
                        if (STR_EQ_N(v0 + 1, TXT_UPDATE_LIST, 11) && g_update_state == 6) {
                            g_update_state = 7;
                        }
                        if (g_xml_state == 2) {
                            if (g_xml_field != 0) {
                                MEM8(g_xml_field + g_xml_field_len) = 0;
                                g_xml_field_len++;
                            }
                        } else if (g_xml_state == 4) {
                            g16_3bd6--;
                        }
                        g_xml_state = 3;
                    } else {
                        v10 = g_xml_state;
                        if (v10 != 1 && v10 == 2 && g_xml_field != 0) {
                            MEM8(g_xml_field + g_xml_field_len) = MEM8(v0);
                            g_xml_field_len++;
                        }
                    }
                } else if (MEM8(v0) == '?') {
                    if (g8_3bcc == 60) {
                        g_xml_state = 1;
                    }
                    switch ((uint16_t)g_xml_state) {
                    case 1:
                        MEM8(g16_3bce + 0x3129) = MEM8(v0);
                        g16_3bce++;
                        break;
                    case 2:
                        if (g_xml_field != 0) {
                            MEM8(g_xml_field + g_xml_field_len) = MEM8(v0);
                            g_xml_field_len++;
                        }
                        break;
                    default:
                        break;
                    }
                } else {
                    if (g8_3bcc == 60) {
                        if (g_xml_state == 2) {
                            g16_3bd6++;
                            g8_39c8 = 10;
                            g8_39c9 = 13;
                            g8_39ca = 0;
                            uart1_puts(text_buf);
                        }
                        g16_3bce = 0;
                        g_xml_state = 1;
                    }
                    switch ((uint16_t)g_xml_state) {
                    case 1:
                        MEM8(g16_3bce + 0x3129) = MEM8(v0);
                        g16_3bce++;
                        break;
                    case 2:
                        if (g_xml_field != 0) {
                            MEM8(g_xml_field + g_xml_field_len) = MEM8(v0);
                            g_xml_field_len++;
                        }
                        break;
                    default:
                        break;
                    }
                }
            }
            g8_3bcc = MEM8(v0);
            v0++;
        }
    }
}

/* 0x007b22 -- Zugangsdaten und Update-Adresse an das Modul senden */
void update_send_credentials(void)
{
    uint16_t v0;

    v0 = 0;
    v0 = strlen_(0x3b5e);
    sprintf_ram(text_buf, TXT_WRITE_PID, v0, 0x3b5e);
    uart1_puts(text_buf);
    link_send_long(0x98, v0, 0x3b5e);
    v0 = strlen_(0x3b6b);
    sprintf_ram(text_buf, TXT_WRITE_PPW, v0, 0x3b6b);
    uart1_puts(text_buf);
    link_send_long(0x99, v0, 0x3b6b);
    if (g8_3826 == 0) {
        v0 = strlen_(0x3b74);
        sprintf_ram(text_buf, TXT_WRITE_URL, v0, 0x3b74);
        uart1_puts(text_buf);
        link_send_long(0x9a, v0, 0x3b74);
    } else {
        v0 = strlen_(0x3b9b);
        sprintf_ram(text_buf, TXT_WRITE_URL, v0, 0x3b9b);
        uart1_puts(text_buf);
        link_send_long(0x9a, v0, 0x3b9b);
    }
    g_net_state = 2;
}

/* 0x007bea -- Update-Kommando (Register 0xB3) */
void update_cmd(uint8_t arg0, uint8_t arg1)
{
    reg_write(0xb3, arg0, arg1);
    g_net_state = 7;
}

/* 0x007c02 -- Versionsabfrage PIC-Firmware (Kommando 0x01, GetMCU) */
void update_query_mcu(void)
{
    reg_write(0xb3, 1, 1);
    g_net_state = 10;
    g16_3bce = 0;
    g_xml_field = 0;
    g_xml_field_len = 0;
    g_xml_state = 0;
    memset_(0x2fbc, 0, 365);
}

/* 0x007c32 -- Versionsabfrage DSP (Kommando 0x11, GetADSP) */
void update_query_dsp(void)
{
    reg_write(0xb3, 0x11, 1);
    g_net_state = 13;
    g16_3bce = 0;
    g_xml_field = 0;
    g_xml_field_len = 0;
    g_xml_state = 0;
    memset_(0x2fbc, 0, 365);
}

/* 0x007c62 -- Versionsabfrage Modul (Kommando 0x03, GetBCO) */
void update_query_module(void)
{
    reg_write(0xb3, 3, 1);
    g_net_state = 16;
    g16_3bce = 0;
    g_xml_field = 0;
    g_xml_field_len = 0;
    g_xml_state = 0;
    memset_(0x2fbc, 0, 365);
}

/* 0x007c92 */
void update_report_url(uint16_t arg0)
{
    uint16_t v0;

    v0 = 0;
    if (arg0 != 0) {
        v0 = strlen_(0x3b5e);
        link_send_long(0x98, v0, 0x3b5e);
        v0 = strlen_(0x3b6b);
        link_send_long(0x99, v0, 0x3b6b);
        v0 = strlen_(arg0);
        link_send_long(0x9d, v0, arg0);
        g_net_state = 19;
    }
}
