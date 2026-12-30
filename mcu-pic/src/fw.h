/*
 * fw.h -- gemeinsame Deklarationen der DSD-501-MCU-Firmware (PIC24FJ256GA106).
 *
 * regs.h       Register, Kommandos, Seiten, Anschluesse
 * globals.h    Variablen (liegen an denselben Adressen wie im Original)
 * texts.h      Texte im Programmspeicher
 * functions.h  Prototypen
 *
 * Adressen im RAM und im PSV-Bereich werden als uint16_t gefuehrt (text_buf,
 * TXT_...); MEM8/MEM16 greifen darauf zu.
 */
#ifndef DSD501_FW_H
#define DSD501_FW_H
#include <xc.h>
#include <stdint.h>
#include "regs.h"
#include "globals.h"
#include "texts.h"

/* Nur fuer die Startmeldung.  Die an das Modul gemeldete Version (g16_3720) kommt aus der
 * Anfangswertetabelle des Originals: beide muessen zusammenpassen. */
#define FW_VERSION 510

#define MEM8(a)    (*(volatile uint8_t  *)(uint16_t)(a))
#define MEM16(a)   (*(volatile uint16_t *)(uint16_t)(a))
#define ROM8(a)    (*(const volatile uint8_t  *)(uint16_t)(a))
#define ROM16(a)   (*(const volatile uint16_t *)(uint16_t)(a))
#define SFR8(a)    (*(volatile uint8_t  *)(a))
#define SFR16(a)   (*(volatile uint16_t *)(a))
#define ADDR(x)    ((uint16_t)(uintptr_t)(x))     /* Adresse eines lokalen Puffers */
#define JOIN8(h,l) ((uint16_t)(((h) & 0xff00u) | (uint8_t)(l)))
#define U32(l,h)   (((uint32_t)(uint16_t)(h) << 16) | (uint16_t)(l))
#define SWAP16(x)  ((uint16_t)(((x) << 8) | ((uint16_t)(x) >> 8)))
#define SHL(x,n)   ((n) > 15u ? 0u : (uint16_t)((x) << (n)))
#define SHR(x,n)   ((n) > 15u ? 0u : (uint16_t)((x) >> (n)))
#define SAR(x,n)   ((uint16_t)((int16_t)(x) >> ((n) > 15u ? 15u : (n))))

/* Einzelbit-Zugriff als eine Instruktion (atomar gegenueber Interrupts). */
#define BIT_SET(r,b) __asm__ volatile ("bset _" #r ",#" #b)
#define BIT_CLR(r,b) __asm__ volatile ("bclr _" #r ",#" #b)
#define BIT_TGL(r,b) __asm__ volatile ("btg _" #r ",#" #b)

/* Unoptimiert uebersetzen: haelt die Byteabstaende auf SPI1 auf Originalniveau. */
#define KEEP_TIMING __attribute__((optimize("O0")))
/* Ausgang schalten: PIN_HIGH(MODULE_CS) usw., Anschluesse in regs.h */
#define PIN_HIGH(p)   BIT_SET_(p)
#define PIN_LOW(p)    BIT_CLR_(p)
#define PIN_TOGGLE(p) BIT_TGL_(p)
#define BIT_SET_(r,b) BIT_SET(r,b)
#define BIT_CLR_(r,b) BIT_CLR(r,b)
#define BIT_TGL_(r,b) BIT_TGL(r,b)

/* ---- Textvergleiche ---- */
#define STR_EQ(a,b)     (strcmp_((a), (b)) == 0)
#define STR_EQ_N(a,b,n) (strncmp_((a), (b), (n)) == 0)
/* Steht an Adresse p der Text s (Literal, 2..16 Zeichen)?  Wird in Einzelvergleiche aufgeloest,
 * das Literal belegt keinen Speicher. */
