/*
 * bootflag.c -- Boot-Merker im Flash.
 *
 * Aus dem Original V510 (div0002) dekompiliert; Verhalten je Funktion mit
 * tools/decomp/difftest.py gegen das Original geprueft.
 */
#include "fw.h"

/* 0x00fdbc -- Programmwort an Adresse w1:w0 lesen (obere 8 Bit im High-Wort). */
uint32_t flash_read_word(uint16_t w0, uint16_t w1)
{
    uint16_t save = TBLPAG, lo, hi;

    TBLPAG = w1;
    hi = __builtin_tblrdh(w0);
    lo = __builtin_tblrdl(w0);
    TBLPAG = save;
    return U32(lo, hi);
}

/* 0x00fe0a -- Boot-Merker ins Flash schreiben:
 *   w0 = 0: 0x50FE := 0x456    w0 = 1: 0x50FE := 0x123    w0 = 2: 0x50FA := 0
 * Einzelwort-Programmierung ohne Loeschen; es koennen nur Bits von 1 auf 0 gehen. */
void bootflag_write(uint8_t w0)
{
    uint16_t adr = (w0 == 2u) ? 0x50fau : 0x50feu;

    NVMCON = 0x4003u;
    TBLPAG = 0u;
    if (w0 <= 2u) {
        __builtin_tblwtl(adr, w0 == 1u ? 0x123u : w0 == 0u ? 0x456u : 0u);
        __builtin_tblwth(adr, 0u);
    }
    /* Freischaltsequenz; waehrenddessen keine Interrupts. */
    __asm__ volatile ("disi #0x1f4\n\t"
                      "mov #0x55,w3\n\tmov w3,_NVMKEY\n\t"
                      "mov #0xaa,w3\n\tmov w3,_NVMKEY\n\t"
                      "bset _NVMCON,#15\n\tnop\n\tnop" : : : "w3");
    while ((NVMCON & 0x8000u) != 0u) {
    }
    __asm__ volatile ("bclr _NVMCON,#14\n\tnop\n\tnop");
}

/* 0x00fde8 -- Boot-Merker an 0x50FA lesen */
uint16_t bootflag_read(void)
{
    uint16_t v0, v6, v8;

    v6 = 0x50fa;
    v8 = 0;
    v0 = 0;
    v0 = flash_read_word(v6, v8);
    return v0;
}
