/* regs.h -- Register, Kommandos, Seiten und Anschluesse. Beschreibung: docs/register.md, docs/hardware.md. */
#ifndef DSD501_REGS_H
#define DSD501_REGS_H

/* Register des CX870-Moduls (reg_write usw.) */
#define REG_STATUS                   0x11
#define REG_VERSION                  0x25
#define REG_NET                      0x32
#define REG_IP                       0x38
#define REG_NETMASK                  0x39
#define REG_GATEWAY                  0x3a
#define REG_REMOTE_COMMAND           0x40
#define REG_CNE                      0x45
#define REG_DRC_UPDATE               0x46
#define REG_DRC                      0x48
#define REG_DRC_LINES                0x49
#define REG_DEVICE_NAME              0x58
#define REG_SSID                     0x5e
#define REG_WPA_PASSPHRASE           0x66
#define REG_WIFI_ONOFF               0x6b
#define REG_WPS                      0x6c
#define REG_NTP                      0xce
#define REG_POWER                    0xe1
#define REG_ENABLE                   0xe2
#define REG_ACK                      0xe3
#define REG_SYS_COMMAND              0xf0
#define REG_CTL_REPLY                0xf1
#define REG_JB_DSP_CONTROL           0xf6

/* DRC-Kommandos (Register REG_DRC) */
#define DRC_NEXT                     0xb0
#define DRC_PREV                     0xb1
#define DRC_STOP                     0xb2
#define DRC_PLAYPAUSE                0xb3
#define DRC_PAUSE                    0xde
#define DRC_PLAY                     0xdf
#define DRC_RELEASE                  0xe1
#define DRC_ENABLE                   0xe2

/* Seiten der Anzeige (g_ui_page) */
#define PAGE_HOME                    0x00
#define PAGE_MENU                    0x01
#define PAGE_NETWORK                 0x02
#define PAGE_MAX_VOLUME              0x03
#define PAGE_WPS                     0x04
#define PAGE_CLOCK                   0x05
#define PAGE_CLOCK_1                 0x06
#define PAGE_CLOCK_2                 0x07
#define PAGE_CLOCK_3                 0x08
#define PAGE_CLOCK_4                 0x09
#define PAGE_TIME                    0x0a
#define PAGE_NETLINK                 0x0b
#define PAGE_WPS_BUTTON              0x0c
#define PAGE_FACTORY_RESET           0x0d
#define PAGE_LANGUAGE                0x0e
#define PAGE_FW_UPDATE               0x0f
#define PAGE_STANDBY                 0x10
#define PAGE_UPDATE_INFO             0x11
#define PAGE_UPDATE_RUN              0x12
#define PAGE_FACTORY_RESET_CONFIRM   0x13
#define PAGE_VERSION                 0x14
#define PAGE_DPMS                    0x16
#define PAGE_DEVELOP                 0x17
#define PAGE_PROTECTION              0x19
#define PAGE_AUTO_STANDBY            0x24
#define PAGE_NETWORK_CONTROL         0x25
#define PAGE_WIFI_SHARING            0x27
#define PAGE_MESSAGE                 0x28
#define PAGE_AUDYSSEY_TEST           0x50

/* Quellen (g_source); 0..4 7 8 siehe source.c */
#define SRC_IPOD                     0x00
#define SRC_AUX                      0x05
#define SRC_AIRPLAY                  0x06

/* Tastencodes der Fernbedienung */
#define IR_POWER                     0x403
#define IR_VOLUME_UP                 0x404
#define IR_VOLUME_DOWN               0x405
#define IR_MUTE                      0x406
#define IR_PLAYPAUSE                 0x40a
#define IR_NEXT                      0x40c
#define IR_PREV                      0x40d
#define IR_SOURCE                    0x430
#define IR_LIGHT                     0x441

/* Verstaerker (8-Bit-I2C-Adressen) */
#define AMP1 0x60
#define AMP2 0x62

/* Ausgaenge fuer PIN_HIGH/PIN_LOW */
#define AMP_ENABLE                   LATB, 7
#define AMP_RESET                    PORTC, 14
#define DSP_CS                       LATF, 3
#define DSP_RESET                    LATD, 9
#define EXTFLASH_CS                  LATF, 2
#define MODULE_CS                    LATD, 4
#define MODULE_RESET                 LATF, 0
#define OLED_POWER                   LATG, 9
#define OLED_RESET                   LATG, 8
#define RAIL_B11                     LATB, 11
#define RAIL_B13                     LATB, 13
#define RAIL_E0                      LATE, 0
#define RAIL_E2                      LATE, 2
#define RAIL_E4                      LATE, 4
#define RAIL_F1                      LATF, 1
#define USB_TO_HOST                  LATE, 6

#endif