#define TXC_(p,s,i)     (sizeof(s) <= (i) + 1 || MEM8((p) + (i)) == (uint8_t)(s)[sizeof(s) <= (i) + 1 ? 0 : (i)])
#define TEXT_AT(p,s)    (TXC_(p,s,0) && TXC_(p,s,1) && TXC_(p,s,2) && TXC_(p,s,3) && TXC_(p,s,4) && TXC_(p,s,5) && TXC_(p,s,6) && TXC_(p,s,7) && \
                         TXC_(p,s,8) && TXC_(p,s,9) && TXC_(p,s,10) && TXC_(p,s,11) && TXC_(p,s,12) && TXC_(p,s,13) && TXC_(p,s,14) && TXC_(p,s,15))

/* Anzeigename der Quelle n (RAM-Adresse, 36 Bytes je Eintrag) */
#define SOURCE_NAME(n)  ((uint16_t)(source_names + (n) * 36u))

/* Netzwerkquelle (1, 2, 3 oder 8)? */
#define SOURCE_IS_NETWORK() (g_source == 8 || g_source == 1 || g_source == 2 || g_source == 3)

/* Ein Byte ueber SPI1 austauschen. */
#define spi1_exchange(x) ({ spi1_put(x); spi1_wait(); SPI1BUF; })

/* Ein Byte ueber SPI1 senden, Antwort verwerfen. */
#define spi1_send(x)    do { spi1_put(x); spi1_wait(); (void)SPI1BUF; } while (0)

/* Modul-Frame beginnen: Startbyte FF und Frametyp. */
#define link_begin(type) do { spi1_send(0xff); spi1_send(type); } while (0)

/* Ein Datenbyte an das Modul, mit Ersatzdarstellung: 27 -> 27 27, FF -> 27 01. */
#define link_send(b) do { \
    if ((b) == 0x27)      { spi1_send(0x27); spi1_send(0x27); } \
    else if ((b) == 0xff) { spi1_send(0x27); spi1_send(1); } \
    else                  { spi1_send(b); } } while (0)

/* RAM-Text mittig in die Anzeige schreiben (Breite 128 Punkte). */
#define draw_text_centered(txt, a, b, c) do { \
    g_text_x = oled_text_width_ram(txt); \
    g_text_x = (int16_t)(0x80u - g_text_x) / 2; \
    oled_draw_text_ram(strlen_(txt), (txt), (uint8_t)g_text_x, (a), (b), (c)); } while (0)

#define ISR_ATTR   __attribute__((interrupt, no_auto_psv))
#define unreachable() __builtin_unreachable()
#define jump_to(a) do { __asm__ volatile ("goto " #a); __builtin_unreachable(); } while (0)
#define mcu_reset() do { __asm__ volatile ("reset"); __builtin_unreachable(); } while (0)

/* Wie im Original ein einziger wiederholter Befehl, 1 Takt je Durchgang.  n muss mindestens 1 sein. */
static inline __attribute__((always_inline)) void copy_bytes(uint16_t d, uint16_t s, uint16_t n)
{
    n--;
    __asm__ volatile ("repeat %2\n\tmov.b [%1++],[%0++]" : "+r" (d), "+r" (s) : "r" (n) : "memory");
}
static inline __attribute__((always_inline)) void clear_bytes(uint16_t d, uint16_t n)
{
    n--;
    __asm__ volatile ("repeat %1\n\tclr.b [%0++]" : "+r" (d) : "r" (n) : "memory");
}
/* Gerade Adresse und gerade Anzahl: wortweise */
static inline __attribute__((always_inline)) void clear_words(uint16_t d, uint16_t n)
{
    n = (n >> 1) - 1;
    __asm__ volatile ("repeat %1\n\tclr.w [%0++]" : "+r" (d) : "r" (n) : "memory");
}

/* ---- Eigene Erweiterungen (s. src/ext.c) ---- */
/* Text im Programmspeicher an Funktionen mit uint16_t-Adresse uebergeben: uart1_puts(TXT("Hallo\r\n")) */
#define TXT(s) ADDR(s)

#include "functions.h"

#endif
