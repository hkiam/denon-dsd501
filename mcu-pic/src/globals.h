/* globals.h -- Variablen an ihren Originaladressen.  gN_xxxx: Bedeutung noch nicht belegt.
 * Umbenennen mit tools/rename.py. */
#ifndef DSD501_GLOBALS_H
#define DSD501_GLOBALS_H
#include <stdint.h>

/* 16- und 32-Bit-Variablen sind Symbole mit fester Adresse. Der Compiler liest sie dadurch wie im Original mit einem
 * Befehl (mov 0x3cd2,w0) statt ueber einen Zeiger; das haelt Takte und Codegroesse auf Originalniveau.
 * RAM_AT nennt die Adresse; tools/gen_addr.py erzeugt daraus globals_addr.s. */
#define RAM_AT(a) __attribute__((far))

#define g8_0930                    (*(volatile uint8_t *)0x0930u)
#define g8_0931                    (*(volatile uint8_t *)0x0931u)
#define g8_0932                    (*(volatile uint8_t *)0x0932u)
#define g8_0933                    (*(volatile uint8_t *)0x0933u)
extern volatile uint16_t g_net_link_a             RAM_AT(0x0936);   /* Netzwerkverbindung (Weg A) steht */
extern volatile uint16_t g_net_link_b             RAM_AT(0x0938);   /* Netzwerkverbindung (Weg B) steht */
#define g8_093a                    (*(volatile uint8_t *)0x093au)
#define g8_093b                    (*(volatile uint8_t *)0x093bu)
extern volatile int16_t  g_start_progress         RAM_AT(0x093c);   /* Startanzeige: Sekunden */
extern volatile uint16_t g_xml_bitrate_start      RAM_AT(0x094c);   /* Statusseite: Beginn des Bitratenfelds */
extern volatile uint16_t g_xml_bitrate_end        RAM_AT(0x094e);   /* Statusseite: Ende des Bitratenfelds */
extern volatile uint16_t g_xml_text_start         RAM_AT(0x0954);   /* Statusseite: Beginn des Textfelds */
extern volatile uint16_t g_xml_text_end           RAM_AT(0x0956);   /* Statusseite: Ende des Textfelds */
extern volatile uint16_t g_xml_buffer_start       RAM_AT(0x0958);   /* Statusseite: Beginn des Pufferstands */
extern volatile uint16_t g_xml_buffer_end         RAM_AT(0x095a);   /* Statusseite: Ende des Pufferstands */
#define g_cne_step                 (*(volatile int8_t *)0x0960u)   /* Fortschritt beim Laden der CnE-Einstellungen */
#define sys_cmd                    0x0961   /* Feld: Kommandopuffer fuer Register 0xF0 */
#define g_sys_cmd0                 (*(volatile uint8_t *)0x0961u)   /* Kommandopuffer Register 0xF0 */
#define g_sys_cmd1                 (*(volatile uint8_t *)0x0962u)   /* Kommandopuffer Register 0xF0 */
#define g_sys_cmd2                 (*(volatile uint8_t *)0x0963u)   /* Kommandopuffer Register 0xF0 */
#define g_sys_cmd3                 (*(volatile uint8_t *)0x0964u)   /* Kommandopuffer Register 0xF0 */
#define g8_0965                    (*(volatile uint8_t *)0x0965u)
#define g8_0966                    (*(volatile uint8_t *)0x0966u)
#define g8_0967                    (*(volatile uint8_t *)0x0967u)
#define g8_0968                    (*(volatile uint8_t *)0x0968u)
#define g8_0969                    (*(volatile uint8_t *)0x0969u)
#define g_auto_adjust              (*(volatile uint8_t *)0x0a65u)   /* cneDeron/AutoAdjust (Uhr stellen) */
#define g_time_zone                (*(volatile uint8_t *)0x0a66u)   /* cneDeron/TimeZone */
#define g_summer_time              (*(volatile uint8_t *)0x0a67u)   /* cneDeron/SummerTime */
#define g8_0a68                    (*(volatile uint8_t *)0x0a68u)
#define g8_0a69                    (*(volatile uint8_t *)0x0a69u)
#define g8_0a6a                    (*(volatile uint8_t *)0x0a6au)
#define g8_0a6b                    (*(volatile uint8_t *)0x0a6bu)
extern volatile uint16_t g16_0a6c                 RAM_AT(0x0a6c);
#define g8_0a6e                    (*(volatile uint8_t *)0x0a6eu)
extern volatile uint16_t g16_0a70                 RAM_AT(0x0a70);
extern volatile uint16_t g16_0a72                 RAM_AT(0x0a72);
#define g8_0a74                    (*(volatile uint8_t *)0x0a74u)
#define g8_0a75                    (*(volatile uint8_t *)0x0a75u)
extern volatile uint16_t g16_0a76                 RAM_AT(0x0a76);
#define g_buffering                    (*(volatile uint8_t *)0x0a78u)   /* Netzwerkpuffer wird gefuellt */
#define g8_0a79                    (*(volatile uint8_t *)0x0a79u)
#define g8_0a7a                    (*(volatile uint8_t *)0x0a7au)
extern volatile uint16_t g16_0c7c                 RAM_AT(0x0c7c);
extern volatile uint16_t g16_0c7e                 RAM_AT(0x0c7e);
extern volatile uint16_t g16_0c80                 RAM_AT(0x0c80);
extern volatile uint16_t g16_0c82                 RAM_AT(0x0c82);
extern volatile uint16_t g16_0c84                 RAM_AT(0x0c84);
extern volatile uint16_t g16_0c86                 RAM_AT(0x0c86);
extern volatile uint16_t g16_0c88                 RAM_AT(0x0c88);
extern volatile uint16_t g16_0c8a                 RAM_AT(0x0c8a);
extern volatile uint16_t g16_0c8c                 RAM_AT(0x0c8c);
extern volatile uint16_t g16_0c8e                 RAM_AT(0x0c8e);
extern volatile uint16_t g16_0c90                 RAM_AT(0x0c90);
extern volatile uint16_t g16_0c92                 RAM_AT(0x0c92);
extern volatile uint16_t g16_0c94                 RAM_AT(0x0c94);
extern volatile uint16_t g16_0c96                 RAM_AT(0x0c96);
extern volatile uint16_t g16_0c98                 RAM_AT(0x0c98);
extern volatile uint16_t g16_0c9a                 RAM_AT(0x0c9a);
extern volatile uint16_t g16_0c9c                 RAM_AT(0x0c9c);
extern volatile uint16_t g16_0c9e                 RAM_AT(0x0c9e);
extern volatile uint16_t g16_0ca0                 RAM_AT(0x0ca0);
extern volatile uint16_t g16_0ca2                 RAM_AT(0x0ca2);
extern volatile uint16_t g16_0ca4                 RAM_AT(0x0ca4);
extern volatile uint16_t g16_0ca6                 RAM_AT(0x0ca6);
extern volatile uint16_t g16_0ca8                 RAM_AT(0x0ca8);
extern volatile uint16_t g16_0caa                 RAM_AT(0x0caa);
extern volatile uint16_t g16_0cac                 RAM_AT(0x0cac);
extern volatile uint16_t g16_0cae                 RAM_AT(0x0cae);
extern volatile uint16_t g16_0cb0                 RAM_AT(0x0cb0);
extern volatile uint16_t g16_0cb2                 RAM_AT(0x0cb2);
extern volatile uint16_t g16_0cb4                 RAM_AT(0x0cb4);
extern volatile uint16_t g16_0cb6                 RAM_AT(0x0cb6);
extern volatile uint16_t g16_0cb8                 RAM_AT(0x0cb8);
extern volatile uint16_t g16_0cba                 RAM_AT(0x0cba);
extern volatile uint16_t g16_0cbc                 RAM_AT(0x0cbc);
extern volatile uint16_t g16_0cbe                 RAM_AT(0x0cbe);
extern volatile uint16_t g16_0cc0                 RAM_AT(0x0cc0);
extern volatile uint16_t g16_0cc2                 RAM_AT(0x0cc2);
extern volatile uint16_t g16_0cc4                 RAM_AT(0x0cc4);
extern volatile uint16_t g16_0cc6                 RAM_AT(0x0cc6);
extern volatile uint16_t g16_0cc8                 RAM_AT(0x0cc8);
extern volatile uint16_t g16_0cca                 RAM_AT(0x0cca);
extern volatile uint16_t g16_0ccc                 RAM_AT(0x0ccc);
extern volatile uint16_t g16_0cce                 RAM_AT(0x0cce);
extern volatile uint16_t g16_0cd0                 RAM_AT(0x0cd0);
extern volatile uint16_t g16_0cd2                 RAM_AT(0x0cd2);
extern volatile uint16_t g16_0cd4                 RAM_AT(0x0cd4);
extern volatile uint16_t g16_0cd6                 RAM_AT(0x0cd6);
extern volatile uint16_t g16_0cd8                 RAM_AT(0x0cd8);
extern volatile uint16_t g16_0cda                 RAM_AT(0x0cda);
extern volatile uint16_t g16_0cdc                 RAM_AT(0x0cdc);
extern volatile uint16_t g16_0cde                 RAM_AT(0x0cde);
extern volatile uint16_t g16_0ce0                 RAM_AT(0x0ce0);
extern volatile uint16_t g16_0ce2                 RAM_AT(0x0ce2);
extern volatile uint16_t g16_0ce4                 RAM_AT(0x0ce4);
extern volatile uint16_t g16_0ce6                 RAM_AT(0x0ce6);
extern volatile uint16_t g16_0ce8                 RAM_AT(0x0ce8);
extern volatile uint16_t g16_0cea                 RAM_AT(0x0cea);
extern volatile uint16_t g16_0cec                 RAM_AT(0x0cec);
extern volatile uint16_t g16_0cee                 RAM_AT(0x0cee);
extern volatile uint16_t g16_0cf0                 RAM_AT(0x0cf0);
extern volatile uint16_t g16_0cf2                 RAM_AT(0x0cf2);
extern volatile uint16_t g16_0cf4                 RAM_AT(0x0cf4);
extern volatile uint16_t g16_0cf6                 RAM_AT(0x0cf6);
extern volatile uint16_t g16_0cf8                 RAM_AT(0x0cf8);
extern volatile uint16_t g16_0cfa                 RAM_AT(0x0cfa);
extern volatile uint16_t g16_0cfc                 RAM_AT(0x0cfc);
extern volatile uint16_t g16_0cfe                 RAM_AT(0x0cfe);
extern volatile uint16_t g16_0d00                 RAM_AT(0x0d00);
extern volatile uint16_t g16_0d02                 RAM_AT(0x0d02);
extern volatile uint16_t g16_0d04                 RAM_AT(0x0d04);
extern volatile uint16_t g16_0d06                 RAM_AT(0x0d06);
extern volatile uint16_t g16_0d08                 RAM_AT(0x0d08);
extern volatile uint16_t g16_0d0a                 RAM_AT(0x0d0a);
extern volatile uint16_t g16_0d0c                 RAM_AT(0x0d0c);
extern volatile uint16_t g16_0d0e                 RAM_AT(0x0d0e);
extern volatile uint16_t g16_0d10                 RAM_AT(0x0d10);
extern volatile uint16_t g16_0d12                 RAM_AT(0x0d12);
extern volatile uint16_t g16_0d14                 RAM_AT(0x0d14);
extern volatile uint16_t g16_0d16                 RAM_AT(0x0d16);
extern volatile uint16_t g16_0d18                 RAM_AT(0x0d18);
extern volatile uint16_t g16_0d1a                 RAM_AT(0x0d1a);
extern volatile uint16_t g16_0d1c                 RAM_AT(0x0d1c);
extern volatile uint16_t g16_0d1e                 RAM_AT(0x0d1e);
extern volatile uint16_t g16_0d20                 RAM_AT(0x0d20);
extern volatile uint16_t g16_0d22                 RAM_AT(0x0d22);
extern volatile uint16_t g16_0d24                 RAM_AT(0x0d24);
extern volatile uint16_t g16_0d26                 RAM_AT(0x0d26);
extern volatile uint16_t g16_0d28                 RAM_AT(0x0d28);
extern volatile uint16_t g16_0d2a                 RAM_AT(0x0d2a);
extern volatile uint16_t g16_0d2c                 RAM_AT(0x0d2c);
extern volatile uint16_t g16_0d2e                 RAM_AT(0x0d2e);
extern volatile uint16_t g16_0d30                 RAM_AT(0x0d30);
extern volatile uint16_t g16_0d32                 RAM_AT(0x0d32);
extern volatile uint16_t g16_0d34                 RAM_AT(0x0d34);
extern volatile uint16_t g16_0d36                 RAM_AT(0x0d36);
extern volatile uint16_t g16_0d38                 RAM_AT(0x0d38);
extern volatile uint16_t g16_0d3a                 RAM_AT(0x0d3a);
extern volatile uint16_t g16_0d3c                 RAM_AT(0x0d3c);
extern volatile uint16_t g16_0d3e                 RAM_AT(0x0d3e);
extern volatile uint16_t g16_0d40                 RAM_AT(0x0d40);
extern volatile uint16_t g16_0d42                 RAM_AT(0x0d42);
extern volatile uint16_t g16_0d44                 RAM_AT(0x0d44);
extern volatile uint16_t g16_0d46                 RAM_AT(0x0d46);
extern volatile uint16_t g16_0d48                 RAM_AT(0x0d48);
extern volatile uint16_t g16_0d4a                 RAM_AT(0x0d4a);
extern volatile uint16_t g16_0d4c                 RAM_AT(0x0d4c);
extern volatile uint16_t g16_0d4e                 RAM_AT(0x0d4e);
extern volatile uint16_t g16_0d50                 RAM_AT(0x0d50);
extern volatile uint16_t g16_0d52                 RAM_AT(0x0d52);
extern volatile uint16_t g16_0d54                 RAM_AT(0x0d54);
extern volatile uint16_t g16_0d56                 RAM_AT(0x0d56);
extern volatile uint16_t g16_0d58                 RAM_AT(0x0d58);
extern volatile uint16_t g16_0d5a                 RAM_AT(0x0d5a);
extern volatile uint16_t g16_0d5c                 RAM_AT(0x0d5c);
extern volatile uint16_t g16_0d5e                 RAM_AT(0x0d5e);
extern volatile uint16_t g16_0d60                 RAM_AT(0x0d60);
extern volatile uint16_t g16_0d62                 RAM_AT(0x0d62);
extern volatile uint16_t g16_0d64                 RAM_AT(0x0d64);
extern volatile uint16_t g16_0d66                 RAM_AT(0x0d66);
extern volatile uint16_t g16_0d68                 RAM_AT(0x0d68);
extern volatile uint16_t g16_0d6a                 RAM_AT(0x0d6a);
extern volatile uint16_t g16_0d6c                 RAM_AT(0x0d6c);
extern volatile uint16_t g16_0d6e                 RAM_AT(0x0d6e);
extern volatile uint16_t g16_0d70                 RAM_AT(0x0d70);
extern volatile uint16_t g16_0d72                 RAM_AT(0x0d72);
extern volatile uint16_t g16_0d74                 RAM_AT(0x0d74);
extern volatile uint16_t g16_0d76                 RAM_AT(0x0d76);
extern volatile uint16_t g16_0d78                 RAM_AT(0x0d78);
extern volatile uint16_t g16_0d7a                 RAM_AT(0x0d7a);
extern volatile uint16_t g16_0d7c                 RAM_AT(0x0d7c);
extern volatile uint16_t g16_0d7e                 RAM_AT(0x0d7e);
extern volatile uint16_t g16_0d80                 RAM_AT(0x0d80);
extern volatile uint16_t g16_0d82                 RAM_AT(0x0d82);
extern volatile uint16_t g16_0d84                 RAM_AT(0x0d84);
extern volatile uint16_t g16_0d86                 RAM_AT(0x0d86);
extern volatile uint16_t g16_0d88                 RAM_AT(0x0d88);
extern volatile uint16_t g16_0d8a                 RAM_AT(0x0d8a);
extern volatile uint16_t g16_0d8c                 RAM_AT(0x0d8c);
extern volatile uint16_t g16_0d8e                 RAM_AT(0x0d8e);
extern volatile uint16_t g16_0e70                 RAM_AT(0x0e70);
extern volatile uint16_t g16_0e72                 RAM_AT(0x0e72);
extern volatile uint16_t g16_0e74                 RAM_AT(0x0e74);
extern volatile uint16_t g16_0e76                 RAM_AT(0x0e76);
extern volatile uint16_t g16_0e78                 RAM_AT(0x0e78);
extern volatile uint16_t g16_0e7a                 RAM_AT(0x0e7a);
extern volatile uint16_t g16_0e7c                 RAM_AT(0x0e7c);
extern volatile uint16_t g16_0e7e                 RAM_AT(0x0e7e);
extern volatile uint16_t g16_0e80                 RAM_AT(0x0e80);
extern volatile uint16_t g16_0e82                 RAM_AT(0x0e82);
extern volatile uint16_t g16_0e84                 RAM_AT(0x0e84);
extern volatile uint16_t g16_0e86                 RAM_AT(0x0e86);
extern volatile uint16_t g16_0e88                 RAM_AT(0x0e88);
extern volatile uint16_t g16_0e8a                 RAM_AT(0x0e8a);
extern volatile uint16_t g16_0e8c                 RAM_AT(0x0e8c);
extern volatile uint16_t g16_0e8e                 RAM_AT(0x0e8e);
extern volatile uint16_t g16_0e90                 RAM_AT(0x0e90);
extern volatile uint16_t g16_0e92                 RAM_AT(0x0e92);
extern volatile uint16_t g16_0e94                 RAM_AT(0x0e94);
extern volatile uint16_t g16_1078                 RAM_AT(0x1078);
extern volatile uint16_t g16_107a                 RAM_AT(0x107a);
extern volatile uint16_t g16_107c                 RAM_AT(0x107c);
extern volatile uint16_t g16_107e                 RAM_AT(0x107e);
extern volatile uint16_t g16_1080                 RAM_AT(0x1080);
extern volatile uint16_t g16_1082                 RAM_AT(0x1082);
extern volatile uint16_t g16_1084                 RAM_AT(0x1084);
extern volatile uint16_t g16_1086                 RAM_AT(0x1086);
extern volatile uint16_t g16_1088                 RAM_AT(0x1088);
extern volatile uint16_t g16_108a                 RAM_AT(0x108a);
extern volatile uint16_t g16_108c                 RAM_AT(0x108c);
extern volatile uint16_t g16_108e                 RAM_AT(0x108e);
extern volatile uint16_t g16_1090                 RAM_AT(0x1090);
extern volatile uint16_t g16_1092                 RAM_AT(0x1092);
extern volatile uint16_t g16_1094                 RAM_AT(0x1094);
extern volatile uint16_t g16_1096                 RAM_AT(0x1096);
extern volatile uint16_t g16_1098                 RAM_AT(0x1098);
extern volatile uint16_t g16_109a                 RAM_AT(0x109a);
extern volatile uint16_t g16_109c                 RAM_AT(0x109c);
extern volatile uint16_t g16_109e                 RAM_AT(0x109e);
extern volatile uint16_t g16_10a0                 RAM_AT(0x10a0);
extern volatile uint16_t g16_10a2                 RAM_AT(0x10a2);
extern volatile uint16_t g16_10a4                 RAM_AT(0x10a4);
extern volatile uint16_t g16_10a6                 RAM_AT(0x10a6);
extern volatile uint16_t g16_10a8                 RAM_AT(0x10a8);
extern volatile uint16_t g16_10aa                 RAM_AT(0x10aa);
extern volatile uint16_t g16_10ac                 RAM_AT(0x10ac);
extern volatile uint16_t g16_10ae                 RAM_AT(0x10ae);
extern volatile uint16_t g16_10b0                 RAM_AT(0x10b0);
extern volatile uint16_t g16_10b2                 RAM_AT(0x10b2);
extern volatile uint16_t g16_10b4                 RAM_AT(0x10b4);
extern volatile uint16_t g16_10b6                 RAM_AT(0x10b6);
extern volatile uint16_t g16_10b8                 RAM_AT(0x10b8);
extern volatile uint16_t g16_10ba                 RAM_AT(0x10ba);
extern volatile uint16_t g16_10bc                 RAM_AT(0x10bc);
extern volatile uint16_t g16_10be                 RAM_AT(0x10be);
extern volatile uint16_t g16_10c0                 RAM_AT(0x10c0);
extern volatile uint16_t g16_10c2                 RAM_AT(0x10c2);
extern volatile uint16_t g16_10c4                 RAM_AT(0x10c4);
extern volatile uint16_t g16_10c6                 RAM_AT(0x10c6);
extern volatile uint16_t g16_10c8                 RAM_AT(0x10c8);
extern volatile uint16_t g16_10ca                 RAM_AT(0x10ca);
extern volatile uint16_t g16_10cc                 RAM_AT(0x10cc);
extern volatile uint16_t g16_10ce                 RAM_AT(0x10ce);
extern volatile uint16_t g16_10d0                 RAM_AT(0x10d0);
extern volatile uint16_t g16_10d2                 RAM_AT(0x10d2);
extern volatile uint16_t g16_10d4                 RAM_AT(0x10d4);
extern volatile uint16_t g16_112a                 RAM_AT(0x112a);
extern volatile uint16_t g16_112c                 RAM_AT(0x112c);
extern volatile uint16_t g16_112e                 RAM_AT(0x112e);
extern volatile uint16_t g16_1130                 RAM_AT(0x1130);
extern volatile uint16_t g16_1132                 RAM_AT(0x1132);
extern volatile uint16_t g16_1134                 RAM_AT(0x1134);
extern volatile uint16_t g16_1136                 RAM_AT(0x1136);
extern volatile uint16_t g16_1138                 RAM_AT(0x1138);
extern volatile uint16_t g16_113a                 RAM_AT(0x113a);
extern volatile uint16_t g16_113c                 RAM_AT(0x113c);
extern volatile uint16_t g16_113e                 RAM_AT(0x113e);
extern volatile uint16_t g16_1140                 RAM_AT(0x1140);
extern volatile uint16_t g16_1142                 RAM_AT(0x1142);
extern volatile uint16_t g16_1144                 RAM_AT(0x1144);
extern volatile uint16_t g16_1146                 RAM_AT(0x1146);
extern volatile uint16_t g16_1148                 RAM_AT(0x1148);
extern volatile uint16_t g16_114a                 RAM_AT(0x114a);
extern volatile uint16_t g16_114c                 RAM_AT(0x114c);
extern volatile uint16_t g16_114e                 RAM_AT(0x114e);
extern volatile uint16_t g16_1150                 RAM_AT(0x1150);
extern volatile uint16_t g16_1152                 RAM_AT(0x1152);
extern volatile uint16_t g16_1154                 RAM_AT(0x1154);
extern volatile uint16_t g16_1156                 RAM_AT(0x1156);
extern volatile uint16_t g16_1158                 RAM_AT(0x1158);
extern volatile uint16_t g16_115a                 RAM_AT(0x115a);
extern volatile uint16_t g16_115c                 RAM_AT(0x115c);
extern volatile uint16_t g16_115e                 RAM_AT(0x115e);
extern volatile uint16_t g16_1160                 RAM_AT(0x1160);
extern volatile uint16_t g16_1162                 RAM_AT(0x1162);
extern volatile uint16_t g16_1164                 RAM_AT(0x1164);
extern volatile uint16_t g16_1166                 RAM_AT(0x1166);
extern volatile uint16_t g16_1168                 RAM_AT(0x1168);
extern volatile uint16_t g16_116a                 RAM_AT(0x116a);
extern volatile uint16_t g16_116c                 RAM_AT(0x116c);
extern volatile uint16_t g16_116e                 RAM_AT(0x116e);
extern volatile uint16_t g16_1170                 RAM_AT(0x1170);
extern volatile uint16_t g16_1172                 RAM_AT(0x1172);
extern volatile uint16_t g16_1174                 RAM_AT(0x1174);
extern volatile uint16_t g16_1176                 RAM_AT(0x1176);
extern volatile uint16_t g16_1178                 RAM_AT(0x1178);
extern volatile uint16_t g16_117a                 RAM_AT(0x117a);
extern volatile uint16_t g16_117c                 RAM_AT(0x117c);
extern volatile uint16_t g16_117e                 RAM_AT(0x117e);
extern volatile uint16_t g16_1180                 RAM_AT(0x1180);
extern volatile uint16_t g16_1182                 RAM_AT(0x1182);
extern volatile uint16_t g16_1184                 RAM_AT(0x1184);
extern volatile uint16_t g16_1186                 RAM_AT(0x1186);
extern volatile uint16_t g16_1188                 RAM_AT(0x1188);
extern volatile uint16_t g16_118a                 RAM_AT(0x118a);
extern volatile uint16_t g16_118c                 RAM_AT(0x118c);
extern volatile uint16_t g16_118e                 RAM_AT(0x118e);
extern volatile uint16_t g16_1190                 RAM_AT(0x1190);
extern volatile uint16_t g16_1192                 RAM_AT(0x1192);
extern volatile uint16_t g16_1194                 RAM_AT(0x1194);
extern volatile uint16_t g16_1196                 RAM_AT(0x1196);
extern volatile uint16_t g16_1198                 RAM_AT(0x1198);
extern volatile uint16_t g16_119a                 RAM_AT(0x119a);
extern volatile uint16_t g16_119c                 RAM_AT(0x119c);
extern volatile uint16_t g16_119e                 RAM_AT(0x119e);
extern volatile uint16_t g16_11a0                 RAM_AT(0x11a0);
extern volatile uint16_t g16_11a2                 RAM_AT(0x11a2);
extern volatile uint16_t g16_11a4                 RAM_AT(0x11a4);
extern volatile uint16_t g16_11a6                 RAM_AT(0x11a6);
extern volatile uint16_t g16_1236                 RAM_AT(0x1236);
extern volatile uint16_t g16_1238                 RAM_AT(0x1238);
extern volatile uint16_t g16_123a                 RAM_AT(0x123a);
extern volatile uint16_t g16_123c                 RAM_AT(0x123c);
extern volatile uint16_t g16_123e                 RAM_AT(0x123e);
extern volatile uint16_t g16_1240                 RAM_AT(0x1240);
extern volatile uint16_t g16_1242                 RAM_AT(0x1242);
extern volatile uint16_t g16_1244                 RAM_AT(0x1244);
extern volatile uint16_t g16_1246                 RAM_AT(0x1246);
extern volatile uint16_t g16_1248                 RAM_AT(0x1248);
extern volatile uint16_t g16_124a                 RAM_AT(0x124a);
extern volatile uint16_t g16_124c                 RAM_AT(0x124c);
extern volatile uint16_t g16_124e                 RAM_AT(0x124e);
extern volatile uint16_t g16_1250                 RAM_AT(0x1250);
extern volatile uint16_t g16_1252                 RAM_AT(0x1252);
extern volatile uint16_t g16_1254                 RAM_AT(0x1254);
extern volatile uint16_t g16_1256                 RAM_AT(0x1256);
extern volatile uint16_t g16_1258                 RAM_AT(0x1258);
extern volatile uint16_t g16_125a                 RAM_AT(0x125a);
extern volatile uint16_t g16_125c                 RAM_AT(0x125c);
extern volatile uint16_t g16_125e                 RAM_AT(0x125e);
extern volatile uint16_t g16_1260                 RAM_AT(0x1260);
extern volatile uint16_t g16_1262                 RAM_AT(0x1262);
extern volatile uint16_t g16_1264                 RAM_AT(0x1264);
extern volatile uint16_t g16_1266                 RAM_AT(0x1266);
extern volatile uint16_t g16_1268                 RAM_AT(0x1268);
extern volatile uint16_t g16_126a                 RAM_AT(0x126a);
extern volatile uint16_t g16_126c                 RAM_AT(0x126c);
extern volatile uint16_t g16_126e                 RAM_AT(0x126e);
extern volatile uint16_t g16_1270                 RAM_AT(0x1270);
extern volatile uint16_t g16_1272                 RAM_AT(0x1272);
extern volatile uint16_t g16_1274                 RAM_AT(0x1274);
extern volatile uint16_t g16_1276                 RAM_AT(0x1276);
extern volatile uint16_t g16_1278                 RAM_AT(0x1278);
extern volatile uint16_t g16_127a                 RAM_AT(0x127a);
extern volatile uint16_t g16_127c                 RAM_AT(0x127c);
extern volatile uint16_t g16_127e                 RAM_AT(0x127e);
extern volatile uint16_t g16_1280                 RAM_AT(0x1280);
extern volatile uint16_t g16_1282                 RAM_AT(0x1282);
extern volatile uint16_t g16_1284                 RAM_AT(0x1284);
extern volatile uint16_t g16_1286                 RAM_AT(0x1286);
extern volatile uint16_t g16_1288                 RAM_AT(0x1288);
extern volatile uint16_t g16_128a                 RAM_AT(0x128a);
extern volatile uint16_t g16_128c                 RAM_AT(0x128c);
extern volatile uint16_t g16_128e                 RAM_AT(0x128e);
extern volatile uint16_t g16_1290                 RAM_AT(0x1290);
extern volatile uint16_t g16_1292                 RAM_AT(0x1292);
extern volatile uint16_t g16_1294                 RAM_AT(0x1294);
extern volatile uint16_t g16_1296                 RAM_AT(0x1296);
extern volatile uint16_t g16_1298                 RAM_AT(0x1298);
extern volatile uint16_t g16_129a                 RAM_AT(0x129a);
extern volatile uint16_t g16_129c                 RAM_AT(0x129c);
extern volatile uint16_t g16_129e                 RAM_AT(0x129e);
extern volatile uint16_t g16_12a0                 RAM_AT(0x12a0);
extern volatile uint16_t g16_12a2                 RAM_AT(0x12a2);
extern volatile uint16_t g16_12a4                 RAM_AT(0x12a4);
extern volatile uint16_t g16_12a6                 RAM_AT(0x12a6);
extern volatile uint16_t g16_12a8                 RAM_AT(0x12a8);
extern volatile uint16_t g16_12aa                 RAM_AT(0x12aa);
extern volatile uint16_t g16_12ac                 RAM_AT(0x12ac);
extern volatile uint16_t g16_12ae                 RAM_AT(0x12ae);
extern volatile uint16_t g16_12b0                 RAM_AT(0x12b0);
extern volatile uint16_t g16_12b2                 RAM_AT(0x12b2);
extern volatile uint16_t g16_12b4                 RAM_AT(0x12b4);
extern volatile uint16_t g16_12b6                 RAM_AT(0x12b6);
extern volatile uint16_t g16_12b8                 RAM_AT(0x12b8);
extern volatile uint16_t g16_12ba                 RAM_AT(0x12ba);
extern volatile uint16_t g16_12bc                 RAM_AT(0x12bc);
extern volatile uint16_t g16_12be                 RAM_AT(0x12be);
extern volatile uint16_t g16_12c0                 RAM_AT(0x12c0);
extern volatile uint16_t g16_12c2                 RAM_AT(0x12c2);
extern volatile uint16_t g16_12c4                 RAM_AT(0x12c4);
extern volatile uint16_t g16_12c6                 RAM_AT(0x12c6);
extern volatile uint16_t g16_12c8                 RAM_AT(0x12c8);
extern volatile uint16_t g16_12ca                 RAM_AT(0x12ca);
extern volatile uint16_t g16_12cc                 RAM_AT(0x12cc);
extern volatile uint16_t g16_12ce                 RAM_AT(0x12ce);
extern volatile uint16_t g16_12d0                 RAM_AT(0x12d0);
extern volatile uint16_t g16_12d2                 RAM_AT(0x12d2);
extern volatile uint16_t g16_12d4                 RAM_AT(0x12d4);
extern volatile uint16_t g16_12d6                 RAM_AT(0x12d6);
extern volatile uint16_t g16_12d8                 RAM_AT(0x12d8);
extern volatile uint16_t g16_12da                 RAM_AT(0x12da);
extern volatile uint16_t g16_12dc                 RAM_AT(0x12dc);
extern volatile uint16_t g16_12de                 RAM_AT(0x12de);
extern volatile uint16_t g16_12e0                 RAM_AT(0x12e0);
extern volatile uint16_t g16_12e2                 RAM_AT(0x12e2);
extern volatile uint16_t g16_12e4                 RAM_AT(0x12e4);
extern volatile uint16_t g16_13ae                 RAM_AT(0x13ae);
extern volatile uint16_t g16_13b0                 RAM_AT(0x13b0);
extern volatile uint16_t g16_13b2                 RAM_AT(0x13b2);
extern volatile uint16_t g16_13b4                 RAM_AT(0x13b4);
extern volatile uint16_t g16_13b6                 RAM_AT(0x13b6);
extern volatile uint16_t g16_13b8                 RAM_AT(0x13b8);
extern volatile uint16_t g16_13ba                 RAM_AT(0x13ba);
extern volatile uint16_t g16_13bc                 RAM_AT(0x13bc);
extern volatile uint16_t g16_13be                 RAM_AT(0x13be);
extern volatile uint16_t g16_13c0                 RAM_AT(0x13c0);
extern volatile uint16_t g16_13c2                 RAM_AT(0x13c2);
extern volatile uint16_t g16_13c4                 RAM_AT(0x13c4);
extern volatile uint16_t g16_13c6                 RAM_AT(0x13c6);
extern volatile uint16_t g16_13c8                 RAM_AT(0x13c8);
extern volatile uint16_t g16_13ca                 RAM_AT(0x13ca);
extern volatile uint16_t g16_13cc                 RAM_AT(0x13cc);
extern volatile uint16_t g16_13ce                 RAM_AT(0x13ce);
extern volatile uint16_t g16_13d0                 RAM_AT(0x13d0);
extern volatile uint16_t g16_13d2                 RAM_AT(0x13d2);
extern volatile uint16_t g16_13d4                 RAM_AT(0x13d4);
extern volatile uint16_t g16_13d6                 RAM_AT(0x13d6);
extern volatile uint16_t g16_13d8                 RAM_AT(0x13d8);
extern volatile uint16_t g16_1488                 RAM_AT(0x1488);
extern volatile uint16_t g16_148a                 RAM_AT(0x148a);
extern volatile uint16_t g16_148c                 RAM_AT(0x148c);
extern volatile uint16_t g16_148e                 RAM_AT(0x148e);
extern volatile uint16_t g16_1490                 RAM_AT(0x1490);
extern volatile uint16_t g16_1492                 RAM_AT(0x1492);
extern volatile uint16_t g16_1494                 RAM_AT(0x1494);
extern volatile uint16_t g16_1496                 RAM_AT(0x1496);
extern volatile uint16_t g16_1498                 RAM_AT(0x1498);
extern volatile uint16_t g16_149a                 RAM_AT(0x149a);
extern volatile uint16_t g16_149c                 RAM_AT(0x149c);
extern volatile uint16_t g16_149e                 RAM_AT(0x149e);
extern volatile uint16_t g16_14a0                 RAM_AT(0x14a0);
extern volatile uint16_t g16_14a2                 RAM_AT(0x14a2);
extern volatile uint16_t g16_14a4                 RAM_AT(0x14a4);
extern volatile uint16_t g16_14a6                 RAM_AT(0x14a6);
extern volatile uint16_t g16_14a8                 RAM_AT(0x14a8);
extern volatile uint16_t g16_14aa                 RAM_AT(0x14aa);
extern volatile uint16_t g16_14ac                 RAM_AT(0x14ac);
extern volatile uint16_t g16_14ae                 RAM_AT(0x14ae);
extern volatile uint16_t g16_14b0                 RAM_AT(0x14b0);
extern volatile uint16_t g16_14b2                 RAM_AT(0x14b2);
extern volatile uint16_t g16_14b4                 RAM_AT(0x14b4);
extern volatile uint16_t g16_14b6                 RAM_AT(0x14b6);
extern volatile uint16_t g16_14b8                 RAM_AT(0x14b8);
extern volatile uint16_t g16_14ba                 RAM_AT(0x14ba);
extern volatile uint16_t g16_14bc                 RAM_AT(0x14bc);
extern volatile uint16_t g16_14be                 RAM_AT(0x14be);
extern volatile uint16_t g16_14c0                 RAM_AT(0x14c0);
extern volatile uint16_t g16_14c2                 RAM_AT(0x14c2);
extern volatile uint16_t g16_14c4                 RAM_AT(0x14c4);
extern volatile uint16_t g16_14c6                 RAM_AT(0x14c6);
extern volatile uint16_t g16_14c8                 RAM_AT(0x14c8);
extern volatile uint16_t g16_14ca                 RAM_AT(0x14ca);
extern volatile uint16_t g16_14cc                 RAM_AT(0x14cc);
extern volatile uint16_t g16_14ce                 RAM_AT(0x14ce);
extern volatile uint16_t g16_14d0                 RAM_AT(0x14d0);
extern volatile uint16_t g16_14d2                 RAM_AT(0x14d2);
extern volatile uint16_t g16_14d4                 RAM_AT(0x14d4);
extern volatile uint16_t g16_14d6                 RAM_AT(0x14d6);
extern volatile uint16_t g16_14d8                 RAM_AT(0x14d8);
extern volatile uint16_t g16_14da                 RAM_AT(0x14da);
extern volatile uint16_t g16_14dc                 RAM_AT(0x14dc);
extern volatile uint16_t g16_14de                 RAM_AT(0x14de);
extern volatile uint16_t g16_14e0                 RAM_AT(0x14e0);
extern volatile uint16_t g16_14e2                 RAM_AT(0x14e2);
extern volatile uint16_t g16_14e4                 RAM_AT(0x14e4);
extern volatile uint16_t g16_14e6                 RAM_AT(0x14e6);
extern volatile uint16_t g16_14e8                 RAM_AT(0x14e8);
extern volatile uint16_t g16_14ea                 RAM_AT(0x14ea);
extern volatile uint16_t g16_14ec                 RAM_AT(0x14ec);
extern volatile uint16_t g16_14ee                 RAM_AT(0x14ee);
extern volatile uint16_t g16_14f0                 RAM_AT(0x14f0);
extern volatile uint16_t g16_14f2                 RAM_AT(0x14f2);
extern volatile uint16_t g16_14f4                 RAM_AT(0x14f4);
extern volatile uint16_t g16_14f6                 RAM_AT(0x14f6);
extern volatile uint16_t g16_14f8                 RAM_AT(0x14f8);
extern volatile uint16_t g16_14fa                 RAM_AT(0x14fa);
extern volatile uint16_t g16_14fc                 RAM_AT(0x14fc);
extern volatile uint16_t g16_14fe                 RAM_AT(0x14fe);
extern volatile uint16_t g16_1500                 RAM_AT(0x1500);
extern volatile uint16_t g16_1502                 RAM_AT(0x1502);
extern volatile uint16_t g16_1504                 RAM_AT(0x1504);
extern volatile uint16_t g16_1506                 RAM_AT(0x1506);
extern volatile uint16_t g16_1508                 RAM_AT(0x1508);
extern volatile uint16_t g16_150a                 RAM_AT(0x150a);
extern volatile uint16_t g16_150c                 RAM_AT(0x150c);
extern volatile uint16_t g16_150e                 RAM_AT(0x150e);
extern volatile uint16_t g16_1510                 RAM_AT(0x1510);
extern volatile uint16_t g16_1512                 RAM_AT(0x1512);
extern volatile uint16_t g16_1514                 RAM_AT(0x1514);
extern volatile uint16_t g16_1516                 RAM_AT(0x1516);
extern volatile uint16_t g16_1518                 RAM_AT(0x1518);
extern volatile uint16_t g16_151a                 RAM_AT(0x151a);
extern volatile uint16_t g16_151c                 RAM_AT(0x151c);
extern volatile uint16_t g16_151e                 RAM_AT(0x151e);
extern volatile uint16_t g16_1520                 RAM_AT(0x1520);
extern volatile uint16_t g16_1522                 RAM_AT(0x1522);
extern volatile uint16_t g16_1524                 RAM_AT(0x1524);
extern volatile uint16_t g16_1526                 RAM_AT(0x1526);
extern volatile uint16_t g16_1528                 RAM_AT(0x1528);
extern volatile uint16_t g16_152a                 RAM_AT(0x152a);
extern volatile uint16_t g16_152c                 RAM_AT(0x152c);
extern volatile uint16_t g16_152e                 RAM_AT(0x152e);
extern volatile uint16_t g16_1530                 RAM_AT(0x1530);
extern volatile uint16_t g16_1532                 RAM_AT(0x1532);
extern volatile uint16_t g16_1534                 RAM_AT(0x1534);
extern volatile uint16_t g16_1536                 RAM_AT(0x1536);
extern volatile uint16_t g16_1538                 RAM_AT(0x1538);
extern volatile uint16_t g16_153a                 RAM_AT(0x153a);
extern volatile uint16_t g16_153c                 RAM_AT(0x153c);
extern volatile uint16_t g16_153e                 RAM_AT(0x153e);
extern volatile uint16_t g16_1540                 RAM_AT(0x1540);
extern volatile uint16_t g16_1542                 RAM_AT(0x1542);
extern volatile uint16_t g16_1544                 RAM_AT(0x1544);
extern volatile uint16_t g16_1546                 RAM_AT(0x1546);
extern volatile uint16_t g16_1548                 RAM_AT(0x1548);
extern volatile uint16_t g16_154a                 RAM_AT(0x154a);
extern volatile uint16_t g16_154c                 RAM_AT(0x154c);
extern volatile uint16_t g16_154e                 RAM_AT(0x154e);
extern volatile uint16_t g16_1550                 RAM_AT(0x1550);
extern volatile uint16_t g16_1552                 RAM_AT(0x1552);
extern volatile uint16_t g16_1554                 RAM_AT(0x1554);
extern volatile uint16_t g16_1556                 RAM_AT(0x1556);
extern volatile uint16_t g16_1558                 RAM_AT(0x1558);
extern volatile uint16_t g16_155a                 RAM_AT(0x155a);
extern volatile uint16_t g16_155c                 RAM_AT(0x155c);
extern volatile uint16_t g16_155e                 RAM_AT(0x155e);
extern volatile uint16_t g16_1560                 RAM_AT(0x1560);
extern volatile uint16_t g16_1562                 RAM_AT(0x1562);
extern volatile uint16_t g16_1564                 RAM_AT(0x1564);
extern volatile uint16_t g16_1566                 RAM_AT(0x1566);
extern volatile uint16_t g16_1568                 RAM_AT(0x1568);
extern volatile uint16_t g16_156a                 RAM_AT(0x156a);
extern volatile uint16_t g16_156c                 RAM_AT(0x156c);
extern volatile uint16_t g16_156e                 RAM_AT(0x156e);
extern volatile uint16_t g16_1570                 RAM_AT(0x1570);
extern volatile uint16_t g16_1572                 RAM_AT(0x1572);
extern volatile uint16_t g16_1574                 RAM_AT(0x1574);
extern volatile uint16_t g16_1576                 RAM_AT(0x1576);
extern volatile uint16_t g16_1578                 RAM_AT(0x1578);
extern volatile uint16_t g16_157a                 RAM_AT(0x157a);
extern volatile uint16_t g16_157c                 RAM_AT(0x157c);
extern volatile uint16_t g16_157e                 RAM_AT(0x157e);
extern volatile uint16_t g16_1580                 RAM_AT(0x1580);
extern volatile uint16_t g16_1582                 RAM_AT(0x1582);
extern volatile uint16_t g16_1584                 RAM_AT(0x1584);
extern volatile uint16_t g16_1586                 RAM_AT(0x1586);
extern volatile uint16_t g16_1588                 RAM_AT(0x1588);
extern volatile uint16_t g16_158a                 RAM_AT(0x158a);
extern volatile uint16_t g16_158c                 RAM_AT(0x158c);
extern volatile uint16_t g16_158e                 RAM_AT(0x158e);
extern volatile uint16_t g16_1590                 RAM_AT(0x1590);
extern volatile uint16_t g16_1592                 RAM_AT(0x1592);
extern volatile uint16_t g16_1594                 RAM_AT(0x1594);
extern volatile uint16_t g16_1596                 RAM_AT(0x1596);
extern volatile uint16_t g16_1598                 RAM_AT(0x1598);
extern volatile uint16_t g16_159a                 RAM_AT(0x159a);
extern volatile uint16_t g16_159c                 RAM_AT(0x159c);
extern volatile uint16_t g16_159e                 RAM_AT(0x159e);
extern volatile uint16_t g16_15a0                 RAM_AT(0x15a0);
extern volatile uint16_t g16_15a2                 RAM_AT(0x15a2);
extern volatile uint16_t g16_15a4                 RAM_AT(0x15a4);
extern volatile uint16_t g16_15a6                 RAM_AT(0x15a6);
extern volatile uint16_t g16_15a8                 RAM_AT(0x15a8);
extern volatile uint16_t g16_15aa                 RAM_AT(0x15aa);
extern volatile uint16_t g16_15ac                 RAM_AT(0x15ac);
extern volatile uint16_t g16_15ae                 RAM_AT(0x15ae);
extern volatile uint16_t g16_15b0                 RAM_AT(0x15b0);
extern volatile uint16_t g16_15b2                 RAM_AT(0x15b2);
extern volatile uint16_t g16_15b4                 RAM_AT(0x15b4);
extern volatile uint16_t g16_15b6                 RAM_AT(0x15b6);
extern volatile uint16_t g16_15b8                 RAM_AT(0x15b8);
extern volatile uint16_t g16_15ba                 RAM_AT(0x15ba);
extern volatile uint16_t g16_15bc                 RAM_AT(0x15bc);
extern volatile uint16_t g16_15be                 RAM_AT(0x15be);
extern volatile uint16_t g16_15c0                 RAM_AT(0x15c0);
extern volatile uint16_t g16_15c2                 RAM_AT(0x15c2);
extern volatile uint16_t g16_15c4                 RAM_AT(0x15c4);
extern volatile uint16_t g16_15c6                 RAM_AT(0x15c6);
extern volatile uint16_t g16_15c8                 RAM_AT(0x15c8);
extern volatile uint16_t g16_15ca                 RAM_AT(0x15ca);
extern volatile uint16_t g16_15cc                 RAM_AT(0x15cc);
extern volatile uint16_t g16_15ce                 RAM_AT(0x15ce);
extern volatile uint16_t g16_15d0                 RAM_AT(0x15d0);
extern volatile uint16_t g16_15d2                 RAM_AT(0x15d2);
extern volatile uint16_t g16_15d4                 RAM_AT(0x15d4);
extern volatile uint16_t g16_15d6                 RAM_AT(0x15d6);
extern volatile uint16_t g16_15d8                 RAM_AT(0x15d8);
extern volatile uint16_t g16_15da                 RAM_AT(0x15da);
extern volatile uint16_t g16_15dc                 RAM_AT(0x15dc);
extern volatile uint16_t g16_15de                 RAM_AT(0x15de);
extern volatile uint16_t g16_15e0                 RAM_AT(0x15e0);
extern volatile uint16_t g16_15e2                 RAM_AT(0x15e2);
extern volatile uint16_t g16_15e4                 RAM_AT(0x15e4);
extern volatile uint16_t g16_15e6                 RAM_AT(0x15e6);
extern volatile uint16_t g16_15e8                 RAM_AT(0x15e8);
extern volatile uint16_t g16_15ea                 RAM_AT(0x15ea);
extern volatile uint16_t g16_15ec                 RAM_AT(0x15ec);
extern volatile uint16_t g16_15ee                 RAM_AT(0x15ee);
extern volatile uint16_t g16_15f0                 RAM_AT(0x15f0);
extern volatile uint16_t g16_15f2                 RAM_AT(0x15f2);
extern volatile uint16_t g16_15f4                 RAM_AT(0x15f4);
extern volatile uint16_t g16_15f6                 RAM_AT(0x15f6);
extern volatile uint16_t g16_15f8                 RAM_AT(0x15f8);
extern volatile uint16_t g16_15fa                 RAM_AT(0x15fa);
extern volatile uint16_t g16_15fc                 RAM_AT(0x15fc);
extern volatile uint16_t g16_15fe                 RAM_AT(0x15fe);
extern volatile uint16_t g16_1600                 RAM_AT(0x1600);
extern volatile uint16_t g16_1602                 RAM_AT(0x1602);
extern volatile uint16_t g16_1604                 RAM_AT(0x1604);
extern volatile uint16_t g16_1606                 RAM_AT(0x1606);
extern volatile uint16_t g16_1608                 RAM_AT(0x1608);
extern volatile uint16_t g16_160a                 RAM_AT(0x160a);
extern volatile uint16_t g16_160c                 RAM_AT(0x160c);
extern volatile uint16_t g16_160e                 RAM_AT(0x160e);
extern volatile uint16_t g16_1610                 RAM_AT(0x1610);
extern volatile uint16_t g16_1612                 RAM_AT(0x1612);
extern volatile uint16_t g16_1614                 RAM_AT(0x1614);
extern volatile uint16_t g16_1616                 RAM_AT(0x1616);
extern volatile uint16_t g16_1618                 RAM_AT(0x1618);
extern volatile uint16_t g16_161a                 RAM_AT(0x161a);
extern volatile uint16_t g16_161c                 RAM_AT(0x161c);
extern volatile uint16_t g16_161e                 RAM_AT(0x161e);
extern volatile uint16_t g16_1620                 RAM_AT(0x1620);
extern volatile uint16_t g16_1622                 RAM_AT(0x1622);
extern volatile uint16_t g16_1624                 RAM_AT(0x1624);
extern volatile uint16_t g16_1626                 RAM_AT(0x1626);
extern volatile uint16_t g16_1628                 RAM_AT(0x1628);
extern volatile uint16_t g16_162a                 RAM_AT(0x162a);
extern volatile uint16_t g16_162c                 RAM_AT(0x162c);
extern volatile uint16_t g16_162e                 RAM_AT(0x162e);
extern volatile uint16_t g16_1630                 RAM_AT(0x1630);
extern volatile uint16_t g16_1632                 RAM_AT(0x1632);
extern volatile uint16_t g16_1634                 RAM_AT(0x1634);
extern volatile uint16_t g16_1636                 RAM_AT(0x1636);
extern volatile uint16_t g16_1638                 RAM_AT(0x1638);
extern volatile uint16_t g16_163a                 RAM_AT(0x163a);
extern volatile uint16_t g16_183c                 RAM_AT(0x183c);
extern volatile uint16_t g16_183e                 RAM_AT(0x183e);
extern volatile uint16_t g16_1840                 RAM_AT(0x1840);
extern volatile uint16_t g16_1842                 RAM_AT(0x1842);
extern volatile uint16_t g16_1844                 RAM_AT(0x1844);
extern volatile uint16_t g16_1846                 RAM_AT(0x1846);
extern volatile uint16_t g16_1848                 RAM_AT(0x1848);
extern volatile uint16_t g16_184a                 RAM_AT(0x184a);
extern volatile uint16_t g16_184c                 RAM_AT(0x184c);
extern volatile uint16_t g16_184e                 RAM_AT(0x184e);
extern volatile uint16_t g16_1850                 RAM_AT(0x1850);
extern volatile uint16_t g16_1852                 RAM_AT(0x1852);
extern volatile uint16_t g16_1854                 RAM_AT(0x1854);
extern volatile uint16_t g16_1856                 RAM_AT(0x1856);
extern volatile uint16_t g16_1858                 RAM_AT(0x1858);
extern volatile uint16_t g16_185a                 RAM_AT(0x185a);
extern volatile uint16_t g16_185c                 RAM_AT(0x185c);
extern volatile uint16_t g16_185e                 RAM_AT(0x185e);
extern volatile uint16_t g16_1860                 RAM_AT(0x1860);
extern volatile uint16_t g16_1862                 RAM_AT(0x1862);
#define g8_18e8                    (*(volatile uint8_t *)0x18e8u)
#define g8_18e9                    (*(volatile uint8_t *)0x18e9u)
extern volatile uint16_t g16_18ea                 RAM_AT(0x18ea);
#define g8_18ec                    (*(volatile uint8_t *)0x18ecu)
#define g8_190b                    (*(volatile uint8_t *)0x190bu)
#define g8_193e                    (*(volatile uint8_t *)0x193eu)
#define g8_1948                    (*(volatile uint8_t *)0x1948u)
#define g8_1949                    (*(volatile uint8_t *)0x1949u)
#define g_rx_type                  (*(volatile uint8_t *)0x194au)   /* Modul-Frame: Typ (1 = kurz / 3 = Block) */
#define g_rx_reg                   (*(volatile uint8_t *)0x194bu)   /* Modul-Frame: Registernummer */
#define g_rx_v1                    (*(volatile uint8_t *)0x194cu)   /* Modul-Frame: Wert 1 bzw. Laenge low */
#define g_rx_v2                    (*(volatile uint8_t *)0x194du)   /* Modul-Frame: Wert 2 bzw. Laenge high */
#define g_rx_data0                 (*(volatile uint8_t *)0x194eu)   /* Modul-Frame: Nutzdaten */
#define rx_data                    0x194e   /* Feld: Nutzdaten des letzten Modul-Frames */
#define g_rx_data1                 (*(volatile uint8_t *)0x194fu)   /* Modul-Frame: Nutzdaten */
#define g_rx_data2                 (*(volatile uint8_t *)0x1950u)   /* Modul-Frame: Nutzdaten */
#define g_rx_data3                 (*(volatile uint8_t *)0x1951u)   /* Modul-Frame: Nutzdaten */
#define g_rx_data4                 (*(volatile uint8_t *)0x1952u)   /* Modul-Frame: Nutzdaten */
#define g_rx_data5                 (*(volatile uint8_t *)0x1953u)   /* Modul-Frame: Nutzdaten */
#define g8_1954                    (*(volatile uint8_t *)0x1954u)
#define g8_1955                    (*(volatile uint8_t *)0x1955u)
#define g8_1956                    (*(volatile uint8_t *)0x1956u)
#define g8_1957                    (*(volatile uint8_t *)0x1957u)
#define g8_1959                    (*(volatile uint8_t *)0x1959u)
#define g8_195a                    (*(volatile uint8_t *)0x195au)
#define g8_195b                    (*(volatile uint8_t *)0x195bu)
#define g8_195d                    (*(volatile uint8_t *)0x195du)
#define g8_195e                    (*(volatile uint8_t *)0x195eu)
#define g8_195f                    (*(volatile uint8_t *)0x195fu)
extern volatile uint16_t g_link_flags             RAM_AT(0x1a76);   /* Zustandsbits des Modul-Links */
extern volatile uint16_t g16_1dd0                 RAM_AT(0x1dd0);
extern volatile uint16_t g16_20ce                 RAM_AT(0x20ce);
extern volatile uint16_t g16_20d0                 RAM_AT(0x20d0);
extern volatile uint16_t g_scroll_text            RAM_AT(0x20da);   /* Adresse des Lauftexts */
#define g8_210e                    (*(volatile uint8_t *)0x210eu)
#define g_contrast                 (*(volatile uint8_t *)0x2228u)   /* cneDeron/Contrast */
#define g8_2229                    (*(volatile uint8_t *)0x2229u)
extern volatile uint16_t g_anim_timer             RAM_AT(0x22aa);   /* Zaehler: Animation der Fortschrittsanzeige */
extern volatile uint16_t g_anim_frame             RAM_AT(0x22ac);   /* Bild der Fortschrittsanimation */
#define source_names               0x22ae   /* Feld: Anzeigenamen der Quellen (0x24 Bytes je Quelle) */
#define g8_2381                    (*(volatile uint8_t *)0x2381u)
extern volatile uint16_t g16_2436                 RAM_AT(0x2436);
extern volatile uint16_t g16_2438                 RAM_AT(0x2438);
extern volatile uint16_t g16_245a                 RAM_AT(0x245a);
extern volatile uint16_t g16_245c                 RAM_AT(0x245c);
extern volatile uint16_t g16_247e                 RAM_AT(0x247e);
extern volatile uint16_t g16_2480                 RAM_AT(0x2480);
extern volatile uint16_t g16_24a2                 RAM_AT(0x24a2);
extern volatile uint16_t g16_24a4                 RAM_AT(0x24a4);
extern volatile uint16_t g16_24c6                 RAM_AT(0x24c6);
extern volatile uint16_t g16_24c8                 RAM_AT(0x24c8);
extern volatile uint16_t g16_250e                 RAM_AT(0x250e);
extern volatile uint16_t g16_2510                 RAM_AT(0x2510);
extern volatile uint16_t g16_2532                 RAM_AT(0x2532);
extern volatile uint16_t g16_2534                 RAM_AT(0x2534);
extern volatile uint16_t g16_2556                 RAM_AT(0x2556);
extern volatile uint16_t g16_2558                 RAM_AT(0x2558);
extern volatile uint16_t g16_257a                 RAM_AT(0x257a);
extern volatile uint16_t g16_257c                 RAM_AT(0x257c);
extern volatile uint16_t g16_259e                 RAM_AT(0x259e);
extern volatile uint16_t g16_25a0                 RAM_AT(0x25a0);
extern volatile uint16_t g16_25c2                 RAM_AT(0x25c2);
extern volatile uint16_t g16_260a                 RAM_AT(0x260a);
extern volatile uint16_t g16_262e                 RAM_AT(0x262e);
extern volatile uint16_t g16_2652                 RAM_AT(0x2652);
extern volatile uint16_t g16_2676                 RAM_AT(0x2676);
extern volatile uint16_t g_u2_packet_ready        RAM_AT(0x2776);   /* UART2: Paket vollstaendig */
#define console_line               0x2778   /* Feld: Eingabezeile der Debug-Konsole */
#define g8_2778                    (*(volatile uint8_t *)0x2778u)
extern volatile uint16_t g_u2_count               RAM_AT(0x27b8);   /* UART2: empfangene Bytes */
#define g8_27ba                    (*(volatile uint8_t *)0x27bau)
#define g8_27bb                    (*(volatile uint8_t *)0x27bbu)
#define u2_packet                  0x27bb   /* Feld: Empfangenes UART2-Paket */
#define g8_27bc                    (*(volatile uint8_t *)0x27bcu)
#define g8_27bd                    (*(volatile uint8_t *)0x27bdu)
#define g8_27be                    (*(volatile uint8_t *)0x27beu)
#define g8_27bf                    (*(volatile uint8_t *)0x27bfu)
#define g8_27c0                    (*(volatile uint8_t *)0x27c0u)
#define g8_27c1                    (*(volatile uint8_t *)0x27c1u)
extern volatile uint16_t g_u2_expected            RAM_AT(0x2bcc);   /* UART2: erwartete Paketlaenge */
extern volatile uint16_t g16_2bce                 RAM_AT(0x2bce);
#define g_saved_volume_max         (*(volatile uint8_t *)0x2eaeu)   /* zuletzt gespeicherter Wert */
#define g_saved_volume             (*(volatile uint8_t *)0x2eafu)   /* zuletzt gespeicherter Wert */
#define g8_2eb0                    (*(volatile uint8_t *)0x2eb0u)
#define g_saved_auto_adjust        (*(volatile uint8_t *)0x2eb1u)   /* zuletzt gespeicherter Wert */
#define g_saved_time_zone          (*(volatile uint8_t *)0x2eb2u)   /* zuletzt gespeicherter Wert */
#define g_saved_summer_time        (*(volatile uint8_t *)0x2eb3u)   /* zuletzt gespeicherter Wert */
#define g_saved_language           (*(volatile uint8_t *)0x2eb4u)   /* zuletzt gespeicherter Wert */
#define g_saved_start_volume       (*(volatile uint8_t *)0x2eb5u)   /* zuletzt gespeicherter Wert */
#define g_saved_contrast           (*(volatile uint8_t *)0x2eb6u)   /* zuletzt gespeicherter Wert */
#define g_saved_auto_standby       (*(volatile uint8_t *)0x2eb7u)   /* zuletzt gespeicherter Wert */
#define g_saved_network_control    (*(volatile uint8_t *)0x2eb8u)   /* zuletzt gespeicherter Wert */
#define g_saved_clock_setup        (*(volatile uint8_t *)0x2eb9u)   /* zuletzt gespeicherter Wert */
#define g_saved_language_setup     (*(volatile uint8_t *)0x2ebau)   /* zuletzt gespeicherter Wert */
#define saved_friendly_name        0x2ebb   /* Feld: zuletzt gespeicherter Geraetename */
#define saved_source_names         0x2efc   /* Feld: zuletzt gespeicherte Quellennamen */
extern volatile uint16_t g_net_state              RAM_AT(0x2fba);   /* Zustand der Verbindung zum Update-Server */
#define g8_2fcb                    (*(volatile uint8_t *)0x2fcbu)
#define g8_2fcc                    (*(volatile uint8_t *)0x2fccu)
#define g8_2fce                    (*(volatile uint8_t *)0x2fceu)
#define g8_2fcf                    (*(volatile uint8_t *)0x2fcfu)
#define g_ir_state                 (*(volatile uint8_t *)0x332au)   /* IR-Dekoder: Zustand */
#define g_ir_byte                  (*(volatile uint8_t *)0x332bu)   /* IR-Dekoder: Byteindex */
#define g_ir_bit                   (*(volatile uint8_t *)0x332cu)   /* IR-Dekoder: Bitindex */
extern volatile uint16_t g_ir_hold_count          RAM_AT(0x332e);   /* IR: Haltedauer */
#define g8_3330                    (*(volatile uint8_t *)0x3330u)
#define g8_3430                    (*(volatile uint8_t *)0x3430u)
#define g8_3630                    (*(volatile uint8_t *)0x3630u)
extern volatile uint16_t g16_3632                 RAM_AT(0x3632);
#define g8_3634                    (*(volatile uint8_t *)0x3634u)
extern volatile uint16_t g_play_state             RAM_AT(0x3636);   /* 0 = Pause / 1 = Wiedergabe / 2 = leer */
extern volatile uint16_t g16_36b6                 RAM_AT(0x36b6);
extern volatile uint16_t g16_36b8                 RAM_AT(0x36b8);
#define g8_36ba                    (*(volatile uint8_t *)0x36bau)
#define ctl_reply                  0x36bb   /* Feld: Antwortpuffer fuer Register 0xF1 */
#define g_ctl_reply0               (*(volatile uint8_t *)0x36bbu)   /* Antwort Register 0xF1 */
#define g_ctl_reply1               (*(volatile uint8_t *)0x36bcu)   /* Antwort Register 0xF1 */
#define g_ctl_reply2               (*(volatile uint8_t *)0x36bdu)   /* Antwort Register 0xF1 */
#define g_ctl_reply3               (*(volatile uint8_t *)0x36beu)   /* Antwort Register 0xF1 */
#define g8_36bf                    (*(volatile uint8_t *)0x36bfu)
#define g8_36c0                    (*(volatile uint8_t *)0x36c0u)
extern volatile uint16_t g16_36c2                 RAM_AT(0x36c2);
extern volatile uint16_t g16_36c4                 RAM_AT(0x36c4);
extern volatile uint16_t g16_36c6                 RAM_AT(0x36c6);
extern volatile uint16_t g16_36c8                 RAM_AT(0x36c8);
extern volatile uint16_t g16_36ca                 RAM_AT(0x36ca);
extern volatile uint16_t g16_36cc                 RAM_AT(0x36cc);
extern volatile uint16_t g16_36ce                 RAM_AT(0x36ce);
extern volatile uint16_t g_module_ready           RAM_AT(0x36d0);   /* Modul betriebsbereit */
extern volatile uint16_t g_unit_on                RAM_AT(0x36d2);   /* Geraet eingeschaltet */
#define g8_36d5                    (*(volatile uint8_t *)0x36d5u)
#define g_volume                   (*(volatile int8_t *)0x36d6u)   /* Lautstaerke 0..99 */
#define g_volume_max               (*(volatile int8_t *)0x36d7u)   /* Eingestellte Maximallautstaerke */
#define g_volume_max_edit                    (*(volatile uint8_t *)0x36d8u)   /* Maximallautstaerke waehrend der Einstellung */
extern volatile uint16_t g16_36da                 RAM_AT(0x36da);
extern volatile uint16_t g16_36dc                 RAM_AT(0x36dc);
#define g8_36de                    (*(volatile uint8_t *)0x36deu)
extern volatile uint16_t g16_36e0                 RAM_AT(0x36e0);
extern volatile uint16_t g16_36e2                 RAM_AT(0x36e2);
#define g_ui_page                  (*(volatile uint8_t *)0x36e8u)   /* Angezeigte Seite (PAGE_*) */
#define g_prev_source              (*(volatile uint8_t *)0x36e9u)   /* Vorherige Quelle */
extern volatile uint16_t g16_36ea                 RAM_AT(0x36ea);
#define g_redraw_home                    (*(volatile uint8_t *)0x36ecu)   /* Startseite neu zeichnen */
#define g_redraw_menu                    (*(volatile uint8_t *)0x36edu)   /* Menueeintrag neu zeichnen */
#define g8_36ee                    (*(volatile uint8_t *)0x36eeu)
#define g8_36ef                    (*(volatile uint8_t *)0x36efu)
#define g8_36f0                    (*(volatile uint8_t *)0x36f0u)
#define g8_36f1                    (*(volatile uint8_t *)0x36f1u)
#define g8_36f2                    (*(volatile uint8_t *)0x36f2u)
#define g8_36f3                    (*(volatile uint8_t *)0x36f3u)
#define g8_36f4                    (*(volatile uint8_t *)0x36f4u)
extern volatile uint16_t g16_36f6                 RAM_AT(0x36f6);
#define g8_36f8                    (*(volatile uint8_t *)0x36f8u)
#define g8_36f9                    (*(volatile uint8_t *)0x36f9u)
#define g8_36fa                    (*(volatile uint8_t *)0x36fau)
#define g8_36fb                    (*(volatile uint8_t *)0x36fbu)
extern volatile uint16_t g16_36fc                 RAM_AT(0x36fc);
extern volatile uint16_t g16_3700                 RAM_AT(0x3700);
extern volatile uint16_t g16_3702                 RAM_AT(0x3702);
extern volatile uint16_t g16_3704                 RAM_AT(0x3704);
extern volatile uint16_t g_ipod_docked            RAM_AT(0x370a);   /* iPod angeschlossen */
extern volatile uint16_t g16_370c                 RAM_AT(0x370c);
extern volatile uint16_t g16_370e                 RAM_AT(0x370e);
#define g_display_text_shown                    (*(volatile uint8_t *)0x3710u)   /* Statustext wird angezeigt */
extern volatile uint16_t g_scroll_pos             RAM_AT(0x3712);   /* Position des Lauftexts */
extern volatile uint32_t g_scroll_timer           RAM_AT(0x3716);   /* Takt des Lauftexts */
extern volatile uint16_t g16_3716                 RAM_AT(0x3716);
extern volatile uint16_t g16_3718                 RAM_AT(0x3718);
extern volatile uint16_t g16_371a                 RAM_AT(0x371a);
extern volatile uint16_t g16_371c                 RAM_AT(0x371c);
#define g_menu_exit                    (*(volatile uint8_t *)0x371eu)   /* Aktuelle Menueseite verlassen */
#define g8_371f                    (*(volatile uint8_t *)0x371fu)
extern volatile uint16_t g16_3720                 RAM_AT(0x3720);
#define g8_3722                    (*(volatile uint8_t *)0x3722u)
#define g8_3729                    (*(volatile uint8_t *)0x3729u)
#define g8_372a                    (*(volatile uint8_t *)0x372au)
#define g8_372b                    (*(volatile uint8_t *)0x372bu)
#define g8_372c                    (*(volatile uint8_t *)0x372cu)
#define g8_372d                    (*(volatile uint8_t *)0x372du)
#define friendly_name              0x3781   /* Feld: Geraetename */
extern volatile uint32_t g_clock_seconds          RAM_AT(0x37c2);   /* Uhrzeit in Sekunden seit Mitternacht */
extern volatile uint16_t g16_37c2                 RAM_AT(0x37c2);
extern volatile uint16_t g16_37c4                 RAM_AT(0x37c4);
#define g8_37e7                    (*(volatile uint8_t *)0x37e7u)
extern volatile uint16_t g_screen_timer           RAM_AT(0x37e8);   /* Zaehler: Anzeigezeit */
extern volatile uint16_t g16_37ea                 RAM_AT(0x37ea);
#define g_wifi_strength                    (*(volatile uint8_t *)0x37ecu)   /* Signalstaerke 0..3 */
extern volatile uint16_t g16_37ee                 RAM_AT(0x37ee);
#define g_net_muted                    (*(volatile uint8_t *)0x37f0u)   /* Netzwerkquelle stummgeschaltet */
#define g_aux_muted                    (*(volatile uint8_t *)0x37f1u)   /* AUX stummgeschaltet */
#define g8_37f2                    (*(volatile uint8_t *)0x37f2u)
extern volatile uint16_t g16_37f4                 RAM_AT(0x37f4);
extern volatile uint16_t g16_37f6                 RAM_AT(0x37f6);
extern volatile uint16_t g16_37f8                 RAM_AT(0x37f8);
#define g_language                 (*(volatile uint8_t *)0x37fau)   /* Sprache (Index in die Texttabellen) */
extern volatile uint16_t g16_37fc                 RAM_AT(0x37fc);
extern volatile uint16_t g16_37fe                 RAM_AT(0x37fe);
extern volatile uint16_t g16_3800                 RAM_AT(0x3800);
extern volatile uint32_t g_sleep_countdown        RAM_AT(0x3802);   /* Zaehler bis Sleep */
extern volatile uint16_t g16_3802                 RAM_AT(0x3802);
extern volatile uint16_t g16_3804                 RAM_AT(0x3804);
extern volatile uint16_t g_start_volume           RAM_AT(0x3806);   /* cneDeron/StarVolume */
extern volatile int32_t  g_standby_countdown      RAM_AT(0x3808);   /* Zaehler bis Auto-Standby */
#define g_dsp_input                    (*(volatile uint8_t *)0x380cu)   /* Eingangswahl des DSP (Loudness) */
#define g8_380d                    (*(volatile uint8_t *)0x380du)
extern volatile uint16_t g16_380e                 RAM_AT(0x380e);
extern volatile uint16_t g16_3810                 RAM_AT(0x3810);
#define g8_3812                    (*(volatile uint8_t *)0x3812u)
#define g_connection_lost          (*(volatile uint8_t *)0x3813u)   /* Verbindung zum Server verloren */
extern volatile uint16_t g16_3814                 RAM_AT(0x3814);
extern volatile uint32_t g32_3814                 RAM_AT(0x3814);
extern volatile uint16_t g16_3816                 RAM_AT(0x3816);
extern volatile uint16_t g_text_x                 RAM_AT(0x3818);   /* Hilfswert: Textbreite bzw. x-Position beim Zentrieren */
#define g8_381a                    (*(volatile uint8_t *)0x381au)
#define g8_381b                    (*(volatile uint8_t *)0x381bu)
#define g8_381c                    (*(volatile uint8_t *)0x381cu)
#define g_model_flags                    (*(volatile uint8_t *)0x381du)   /* Modell-/Regionskennung (Bits 0..1 Region / 2 Farbe) */
#define g_protect_code1                    (*(volatile uint8_t *)0x3824u)   /* Gespeicherter Schutzgrund (255 = keiner) */
#define g_protect_code2                    (*(volatile uint8_t *)0x3825u)   /* Gespeicherter Schutzgrund (255 = keiner) */
#define g8_3826                    (*(volatile uint8_t *)0x3826u)
extern volatile uint16_t g16_3826                 RAM_AT(0x3826);
#define g8_3829                    (*(volatile uint8_t *)0x3829u)
extern volatile uint16_t g16_382a                 RAM_AT(0x382a);
extern volatile uint16_t g16_382c                 RAM_AT(0x382c);
extern volatile uint16_t g16_382e                 RAM_AT(0x382e);
extern volatile uint16_t g16_3830                 RAM_AT(0x3830);
extern volatile uint16_t g_power_off_timer        RAM_AT(0x3832);   /* Zaehler bis zum Abschalten */
extern volatile uint16_t g16_3834                 RAM_AT(0x3834);
extern volatile uint16_t g16_3836                 RAM_AT(0x3836);
#define g_auto_standby             (*(volatile uint8_t *)0x3838u)   /* cneDeron/AutoStandby */
#define g_network_control          (*(volatile uint8_t *)0x3839u)   /* cneDeron/NetworkSetup */
#define g_clock_setup              (*(volatile uint8_t *)0x383au)   /* cneDeron/ClockSetup */
#define g_language_setup           (*(volatile uint8_t *)0x383bu)   /* cneDeron/LanguageSetup */
#define g_stream_running                    (*(volatile uint8_t *)0x383cu)   /* 1 = Wiedergabe der Netzwerkquelle laeuft */
#define g8_383d                    (*(volatile uint8_t *)0x383du)
#define g8_383e                    (*(volatile uint8_t *)0x383eu)
extern volatile uint16_t g16_3840                 RAM_AT(0x3840);
extern volatile uint16_t g16_3842                 RAM_AT(0x3842);
extern volatile uint16_t g16_3844                 RAM_AT(0x3844);
#define g8_3846                    (*(volatile uint8_t *)0x3846u)
extern volatile uint16_t g16_3848                 RAM_AT(0x3848);
extern volatile uint32_t g32_3848                 RAM_AT(0x3848);
extern volatile uint16_t g16_384a                 RAM_AT(0x384a);
#define g8_384c                    (*(volatile uint8_t *)0x384cu)
#define g8_384d                    (*(volatile uint8_t *)0x384du)
#define g8_384e                    (*(volatile uint8_t *)0x384eu)
#define g8_384f                    (*(volatile uint8_t *)0x384fu)
extern volatile uint16_t g16_3850                 RAM_AT(0x3850);
extern volatile uint16_t g16_3852                 RAM_AT(0x3852);
#define g8_3854                    (*(volatile uint8_t *)0x3854u)
#define g_dl_minutes               (*(volatile uint8_t *)0x3855u)   /* Update: geschaetzte Restzeit */
#define g8_3856                    (*(volatile uint8_t *)0x3856u)
extern volatile uint16_t g16_3858                 RAM_AT(0x3858);
extern volatile uint16_t g16_385a                 RAM_AT(0x385a);
extern volatile uint16_t g16_385c                 RAM_AT(0x385c);
extern volatile uint16_t g16_385e                 RAM_AT(0x385e);
extern volatile uint16_t g16_3860                 RAM_AT(0x3860);
extern volatile int16_t  g_ui_timeout             RAM_AT(0x3862);   /* Zaehler: Verweildauer der aktuellen Seite */
#define g_auto_standby_item                    (*(volatile uint8_t *)0x3864u)   /* Auswahl Auto-Standby */
#define g8_3865                    (*(volatile uint8_t *)0x3865u)
#define g_network_control_item                    (*(volatile uint8_t *)0x3866u)   /* Auswahl Netzwerksteuerung */
#define g8_3867                    (*(volatile uint8_t *)0x3867u)
#define g8_3868                    (*(volatile uint8_t *)0x3868u)
#define g_netlink_item                    (*(volatile uint8_t *)0x3869u)   /* Zustand der NetLink-Seite */
extern volatile uint16_t g16_386a                 RAM_AT(0x386a);
#define g_wps_button_state                    (*(volatile uint8_t *)0x386cu)   /* Zustand der WPS-Tastenseite */
#define g8_386d                    (*(volatile uint8_t *)0x386du)
extern volatile uint16_t g_wps_button_timer       RAM_AT(0x386e);   /* Zaehler der WPS-Tastenseite */
#define g8_3870                    (*(volatile uint8_t *)0x3870u)
#define g_factory_reset_item                    (*(volatile uint8_t *)0x3871u)   /* Auswahl auf der Seite Werkseinstellung (2 = ausfuehren) */
#define g8_3872                    (*(volatile uint8_t *)0x3872u)
#define g_menu_language_item                    (*(volatile uint8_t *)0x3873u)   /* Auswahl im Sprachmenue */
#define g8_3874                    (*(volatile uint8_t *)0x3874u)
#define g_fw_update_item                    (*(volatile uint8_t *)0x3875u)   /* Auswahl Firmware-Update */
#define g8_3876                    (*(volatile uint8_t *)0x3876u)
#define g_update_run_item                    (*(volatile uint8_t *)0x3877u)   /* Auswahl auf der Update-Seite */
#define g8_3878                    (*(volatile uint8_t *)0x3878u)
#define g_update_step                    (*(volatile uint8_t *)0x3879u)   /* Versionspruefung: 0 = DSP / 1 = Modul / 2 = PIC */
#define g_update_available                    (*(volatile uint8_t *)0x387au)   /* Bitmaske: neue Version fuer DSP (1) / Modul (2) / PIC (4) */
extern volatile uint16_t g16_387c                 RAM_AT(0x387c);
#define g_update_info_item                    (*(volatile uint8_t *)0x387eu)   /* Auswahl auf der Update-Infoseite */
#define g8_387f                    (*(volatile uint8_t *)0x387fu)
#define g8_3880                    (*(volatile uint8_t *)0x3880u)
#define g_version_item                    (*(volatile uint8_t *)0x3881u)   /* Eintrag auf der Versionsseite */
#define g8_3882                    (*(volatile uint8_t *)0x3882u)
#define g8_3883                    (*(volatile uint8_t *)0x3883u)
#define g8_3884                    (*(volatile uint8_t *)0x3884u)
#define g8_389f                    (*(volatile uint8_t *)0x389fu)
#define g8_38a0                    (*(volatile uint8_t *)0x38a0u)
#define g8_38b6                    (*(volatile uint8_t *)0x38b6u)
#define g8_38b7                    (*(volatile uint8_t *)0x38b7u)
#define g8_38b8                    (*(volatile uint8_t *)0x38b8u)
#define g_net_standby_item                    (*(volatile uint8_t *)0x38b9u)   /* Auswahl Netzwerk im Standby */
#define g8_38ba                    (*(volatile uint8_t *)0x38bau)
#define g8_38bb                    (*(volatile uint8_t *)0x38bbu)
#define g8_38bc                    (*(volatile uint8_t *)0x38bcu)
#define g8_38be                    (*(volatile uint8_t *)0x38beu)
#define g8_38bf                    (*(volatile uint8_t *)0x38bfu)
#define g8_38c0                    (*(volatile uint8_t *)0x38c0u)
#define g8_38c1                    (*(volatile uint8_t *)0x38c1u)
#define g8_38c2                    (*(volatile uint8_t *)0x38c2u)
#define g8_38c3                    (*(volatile uint8_t *)0x38c3u)
#define g8_38c4                    (*(volatile uint8_t *)0x38c4u)
extern volatile uint16_t g16_39be                 RAM_AT(0x39be);
extern volatile uint32_t g32_39be                 RAM_AT(0x39be);
extern volatile uint16_t g16_39c0                 RAM_AT(0x39c0);
extern volatile uint16_t g_last_key               RAM_AT(0x39c2);   /* Zuletzt ausgewertete Eingabe */
#define text_buf                   0x39c8   /* Feld: Allgemeiner Textpuffer */
#define g8_39c8                    (*(volatile uint8_t *)0x39c8u)
#define g8_39c9                    (*(volatile uint8_t *)0x39c9u)
#define g8_39ca                    (*(volatile uint8_t *)0x39cau)
#define g8_39cb                    (*(volatile uint8_t *)0x39cbu)
#define g8_39cc                    (*(volatile uint8_t *)0x39ccu)
#define g8_39cd                    (*(volatile uint8_t *)0x39cdu)
#define g8_39ce                    (*(volatile uint8_t *)0x39ceu)
#define g8_39cf                    (*(volatile uint8_t *)0x39cfu)
#define g8_3a2c                    (*(volatile uint8_t *)0x3a2cu)
#define g8_3a3a                    (*(volatile uint8_t *)0x3a3au)
#define g8_3a4c                    (*(volatile uint8_t *)0x3a4cu)
#define g8_3a4e                    (*(volatile uint8_t *)0x3a4eu)
#define g8_3a4f                    (*(volatile uint8_t *)0x3a4fu)
extern volatile uint16_t g16_3a52                 RAM_AT(0x3a52);
#define g8_3a54                    (*(volatile uint8_t *)0x3a54u)
#define g8_3a55                    (*(volatile uint8_t *)0x3a55u)
#define g8_3a56                    (*(volatile uint8_t *)0x3a56u)
#define g8_3a57                    (*(volatile uint8_t *)0x3a57u)
#define g_source                   (*(volatile int8_t *)0x3a58u)   /* Aktive Quelle (SRC_*) */
#define g_menu_main_item                    (*(volatile uint8_t *)0x3a59u)   /* Auswahl im Hauptmenue */
#define g_network_menu_item                    (*(volatile uint8_t *)0x3a5au)   /* Auswahl im Netzwerkmenue */
#define g_menu_wps_item                    (*(volatile uint8_t *)0x3a5bu)   /* Auswahl bzw. Zustand der WPS-Seite */
#define g_clock_menu_item                    (*(volatile uint8_t *)0x3a5cu)   /* Auswahl im Uhrmenue */
#define g_clock_submenu_item                    (*(volatile uint8_t *)0x3a5du)   /* Auswahl im Uhr-Untermenue */
#define g_time_zone_item                    (*(volatile uint8_t *)0x3a5eu)   /* Auswahl der Zeitzone */
#define g_summer_time_item                    (*(volatile uint8_t *)0x3a5fu)   /* Auswahl der Sommerzeit */
#define g_clock_sync_state                    (*(volatile uint8_t *)0x3a60u)   /* Zustand des Zeitabgleichs */
#define g_time_setting_item                    (*(volatile uint8_t *)0x3a61u)   /* Uhr stellen: 0 = Stunde / 1 = Minute / 3 = fertig */
#define g8_3a62                    (*(volatile uint8_t *)0x3a62u)
extern volatile uint16_t g16_3a66                 RAM_AT(0x3a66);
extern volatile uint16_t g16_3a68                 RAM_AT(0x3a68);
#define g8_3a6a                    (*(volatile uint8_t *)0x3a6au)
#define g8_3a7b                    (*(volatile uint8_t *)0x3a7bu)
#define g8_3ab3                    (*(volatile uint8_t *)0x3ab3u)
extern volatile uint16_t g16_3ab4                 RAM_AT(0x3ab4);
extern volatile uint16_t g16_3ab6                 RAM_AT(0x3ab6);
extern volatile uint16_t g16_3b5a                 RAM_AT(0x3b5a);
extern volatile uint16_t g16_3b5c                 RAM_AT(0x3b5c);
#define g8_3bcc                    (*(volatile uint8_t *)0x3bccu)
extern volatile uint16_t g16_3bce                 RAM_AT(0x3bce);
extern volatile uint16_t g_xml_field              RAM_AT(0x3bd0);   /* Update-Antwort: Zieladresse des aktuellen Feldes */
extern volatile uint16_t g_xml_field_len          RAM_AT(0x3bd2);   /* Update-Antwort: Laenge des aktuellen Feldes */
#define g_xml_state                    (*(volatile uint8_t *)0x3bd4u)   /* Update-Antwort: Parserzustand */
extern volatile uint16_t g16_3bd6                 RAM_AT(0x3bd6);
#define g_update_state                    (*(volatile uint8_t *)0x3bd8u)   /* Versionspruefung: Zustand (255 = Ruhe) */
#define g_update_error                    (*(volatile uint8_t *)0x3bd9u)   /* Versionspruefung: Fehlerart */
#define g_touch_keys               (*(volatile uint8_t *)0x3bfbu)   /* Zuletzt gelesene Touch-Tasten */
#define g8_3bfc                    (*(volatile uint8_t *)0x3bfcu)
#define g8_3bfd                    (*(volatile uint8_t *)0x3bfdu)
#define g8_3bff                    (*(volatile uint8_t *)0x3bffu)
#define g8_3c00                    (*(volatile uint8_t *)0x3c00u)
#define g8_3c01                    (*(volatile uint8_t *)0x3c01u)
#define g8_3c10                    (*(volatile uint8_t *)0x3c10u)
#define g8_3c11                    (*(volatile uint8_t *)0x3c11u)
#define g8_3c12                    (*(volatile uint8_t *)0x3c12u)
extern volatile uint16_t g16_3c2a                 RAM_AT(0x3c2a);
extern volatile uint16_t g_buttons                RAM_AT(0x3c56);   /* Gedrueckte Tasten (Bitmaske) */
extern volatile uint16_t g_key_hold_count         RAM_AT(0x3c5e);   /* Haltedauer der Taste */
extern volatile uint16_t g16_3c60                 RAM_AT(0x3c60);
#define g_touch_irq                (*(volatile uint8_t *)0x3c62u)   /* INT1 vom Touch-Controller */
#define g8_3c63                    (*(volatile uint8_t *)0x3c63u)
#define g8_3c64                    (*(volatile uint8_t *)0x3c64u)
#define g8_3c65                    (*(volatile uint8_t *)0x3c65u)
#define g8_3c66                    (*(volatile uint8_t *)0x3c66u)
extern volatile uint16_t g16_3c68                 RAM_AT(0x3c68);
extern volatile uint16_t g16_3c6a                 RAM_AT(0x3c6a);
#define g8_3c6c                    (*(volatile uint8_t *)0x3c6cu)
#define g8_3c6d                    (*(volatile uint8_t *)0x3c6du)
#define g8_3c6e                    (*(volatile uint8_t *)0x3c6eu)
#define g8_3c70                    (*(volatile uint8_t *)0x3c70u)
#define g8_3c71                    (*(volatile uint8_t *)0x3c71u)
#define g8_3c72                    (*(volatile uint8_t *)0x3c72u)
#define g8_3c73                    (*(volatile uint8_t *)0x3c73u)
#define g8_3c74                    (*(volatile uint8_t *)0x3c74u)
extern volatile uint16_t g16_3c76                 RAM_AT(0x3c76);
extern volatile uint16_t g16_3c78                 RAM_AT(0x3c78);
extern volatile uint16_t g_dl_retries             RAM_AT(0x3c7a);   /* Update: Wiederholungen */
extern volatile uint16_t g16_3c7c                 RAM_AT(0x3c7c);
extern volatile uint32_t g_dl_address             RAM_AT(0x3c7e);   /* Update: Zieladresse */
extern volatile uint16_t g16_3c7e                 RAM_AT(0x3c7e);
extern volatile uint16_t g16_3c80                 RAM_AT(0x3c80);
#define g_dl_target                (*(volatile uint8_t *)0x3c82u)   /* Update: 1 = Flash / 2 = DSP / 5 = Vergleichen */
#define g_dl_percent               (*(volatile uint8_t *)0x3c83u)   /* Update: Fortschritt */
extern volatile uint16_t g_key_flags              RAM_AT(0x3c84);   /* Zustandsbits der Tastenentprellung */
extern volatile uint16_t g_key_previous           RAM_AT(0x3c86);   /* Tastenmaske der vorigen Abfrage */
extern volatile uint16_t g_key_stable             RAM_AT(0x3c88);   /* Tastenmaske der letzten Auswertung */
extern volatile uint16_t g_key_code               RAM_AT(0x3c8a);   /* Entprellte Tastenmaske */
#define g_key_debounce                    (*(volatile uint8_t *)0x3c8cu)   /* Entprellzaehler */
#define g_key_repeat                    (*(volatile uint8_t *)0x3c8du)   /* Rueckgabewert der Tastenauswertung (157 = Wiederholung) */
extern volatile uint16_t g16_3c92                 RAM_AT(0x3c92);
#define g_i2c1_busy                (*(volatile uint8_t *)0x3ca2u)   /* I2C1 belegt */
#define g_amp_mute_flag            (*(volatile uint8_t *)0x3ca3u)   /* Verstaerker-Nullstummschaltung (AMP_Mute_Flag) */
#define g_amp_zero_detect          (*(volatile uint8_t *)0x3ca5u)   /* Nullerkennung der Verstaerker aktiv */
extern volatile uint16_t g16_3ca6                 RAM_AT(0x3ca6);
#define g_rtc_hour                    (*(volatile uint8_t *)0x3cacu)   /* Stunde aus der RTC */
#define g_rtc_minute                    (*(volatile uint8_t *)0x3cadu)   /* Minute aus der RTC */
#define g_rtc_second                    (*(volatile uint8_t *)0x3caeu)   /* Sekunde aus der RTC */
extern volatile uint16_t g16_3cb2                 RAM_AT(0x3cb2);
#define g8_3cb4                    (*(volatile uint8_t *)0x3cb4u)
#define g_set_hour                    (*(volatile uint8_t *)0x3cb5u)   /* Uhr stellen: Stunde */
#define g_set_minute                    (*(volatile uint8_t *)0x3cb6u)   /* Uhr stellen: Minute */
extern volatile uint16_t g16_3cb8                 RAM_AT(0x3cb8);
#define g8_3ccd                    (*(volatile uint8_t *)0x3ccdu)
#define g8_3cce                    (*(volatile uint8_t *)0x3cceu)
#define g8_3ccf                    (*(volatile uint8_t *)0x3ccfu)
extern volatile uint16_t g_link_timer             RAM_AT(0x3cd0);   /* Zeitueberwachung des Modul-Links */
extern volatile uint16_t g_ir_ticks               RAM_AT(0x3cd2);   /* IR-Dekoder: Zeit seit letzter Flanke */
extern volatile uint16_t g16_3cd6                 RAM_AT(0x3cd6);
extern volatile uint16_t g16_3cd8                 RAM_AT(0x3cd8);
extern volatile uint16_t g_wps_timer              RAM_AT(0x3cda);   /* Zaehler der WPS-Seite */
#define g8_3cdc                    (*(volatile uint8_t *)0x3cdcu)
extern volatile uint16_t g_ir_flags               RAM_AT(0x3cde);   /* Zustandsbits des IR-Dekoders */
#define ir_rx                      0x3ce0   /* Feld: IR-Telegramm im Empfang */
#define g8_3ce0                    (*(volatile uint8_t *)0x3ce0u)
#define g8_3ce1                    (*(volatile uint8_t *)0x3ce1u)
#define g8_3ce2                    (*(volatile uint8_t *)0x3ce2u)
#define g8_3ce3                    (*(volatile uint8_t *)0x3ce3u)
#define g8_3ce4                    (*(volatile uint8_t *)0x3ce4u)
#define g8_3ce5                    (*(volatile uint8_t *)0x3ce5u)
#define g_ir_code0                 (*(volatile uint8_t *)0x3ce6u)   /* Fertiges IR-Telegramm */
#define g_ir_code1                 (*(volatile uint8_t *)0x3ce7u)   /* Fertiges IR-Telegramm */
#define g_ir_code2                 (*(volatile uint8_t *)0x3ce8u)   /* Fertiges IR-Telegramm */
#define g_ir_code3                 (*(volatile uint8_t *)0x3ce9u)   /* Fertiges IR-Telegramm */
#define g_ir_code4                 (*(volatile uint8_t *)0x3ceau)   /* Fertiges IR-Telegramm */
#define g_ir_code5                 (*(volatile uint8_t *)0x3cebu)   /* Fertiges IR-Telegramm */
extern volatile uint16_t g16_3cf6                 RAM_AT(0x3cf6);
#define g8_3cf8                    (*(volatile uint8_t *)0x3cf8u)
#define g8_3cf9                    (*(volatile uint8_t *)0x3cf9u)
#define g8_3cfc                    (*(volatile uint8_t *)0x3cfcu)
extern volatile uint16_t g_tick_flags             RAM_AT(0x3d10);   /* Zustandsbits der Zeitscheiben */
#define g_dsp_absent                    (*(volatile uint8_t *)0x3d12u)   /* DSP nicht ansprechbar */

#endif
