/*
 * geraet.c -- taktgenauer Simulator des PIC24FJ256GA106 mit der Umgebung im DSD-501.
 *
 * Wird von geraet.py uebersetzt und geladen. Fuehrt ein komplettes Abbild ab Reset aus, mit Interrupts,
 * Timern, SPI1 (Modul, DSP, Flash), I2C1 (Touch, Uhr, zwei Verstaerker), I2C2 (Anzeige), UART1/2 und Pins.
 * Alles, was nach aussen geht, landet mit Taktzeit im Protokoll. Der Befehlssatz entspricht emu.py.
 *
 * Takte nach "dsPIC33/PIC24 Family Reference Manual": 1 je Befehl, 2 fuer Spruenge/Aufrufe/mov.d/Table-Zugriffe,
 * 3 fuer return/retfie, +1 fuer Lesen aus der PSV-Seite, +1 wenn ein eben geschriebenes Register als Zeiger dient,
 * Interrupt-Eintritt IRQ_LAT Takte.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int16_t s16;
typedef int32_t s32;

/* clang-format off */
enum { OP_BAD, MOV, MOVD, ADD, ADDC, SUB, SUBB, SUBR, SUBBR, AND, IOR, XOR, CP, CPB, CP0, INC, INC2, DEC, DEC2, COM, NEG, CLR, SETM,
       BRA, BRAW, BRAC, GOTO, GOTOW, CALL, CALLW, RETURN, RETFIE, RETLW, LNK, ULNK, PUSH, POP, ZE, SE, SL, LSR, ASR, RRC, RLC, RRNC, RLNC,
       MULF, MULUU, MULSS, MULSU, MULUS, REPEAT, DIVUW, DIVSW, DIVUD, DIVSD, BSET, BCLR, BTG, BTSTC, BTSTZ, BTSS, BTSC,
       CPSEQ, CPSNE, CPSGT, CPSLT, EXCH, SWAP, TBLRDL, TBLRDH, TBLWTL, TBLWTH, NOP, DISI, RESET };
/* clang-format on */
enum { K_NONE, K_W, K_WREG, K_LIT, K_F, K_OFF, K_IDX, K_IND };
typedef struct {
    u8 k, r, pre, post;
    s32 v;
} Opd; /* pre/post: 0 keine, 1 ++, 2 -- */
typedef struct {
    u8 op, b, len, n;
    Opd o[3];
} Ins; /* 28 Bytes */

enum { L_LAT = 1, L_I2C1, L_I2C2, L_SPI, L_UART1, L_FRAME, L_RESET, L_NVM, L_WAKE };
enum { I_START = 0x100, I_STOP = 0x200, I_WR = 0x300, I_RD = 0x400, I_NAK = 0x800 };
typedef struct {
    u64 t;
    u32 kind, a, v;
} Log;
typedef struct {
    u64 t;
    u16 what, v;
} Ev; /* what: 0..6 = Port A..G (v = Bit<<1|Wert), 16 = UART1-, 17 = UART2-Zeichen */

#define WORDS   0x16000
#define IRQ_LAT 4
typedef struct {
    u8 m[0x10010];
    u16 W[16];
    u8 C, Z, N, V, ipl;
    u32 pc;
    u64 cyc, disi_until;
    u32 prog[WORDS];
    const Ins *ins;
    int psv;    /* ins gehoert dem Aufrufer */
    u16 pin[7]; /* Pegel von aussen */
    u64 t_next[6];
    u32 t_per[6]; /* Timer 2..4 */
    /* I2C */
    struct {
        u64 done;
        int act;
        u8 rx, dev, phase, reg, first;
        int sel;
    } i2c[2];
    u8 touch[8];
    u8 rtc[16];
    u8 amp[2][64];
    u8 nak; /* nak: Bausteine, die nicht antworten (Bit 0 Touch, 1 Uhr, 2/3 Verst.) */
    u8 gram[8][132], fertig[8][132];
    u64 bild_t;
    u8 opage, ocol, ocmd;
    u8 oled_on, contrast;
    int oarg;
    /* SPI */
    u64 spi_done;
    int spi_busy, spi_full;
    u8 spi_sh, spi_tx2, spi_dev;
    int spi_t2;
    u8 mrx[4096];
    int mrn;
    u8 *mtx;
    int mtn, mtp, mcap;
    int frame_len;
    u8 frame[4096];
    u8 fl_cmd;
    u32 fl_adr;
    int fl_n;
    u8 fl_wel;
    u64 fl_busy, fl_loesch;
    u8 *flash;
    u32 dsh;
    int dn;
    u16 dreg[0x2000];
    u16 dlast;
    int dbusy;
    u32 dout;
    int dsp_dead;
    /* UART */
    u64 u_done[2];
    int u_fill[2];
    u8 rxq[2][8];
    int rxn[2];
    u32 u_ovr;
    Ev *ev;
    int evn, evp, evcap;
    Log *log;
    int ln, lcap;
    int log_oled;
    u64 idle_until;
    u64 irq_cnt[64], irq_cyc[64];
    u64 main_cyc;
    int depth;
    u8 irq_stack[32];
    u64 nins;
    int resets;
    int halted;
    char err[200];
    int last_dst;
    u64 limit;
    u32 nvm_lat;
    u32 nvm_adr;
    int stop_on_frame;
    u32 brk;
    u16 sp_max;
    u64 bphits;
    u32 pcprof[WORDS];
    u8 zweig[WORDS];
    u32 jit;
    int jitn;
    int (*modul)(int tx); /* gesetzt: Gegenstelle ausserhalb (tools/kopplung) */
    int lat256, latacc;
} Dev;

static u16 rd16(Dev *d, u32 a) { return d->m[a] | d->m[a + 1] << 8; }
static void wr16(Dev *d, u32 a, u16 v) {
    d->m[a] = v;
    d->m[a + 1] = v >> 8;
}
static void lg(Dev *d, u32 k, u32 a, u32 v) {
    if (d->ln == d->lcap) {
        d->lcap = d->lcap ? d->lcap * 2 : 65536;
        d->log = realloc(d->log, d->lcap * sizeof(Log));
    }
    d->log[d->ln++] = (Log){d->cyc, k, a, v};
}
static void fail(Dev *d, const char *s, u32 a) {
    if (!d->halted)
        snprintf(d->err, sizeof d->err, "%s %#x bei PC %#x, Takt %llu", s, a, d->pc, (unsigned long long)d->cyc);
    d->halted = 1;
}
static void irq(Dev *d, int n) {
    u32 a = 0x84 + 2 * (n >> 4);
    wr16(d, a, rd16(d, a) | 1u << (n & 15));
}

/* ---- Peripherie ------------------------------------------------------------------------------------------------ */
static const u16 PORT_BASE[7] = {0x2c0, 0x2c8, 0x2d0, 0x2d8, 0x2e0, 0x2e8, 0x2f0};
static u16 port_val(Dev *d, int p) {
    u16 t = rd16(d, PORT_BASE[p]), l = rd16(d, PORT_BASE[p] + 4);
    return (d->pin[p] & t) | (l & ~t);
}
static int cs_sel(Dev *d) {
    /* nur ein als Ausgang geschalteter Pin zieht CS auf low, sonst haelt ihn die Schaltung auf high */
    if (!((rd16(d, 0x2dc) | rd16(d, 0x2d8)) >> 4 & 1))
        return 1; /* RD4 Modul */
    if (!((rd16(d, 0x2ec) | rd16(d, 0x2e8)) >> 3 & 1))
        return 2; /* RF3 DSP */
    if (!((rd16(d, 0x2ec) | rd16(d, 0x2e8)) >> 2 & 1))
        return 3; /* RF2 Flash */
    return 0;
}
static u8 rev8(u8 b) {
    b = b << 4 | b >> 4;
    b = (b & 0x33) << 2 | (b >> 2 & 0x33);
    return (b & 0x55) << 1 | (b >> 1 & 0x55);
}
static u16 dsp_read(Dev *d, u16 r) {
    if (r == 0) {
        if (d->dbusy > 0) {
            d->dbusy--;
            return d->dreg[0];
        }
        if (d->dreg[0] != 1 || d->dbusy == 0)
            d->dreg[0] = d->dbusy == -1 ? 1 : 0;
        return d->dreg[0];
    }
    return d->dreg[r & 0x1fff];
}
static u8 spi_dev_byte(Dev *d, u8 tx) {
    int s = d->spi_dev;
    u8 r = 0xff;
    if (s == 1) { /* Modul */
        if (d->mrn < (int)sizeof d->mrx)
            d->mrx[d->mrn++] = tx;
        if (d->modul)
            r = d->modul(tx);
        else if (d->mtp < d->mtn && !(d->mrn > 1 && d->mrx[1] != 0xff))
            r = d->mtx[d->mtp++];
    } else if (s == 2) { /* DSP: 32 Bit, niederwertiges Bit zuerst */
        r = rev8(d->dout >> 8 * d->dn);
        d->dsh |= (u32)rev8(tx) << 8 * d->dn;
        if (++d->dn == 4) {
            u16 val = d->dsh, reg = (d->dsh >> 16) & 0xfff;
            u16 full = d->dsh >> 16;
            if (full & 0x2000) {
                reg = full & 0x1fff;
                d->dreg[reg] = val;
                if (reg == 0)
                    d->dbusy = 3;
                d->dout = 0;
            } else
                d->dout = dsp_read(d, full & 0x1fff);
            if (d->dsp_dead)
                d->dout = full & 0x3fff ? 0xffff : d->dout;
            d->dn = 0;
            d->dsh = 0;
        }
    } else if (s == 3) { /* Flash */
        int n = d->fl_n++;
        if (n == 0) {
            d->fl_cmd = tx;
            d->fl_adr = 0;
            if (tx == 6)
                d->fl_wel = 1;
            if (tx == 4)
                d->fl_wel = 0;
            return r;
        }
        switch (d->fl_cmd) {
        case 0x03:
        case 0x0b:
        case 0x02:
        case 0xd8:
            if (n <= 3) {
                d->fl_adr = d->fl_adr << 8 | tx;
                if (n == 3 && d->fl_cmd == 0xd8 && d->fl_wel) {
                    memset(d->flash + (d->fl_adr & 0x3f0000), 0xff, 0x10000);
                    d->fl_busy = d->cyc + d->fl_loesch;
                    d->fl_wel = 0;
                }
            } else if (d->fl_cmd == 0x02) {
                if (d->fl_wel)
                    d->flash[(d->fl_adr & 0x3fff00) | ((d->fl_adr + n - 4) & 0xff)] &= tx;
                d->fl_busy = d->cyc + 4000;
            } else if (d->fl_cmd == 0x03)
                r = d->flash[(d->fl_adr + n - 4) & 0x3fffff];
            else if (n >= 5)
                r = d->flash[(d->fl_adr + n - 5) & 0x3fffff];
            break;
        case 0x05:
            r = d->cyc < d->fl_busy;
            break;
        case 0x9f:
            r = n == 1 ? 0xc2 : n == 2 ? 0x20 : 0x16;
            break;
        default:
            r = 0;
            break;
        }
    }
    return r;
}
static int spi_bytetime(Dev *d) {
    static const int P[4] = {64, 16, 4, 1};
    u16 c = rd16(d, 0x242);
    return 8 * P[c & 3] * (8 - (c >> 2 & 7));
}
static void spi_start(Dev *d, u8 b, u64 t) {
    d->spi_dev = cs_sel(d);
    lg(d, L_SPI, d->spi_dev, b);
    d->spi_sh = spi_dev_byte(d, b);
    d->spi_busy = 1;
    d->spi_done = t + spi_bytetime(d);
}
static void lat_edge(Dev *d, int p, u16 old, u16 neu) {
    if (old == neu)
        return;
    lg(d, L_LAT, p, (u32)(old ^ neu) << 16 | neu);
    if (p == 3 && (old ^ neu) & 0x10) { /* CS Modul */
        if (neu & 0x10 && d->modul)
            d->modul(-1);
        if (neu & 0x10) {
            if (d->mrn >= 2 && d->mrx[0] == 0xff && d->mrx[1] != 0xff) {
                memcpy(d->frame, d->mrx, d->mrn);
                d->frame_len = d->mrn;
                lg(d, L_FRAME, d->mrn, d->mrx[1] << 8 | (d->mrn > 2 ? d->mrx[2] : 0));
            }
        }
        d->mrn = 0;
    }
    if (p == 5 && (old ^ neu) & 8) {
        d->dn = 0;
        d->dsh = 0;
    }
    if (p == 5 && (old ^ neu) & 4) {
        if (neu & 4 && d->fl_cmd == 2 && d->fl_n > 4)
            d->fl_wel = 0;
        d->fl_n = 0;
    }
    if (p == 3 && (old ^ neu) & 0x200 && neu & 0x200) {
        memset(d->dreg, 0, 0x33 * 2);
        d->dbusy = -1;
        d->dout = 1;
        d->dreg[0x3f] = 1;
    } /* DSP-Reset beendet */
}
static int i2c_bit(Dev *d, int n) { return rd16(d, 0x204 + 16 * n) + 1; }
static void oled_byte(Dev *d, u8 b, int data) {
    if (data) {
        if (d->ocol < 132)
            d->gram[d->opage & 7][d->ocol] = b;
        d->ocol++;
        return;
    }
    if (d->oarg) {
        if (d->oarg == 0x81)
            d->contrast = b;
        d->oarg = 0;
        return;
    }
    if (b <= 0x0f)
        d->ocol = (d->ocol & 0xf0) | b;
    else if (b <= 0x1f)
        d->ocol = (d->ocol & 0x0f) | b << 4;
    else if ((b & 0xf8) == 0xb0)
        d->opage = b & 7;
    else if (b == 0xae || b == 0xaf)
        d->oled_on = b & 1;
    else if (b == 0x81 || b == 0xad || b == 0xa8 || b == 0xd3 || b == 0xda || b == 0xd5 || b == 0x20 || b == 0xd9 ||
             b == 0xdb)
        d->oarg = b;
}
/* Letztes vollstaendiges Bild: seit 3 ms nichts mehr uebertragen */
static void bild(Dev *d) {
    if (d->cyc - d->bild_t > 12000)
        memcpy(d->fertig, d->gram, sizeof d->gram);
}
static int i2c_write_dev(Dev *d, int n, u8 b) /* liefert 1 = quittiert */
{
    if (d->i2c[n].first) {
        d->i2c[n].first = 0;
        d->i2c[n].dev = b;
        d->i2c[n].phase = 0;
        u8 a = b & 0xfe;
        if (n == 1) {
            bild(d);
            d->bild_t = d->cyc;
            return d->i2c[n].sel = a == 0x78;
        }
        d->i2c[n].sel = a == 0x56   ? !(d->nak & 1)
                        : a == 0xa2 ? !(d->nak & 2)
                        : a == 0x60 ? !(d->nak & 4)
                        : a == 0x62 ? !(d->nak & 8)
                                    : 0;
        return d->i2c[n].sel;
    }
    if (!d->i2c[n].sel)
        return 0;
    if (n == 1) {
        d->bild_t = d->cyc;
        if (d->i2c[n].phase++ == 0)
            d->ocmd = b;
        else
            oled_byte(d, b, d->ocmd & 0x40);
        return 1;
    }
    if (d->i2c[n].phase++ == 0) {
        d->i2c[n].reg = b;
        return 1;
    }
    switch (d->i2c[n].dev & 0xfe) {
    case 0xa2:
        d->rtc[d->i2c[n].reg++ & 15] = b;
        break;
    case 0x60:
        d->amp[0][d->i2c[n].reg++ & 63] = b;
        break;
    case 0x62:
        d->amp[1][d->i2c[n].reg++ & 63] = b;
        break;
    }
    return 1;
}
static u8 i2c_read_dev(Dev *d, int n) {
    if (!d->i2c[n].sel)
        return 0xff;
    switch (d->i2c[n].dev & 0xfe) {
    case 0x56:
        return d->touch[d->i2c[n].phase++ & 7];
    case 0xa2:
        return d->rtc[d->i2c[n].reg++ & 15];
    }
    return 0xff;
}
static void i2c_finish(Dev *d, int n) {
    u32 B = 0x200 + 16 * n;
    u16 con = rd16(d, B + 6), st = rd16(d, B + 8);
    int kind = n ? L_I2C2 : L_I2C1;
    switch (d->i2c[n].act) {
    case 1:
        con &= ~3;
        st = (st & ~0x10) | 8;
        d->i2c[n].first = 1;
        d->i2c[n].phase = 0;
        break;
    case 2:
        con &= ~4;
        st = (st & ~8) | 0x10;
        d->i2c[n].sel = 0;
        break;
    case 3:
        con &= ~8;
        wr16(d, B, i2c_read_dev(d, n));
        st |= 2;
        lg(d, kind, I_RD, d->m[B]);
        break;
    case 4:
        con &= ~0x10;
        break;
    case 5:
        st &= ~0x4001;
        break; /* Senden fertig (9 Bit) */
    }
    d->i2c[n].act = 0;
    wr16(d, B + 6, con);
    wr16(d, B + 8, st);
}
static u32 tmr_reg(int t) {
    static const u16 R[5] = {0, 0, 0x106, 0x10a, 0x114};
    return R[t];
}
static u32 tmr_con(int t) {
    static const u16 R[5] = {0, 0, 0x110, 0x112, 0x11e};
    return R[t];
}
static u32 tmr_pr(int t) {
    static const u16 R[5] = {0, 0, 0x10c, 0x10e, 0x11a};
    return R[t];
}
static void tmr_setup(Dev *d, int t) {
    static const int P[4] = {1, 8, 64, 256};
    u16 c = rd16(d, tmr_con(t));
    if (!(c & 0x8000)) {
        d->t_next[t] = ~0ull;
        return;
    }
    int ps = P[c >> 4 & 3];
    d->t_per[t] = (rd16(d, tmr_pr(t)) + 1u) * ps;
    d->t_next[t] = d->cyc + d->t_per[t] - (u64)rd16(d, tmr_reg(t)) * ps;
}
static void next_event(Dev *d) {
    u64 n = d->limit;
#define MINI(x)                                                                                                        \
    if ((x) < n)                                                                                                       \
    n = (x)
    for (int t = 2; t <= 4; t++)
        MINI(d->t_next[t]);
    if (d->i2c[0].act)
        MINI(d->i2c[0].done);
    if (d->i2c[1].act)
        MINI(d->i2c[1].done);
    if (d->spi_busy)
        MINI(d->spi_done);
    if (d->u_fill[0])
        MINI(d->u_done[0]);
    if (d->u_fill[1])
        MINI(d->u_done[1]);
    if (d->evp < d->evn)
        MINI(d->ev[d->evp].t);
    d->idle_until = n;
}
static void pin_set(Dev *d, int p, int bit, int v) {
    u16 o = d->pin[p];
    d->pin[p] = v ? o | 1u << bit : o & ~(1u << bit);
    if (o == d->pin[p])
        return;
    if (p == 5 && bit == 6 && rd16(d, 0x68) & 0x100)
        irq(d, 19); /* RF6 = CN72, CNEN5 Bit 8 */
    if (p == 3 && bit == 0 && v)
        irq(d, 20); /* RD0 = INT1, steigend */
}
static void service(Dev *d) {
    static const int TI[5] = {0, 0, 7, 8, 27};
    for (int t = 2; t <= 4; t++)
        while (d->cyc >= d->t_next[t]) {
            irq(d, TI[t]);
            d->t_next[t] += d->t_per[t];
        }
    for (int n = 0; n < 2; n++)
        if (d->i2c[n].act && d->cyc >= d->i2c[n].done)
            i2c_finish(d, n);
    if (d->spi_busy && d->cyc >= d->spi_done) {
        d->spi_busy = 0;
        d->m[0x248] = d->spi_sh;
        d->m[0x249] = 0;
        d->m[0x240] |= 1;
        if (d->spi_t2) {
            d->spi_t2 = 0;
            d->m[0x240] &= ~2;
            spi_start(d, d->spi_tx2, d->cyc);
        }
    }
    for (int u = 0; u < 2; u++)
        while (d->u_fill[u] && d->cyc >= d->u_done[u]) {
            d->u_fill[u]--;
            d->u_done[u] += 10 * 4 * (rd16(d, 0x228 + 16 * u) + 1u);
        }
    while (d->evp < d->evn && d->cyc >= d->ev[d->evp].t) {
        Ev e = d->ev[d->evp++];
        if (e.what < 7)
            pin_set(d, e.what, e.v >> 1, e.v & 1);
        else {
            int u = e.what - 16;
            u32 mode = rd16(d, 0x220 + 16 * u);
            if (mode & 0x8000) {
                if (d->rxn[u] < 4)
                    d->rxq[u][d->rxn[u]++] = e.v;
                else {
                    d->u_ovr++;
                    d->m[0x222 + 16 * u] |= 2;
                }
                irq(d, u ? 30 : 11);
            }
        }
    }
    next_event(d);
}
static u16 sfr_read(Dev *d, u32 a) /* a gerade */
{
    switch (a) {
    case 0x42:
        return (u16)(d->ipl << 5 | d->N << 3 | d->V << 2 | d->Z << 1 | d->C);
    case 0x2c2:
    case 0x2ca:
    case 0x2d2:
    case 0x2da:
    case 0x2e2:
    case 0x2ea:
    case 0x2f2:
        return port_val(d, (a - 0x2c2) >> 3);
    case 0x200:
    case 0x210:
        wr16(d, a + 8, rd16(d, a + 8) & ~2);
        break;
    case 0x248:
        d->m[0x240] &= ~1;
        break;
    case 0x222:
    case 0x232: {
        int u = a == 0x232;
        u16 v = rd16(d, a) & ~0x0301;
        if (d->u_fill[u] >= 5)
            v |= 0x200;
        if (!d->u_fill[u])
            v |= 0x100;
        if (d->rxn[u])
            v |= 1;
        return v;
    }
    case 0x226:
    case 0x236: {
        int u = a == 0x236;
        u8 v = d->rxq[u][0];
        if (d->rxn[u]) {
            d->rxn[u]--;
            memmove(d->rxq[u], d->rxq[u] + 1, 7);
        }
        return v;
    }
    case 0x106:
        return d->t_next[2] == ~0ull ? rd16(d, a) : (u16)((d->t_per[2] - (d->t_next[2] - d->cyc)));
    }
    return rd16(d, a);
}
static void sfr_write(Dev *d, u32 a, u16 v, u16 mask) /* a gerade; mask: geschriebene Bits */
{
    u16 old = rd16(d, a), neu = (old & ~mask) | (v & mask);
    if (a >= 0x2c0 && a < 0x2f8) {
        int p = (a - 0x2c0) >> 3, r = (a >> 1) & 3;
        if (r == 1) {
            a += 2;
            old = rd16(d, a);
            neu = (old & ~mask) | (v & mask);
            r = 2;
        }
        wr16(d, a, neu);
        if (r == 2)
            lat_edge(d, p, old, neu);
        return;
    }
    if (a == 0x42) {
        d->ipl = neu >> 5 & 7;
        d->N = neu >> 3 & 1;
        d->V = neu >> 2 & 1;
        d->Z = neu >> 1 & 1;
        d->C = neu & 1;
        return;
    }
    if (a == 0x34)
        d->psv = neu & 0xff;
    if (a == 0x222 || a == 0x232)
        neu = (neu & 0xfefe) | (old & 1);
    wr16(d, a, neu);
    switch (a) {
    case 0x106:
    case 0x10a:
    case 0x114:
    case 0x10c:
    case 0x10e:
    case 0x11a:
    case 0x110:
    case 0x112:
    case 0x11e:
        for (int t = 2; t <= 4; t++)
            if (a == tmr_reg(t) || a == tmr_con(t) || a == tmr_pr(t))
                tmr_setup(d, t);
        break;
    case 0x202:
    case 0x212: {
        int n = a == 0x212;
        u32 B = 0x200 + 16 * n;
        if (!(rd16(d, B + 6) & 0x8000))
            return;
        if (d->i2c[n].act) {
            wr16(d, B + 8, rd16(d, B + 8) | 0x80);
            lg(d, L_WAKE, 0x12c, n);
            return;
        }
        int ack = i2c_write_dev(d, n, neu);
        lg(d, n ? L_I2C2 : L_I2C1, I_WR | (ack ? 0 : I_NAK), neu & 0xff);
        wr16(d, B + 8, (rd16(d, B + 8) & ~0x8000) | 0x4001 | (ack ? 0 : 0x8000));
        d->i2c[n].act = 5;
        d->i2c[n].done = d->cyc + 9 * i2c_bit(d, n);
        break;
    }
    case 0x206:
    case 0x216: {
        int n = a == 0x216;
        u16 set = neu & ~old & 0x1f;
        if (!(neu & 0x8000) || !set || d->i2c[n].act)
            break;
        int k = n ? L_I2C2 : L_I2C1;
        if (set & 3) {
            d->i2c[n].act = 1;
            lg(d, k, I_START, 0);
        } else if (set & 4) {
            d->i2c[n].act = 2;
            lg(d, k, I_STOP, 0);
        } else if (set & 8)
            d->i2c[n].act = 3;
        else
            d->i2c[n].act = 4;
        d->i2c[n].done = d->cyc + (d->i2c[n].act == 3 ? 8 : 1) * i2c_bit(d, n);
        break;
    }
    case 0x248:
        if (!(rd16(d, 0x240) & 0x8000))
            break;
        if (d->spi_busy) {
            d->spi_tx2 = neu;
            d->spi_t2 = 1;
            d->m[0x240] |= 2;
        } else
            spi_start(d, neu, d->cyc);
        wr16(d, a, 0);
        break;
    case 0x240:
        if (!(neu & 0x8000)) {
            d->spi_busy = d->spi_t2 = 0;
            d->m[0x240] &= ~3;
        }
        break;
    case 0x224:
    case 0x234: {
        int u = a == 0x234;
        if (!(rd16(d, a - 4) & 0x8000))
            break;
        if (u == 0)
            lg(d, L_UART1, 0, neu & 0xff);
        if (d->u_fill[u] >= 5) {
            lg(d, L_WAKE, 0xa1, u);
            break;
        }
        if (!d->u_fill[u]++)
            d->u_done[u] = d->cyc + 10 * 4 * (rd16(d, a + 4) + 1u);
        break;
    }
    case 0x760:
        if (neu & 0x8000) {
            u32 w = d->nvm_adr >> 1;
            if (w < WORDS) {
                d->prog[w] &= d->nvm_lat;
                lg(d, L_NVM, d->nvm_adr, d->prog[w]);
            }
            wr16(d, a, neu & 0x7fff);
        }
        break;
    }
    next_event(d);
}

/* ---- Speicher --------------------------------------------------------------------------------------------------- */
static u16 load(Dev *d, u32 a, int b) {
    a &= 0xffff;
    if (a >= 0x8000) {
        d->cyc++;
        u32 w = d->prog[(d->psv << 15 | (a & 0x7ffe)) >> 1];
        return b ? (w >> 8 * (a & 1)) & 0xff : w & 0xffff;
    }
    if (!b && a & 1) {
        fail(d, "unausgerichtetes Lesen", a);
        return 0;
    }
    if (a < 0x20)
        return b ? (d->W[a >> 1] >> 8 * (a & 1)) & 0xff : d->W[a >> 1];
    if (a < 0x800) {
        u16 v = sfr_read(d, a & ~1u);
        return b ? (v >> 8 * (a & 1)) & 0xff : v;
    }
    if (a >= 0x4800) {
        fail(d, "Lesen ausserhalb des RAM", a);
        return 0;
    }
    return b ? d->m[a] : rd16(d, a);
}
static void store(Dev *d, u32 a, u16 v, int b) {
    a &= 0xffff;
    if (a >= 0x4800) {
        fail(d, "Schreiben ausserhalb des RAM", a);
        return;
    }
    if (!b && a & 1) {
        fail(d, "unausgerichtetes Schreiben", a);
        return;
    }
    if (a < 0x20) {
        u16 *w = &d->W[a >> 1];
        if (b) {
            int s = 8 * (a & 1);
            *w = (*w & ~(0xff << s)) | (v & 0xff) << s;
        } else
            *w = v;
        return;
    }
    if (a < 0x800) {
        if (b)
            sfr_write(d, a & ~1u, (v & 0xff) << 8 * (a & 1), 0xff << 8 * (a & 1));
        else
            sfr_write(d, a, v, 0xffff);
        return;
    }
    d->m[a] = v;
    if (!b)
        d->m[a + 1] = v >> 8;
}
static u32 ea(Dev *d, const Opd *o, int s) {
    if (o->k == K_F)
        return o->v;
    if (o->r == d->last_dst || (o->k == K_IDX && o->v == d->last_dst)) {
        d->cyc++;
        d->last_dst = -1;
    } /* Pointer eben erst geschrieben */
    if (o->k == K_OFF)
        return (d->W[o->r] + o->v) & 0xffff;
    if (o->k == K_IDX)
        return (d->W[o->r] + d->W[o->v]) & 0xffff;
    if (o->pre)
        d->W[o->r] += o->pre == 1 ? s : -s;
    u32 a = d->W[o->r];
    if (o->post)
        d->W[o->r] += o->post == 1 ? s : -s;
    return a;
}
static u16 get(Dev *d, const Opd *o, int b) {
    u16 m = b ? 0xff : 0xffff;
    switch (o->k) {
    case K_W:
        return d->W[o->r] & m;
    case K_WREG:
        return d->W[0] & m;
    case K_LIT:
        return o->v & m;
    }
    return load(d, ea(d, o, b ? 1 : 2), b);
}
static int newdst;
static void put(Dev *d, const Opd *o, u16 v, int b) {
    if (o->k == K_W || o->k == K_WREG) {
        int r = o->k == K_W ? o->r : 0;
        d->W[r] = b ? (d->W[r] & 0xff00) | (v & 0xff) : v;
        newdst = r;
        return;
    }
    if (o->k == K_IND && (o->pre || o->post))
        newdst = o->r;
    store(d, ea(d, o, b ? 1 : 2), v, b);
}
static u16 nz(Dev *d, u32 v, int b, int st) {
    v &= b ? 0xff : 0xffff;
    int z = v == 0;
    d->Z = st ? d->Z & z : z;
    d->N = v >> (b ? 7 : 15) & 1;
    return v;
}
static u16 add(Dev *d, u32 x, u32 y, u32 c, int b, int st) {
    u32 m = b ? 0xff : 0xffff, h = b ? 0x80 : 0x8000, r = x + y + c;
    d->C = r > m;
    d->V = !!((x ^ r) & (y ^ r) & h);
    return nz(d, r, b, st);
}
static u16 sub(Dev *d, u32 x, u32 y, u32 bw, int b, int st) {
    return add(d, x, ~y & (b ? 0xff : 0xffff), 1 - bw, b, st);
}
static int cond(Dev *d, int c) {
    switch (c) {
    case 0:
        return d->Z;
    case 1:
        return !d->Z;
    case 2:
        return d->C;
    case 3:
        return !d->C;
    case 4:
        return d->N;
    case 5:
        return !d->N;
    case 6:
        return d->V;
    case 7:
        return !d->V;
    case 8:
        return !d->Z && d->N == d->V;
    case 9:
        return d->N == d->V;
    case 10:
        return d->N != d->V;
    case 11:
        return d->Z || d->N != d->V;
    case 12:
        return d->C && !d->Z;
    case 13:
        return !d->C || d->Z;
    }
    return 0;
}
static void push(Dev *d, u16 v) {
    u16 s = d->W[15];
    if (s >= 0x47fe || s < 0x800) {
        fail(d, "Stack", s);
        return;
    }
    wr16(d, s, v);
    d->W[15] = s + 2;
    if (d->W[15] > d->sp_max)
        d->sp_max = d->W[15];
}
static u16 pop(Dev *d) {
    d->W[15] -= 2;
    return rd16(d, d->W[15]);
}

static void sfr_reset(Dev *d) {
    memset(d->m, 0, 0x800);
    memset(d->W, 0, sizeof d->W);
    d->W[15] = 0x800;
    d->C = d->Z = d->N = d->V = d->ipl = 0;
    d->psv = 0;
    for (int p = 0; p < 7; p++)
        wr16(d, PORT_BASE[p], 0xffff);
    for (u32 a = 0xa4; a < 0xd0; a += 2)
        wr16(d, a, 0x4444);
    wr16(d, 0x222, 0x110);
    wr16(d, 0x232, 0x110);
    wr16(d, 0x206, 0x1000);
    wr16(d, 0x216, 0x1000);
    for (int t = 0; t < 6; t++)
        d->t_next[t] = ~0ull;
    for (int n = 0; n < 2; n++) {
        d->i2c[n].act = 0;
        d->u_fill[n] = d->rxn[n] = 0;
    }
    d->spi_busy = d->spi_t2 = 0;
    d->pc = 0x5000;
    d->disi_until = 0;
    d->depth = 0;
    d->last_dst = -1;
}

/* ---- Ausfuehrung ------------------------------------------------------------------------------------------------ */
static u32 step(Dev *d, const Ins *I, u32 pc) {
    const Opd *o = I->o;
    int b = I->b, op = I->op;
    u32 nx = pc + I->len;
    u16 *W = d->W;
    u16 M = b ? 0xff : 0xffff;
    d->cyc++;
    switch (op) {
    case MOV: {
        u16 v = get(d, &o[0], b);
        if (I->n == 1)
            nz(d, v, b, 0);
        else {
            if (o[1].k == K_WREG && o[0].k == K_F)
                nz(d, v, b, 0);
            put(d, &o[1], v, b);
        }
        break;
    }
    case MOVD: {
        u16 lo, hi;
        d->cyc++;
        if (o[0].k == K_W) {
            lo = W[o[0].r];
            hi = W[o[0].r + 1];
        } else {
            u32 a = ea(d, &o[0], 4);
            lo = load(d, a, 0);
            hi = load(d, a + 2, 0);
        }
        if (o[1].k == K_W) {
            W[o[1].r] = lo;
            W[o[1].r + 1] = hi;
            newdst = o[1].r;
        } else {
            u32 a = ea(d, &o[1], 4);
            if (o[1].r == 15) {
                if (a + 2 >= 0x47fe)
                    fail(d, "Stack", a);
                if (a + 4 > d->sp_max)
                    d->sp_max = a + 4;
            }
            store(d, a, lo, 0);
            store(d, a + 2, hi, 0);
        }
        break;
    }
    case ADD:
    case ADDC:
    case SUB:
    case SUBB:
    case SUBR:
    case SUBBR:
    case AND:
    case IOR:
    case XOR: {
        u32 x, y, r = 0;
        const Opd *t;
        if (o[0].k == K_F) {
            x = get(d, &o[0], b);
            y = W[0] & M;
            t = I->n > 1 ? &o[1] : &o[0];
        } else if (I->n == 2) {
            x = get(d, &o[1], b);
            y = get(d, &o[0], b);
            t = &o[1];
        } else {
            x = get(d, &o[0], b);
            y = get(d, &o[1], b);
            t = &o[2];
        }
        switch (op) {
        case ADD:
            r = add(d, x, y, 0, b, 0);
            break;
        case ADDC:
            r = add(d, x, y, d->C, b, 1);
            break;
        case SUB:
            r = sub(d, x, y, 0, b, 0);
            break;
        case SUBB:
            r = sub(d, x, y, 1 - d->C, b, 1);
            break;
        case SUBR:
            r = sub(d, y, x, 0, b, 0);
            break;
        case SUBBR:
            r = sub(d, y, x, 1 - d->C, b, 1);
            break;
        case AND:
            r = nz(d, x & y, b, 0);
            break;
        case IOR:
            r = nz(d, x | y, b, 0);
            break;
        case XOR:
            r = nz(d, x ^ y, b, 0);
            break;
        }
        if (t->k == K_IND && t->r == 15 && !t->pre && !t->post)
            break; /* Vergleich: Ziel [w15] ist freier Stack */
        put(d, t, r, b);
        if (t->k == K_W && t->r == 15 && W[15] > d->sp_max)
            d->sp_max = W[15];
        break;
    }
    case CP:
    case CPB: {
        u32 x = get(d, &o[0], b), y = I->n > 1 ? get(d, &o[1], b) : W[0] & M;
        sub(d, x, y, op == CP ? 0 : 1 - d->C, b, op == CPB);
        break;
    }
    case CP0:
        sub(d, get(d, &o[0], b), 0, 0, b, 0);
        break;
    case INC:
    case INC2:
    case DEC:
    case DEC2:
    case COM:
    case NEG: {
        const Opd *t = I->n > 1 ? &o[1] : &o[0];
        u32 x = get(d, &o[0], b), k = op == INC2 || op == DEC2 ? 2 : 1;
        u16 r = op == INC || op == INC2   ? add(d, x, k, 0, b, 0)
                : op == DEC || op == DEC2 ? sub(d, x, k, 0, b, 0)
                : op == COM               ? nz(d, ~x, b, 0)
                                          : sub(d, 0, x, 0, b, 0);
        put(d, t, r, b);
        break;
    }
    case CLR:
        put(d, &o[0], 0, b);
        break;
    case SETM:
        put(d, &o[0], 0xffff, b);
        break;
    case BRA:
        d->cyc++;
        return o[0].v;
    case BRAC:
        if (cond(d, o[0].v)) {
            d->cyc++;
            return o[1].v;
        }
        break;
    case BRAW:
        d->cyc++;
        return nx + 2 * (s32)(s16)W[o[0].r];
    case GOTO:
        d->cyc++;
        return o[0].v;
    case GOTOW:
        d->cyc++;
        return W[o[0].r];
    case CALL:
    case CALLW: {
        u32 t = op == CALL ? (u32)o[0].v : W[o[0].r];
        d->cyc++;
        push(d, nx & 0xffff);
        push(d, nx >> 16);
        return t;
    }
    case RETLW:
        put(d, &o[1], o[0].v, b); /* fallthrough */
    case RETURN: {
        d->cyc += 2;
        u16 hi = pop(d), lo = pop(d);
        return (hi & 0x7f) << 16 | (lo & 0xfffe);
    }
    case RETFIE: {
        d->cyc += 2;
        u16 hi = pop(d), lo = pop(d);
        d->ipl = hi >> 13;
        d->N = hi >> 11 & 1;
        d->V = hi >> 10 & 1;
        d->Z = hi >> 9 & 1;
        d->C = hi >> 8 & 1;
        if (d->depth)
            d->depth--;
        return (hi & 0x7f) << 16 | (lo & 0xfffe);
    }
    case LNK:
        push(d, W[14]);
        W[14] = W[15];
        W[15] += o[0].v;
        if (W[15] > d->sp_max)
            d->sp_max = W[15];
        if (W[15] >= 0x47f0)
            fail(d, "Stackueberlauf", W[15]);
        break;
    case ULNK:
        W[15] = W[14];
        W[14] = pop(d);
        break;
    case PUSH:
        push(d, get(d, &o[0], 0));
        break;
    case POP: {
        u16 v = pop(d);
        put(d, &o[0], v, 0);
        break;
    }
    case ZE: {
        u16 v = get(d, &o[0], 1);
        nz(d, v, 0, 0);
        d->C = 1;
        put(d, &o[1], v, 0);
        break;
    }
    case SE: {
        u16 v = get(d, &o[0], 1);
        if (v & 0x80)
            v |= 0xff00;
        nz(d, v, 0, 0);
        d->C = 1 - d->N;
        put(d, &o[1], v, 0);
        break;
    }
    case SL:
    case LSR:
    case ASR: {
        int bits = b ? 8 : 16;
        u32 x, r;
        if (I->n == 3) {
            x = get(d, &o[0], 0);
            int k = o[1].k == K_LIT ? o[1].v : W[o[1].r] & 31;
            r = op == SL ? x << k : op == LSR ? x >> k : (u32)((s32)(s16)x >> k);
            put(d, &o[2], nz(d, r, 0, 0), 0);
        } else {
            x = get(d, &o[0], b);
            if (op == SL) {
                d->C = x >> (bits - 1);
                r = x << 1;
            } else {
                d->C = x & 1;
                r = x >> 1;
                if (op == ASR)
                    r |= x & 1u << (bits - 1);
            }
            put(d, I->n > 1 ? &o[1] : &o[0], nz(d, r, b, 0), b);
        }
        break;
    }
    case RRC:
    case RLC:
    case RRNC:
    case RLNC: {
        int bits = b ? 8 : 16;
        u32 x = get(d, &o[0], b), r;
        if (op == RRC) {
            r = x >> 1 | (u32)d->C << (bits - 1);
            d->C = x & 1;
        } else if (op == RLC) {
            r = x << 1 | d->C;
            d->C = x >> (bits - 1);
        } else if (op == RRNC)
            r = x >> 1 | (x & 1) << (bits - 1);
        else
            r = x << 1 | x >> (bits - 1);
        put(d, I->n > 1 ? &o[1] : &o[0], nz(d, r, b, 0), b);
        break;
    }
    case MULF: {
        u32 r = (u32)get(d, &o[0], b) * (W[0] & M);
        W[2] = r;
        if (!b)
            W[3] = r >> 16;
        break;
    }
    case MULUU:
    case MULSS:
    case MULSU:
    case MULUS: {
        u16 x = get(d, &o[0], 0), y = get(d, &o[1], 0);
        s32 X = op == MULSS || op == MULSU ? (s32)(s16)x : x,
            Y = (op == MULSS || op == MULUS) && o[1].k != K_LIT ? (s32)(s16)y : y;
        u32 r = (u32)X * (u32)Y;
        W[o[2].r] = r;
        W[o[2].r + 1] = r >> 16;
        newdst = o[2].r;
        break;
    }
    case REPEAT: {
        u32 k = (o[0].k == K_LIT ? (u32)o[0].v : W[o[0].r] & 0x3fff) + 1;
        const Ins *J = &d->ins[nx >> 1];
        d->pcprof[nx >> 1]++;
        if (J->op >= DIVUW && J->op <= DIVSD) {
            step(d, J, nx);
            d->cyc += k - 1;
            return nx + J->len;
        }
        if (J->op == NOP) {
            wr16(d, 0x36, k);
            d->cyc += 0;
            return nx;
        } /* unterbrechbar, Rest in RCOUNT */
        for (u32 i = 0; i < k; i++) {
            d->last_dst = newdst;
            newdst = -1;
            step(d, J, nx);
        }
        return nx + J->len;
    }
    case DIVUW:
    case DIVSW:
    case DIVUD:
    case DIVSD: {
        int sg = op == DIVSW || op == DIVSD, dbl = op >= DIVUD;
        int r = o[0].r;
        int64_t x = dbl ? (u32)(W[r] | (u32)W[r + 1] << 16) : W[r], y = W[o[1].r];
        if (sg) {
            x = dbl ? (int64_t)(s32)x : (s16)x;
            y = (s16)y;
        }
        int64_t q = 0, m = 0;
        if (y) {
            q = x / y;
            m = x - q * y;
        } else
            fail(d, "Division durch 0", 0);
        W[0] = q;
        W[1] = m;
        d->Z = m == 0;
        d->N = m < 0;
        break;
    }
    case BSET:
    case BCLR:
    case BTG: {
        int bit = o[1].v;
        u32 a;
        u16 v;
        if (o[0].k == K_W || o[0].k == K_WREG) {
            v = W[o[0].r];
            v = op == BSET ? v | 1u << bit : op == BCLR ? v & ~(1u << bit) : v ^ 1u << bit;
            W[o[0].r] = v;
            newdst = o[0].r;
            break;
        }
        a = ea(d, &o[0], b ? 1 : 2);
        v = load(d, a, b);
        v = op == BSET ? v | 1u << bit : op == BCLR ? v & ~(1u << bit) : v ^ 1u << bit;
        store(d, a, v, b);
        break;
    }
    case BTSTC:
    case BTSTZ: {
        u16 v = o[1].k == K_LIT ? get(d, &o[0], o[0].k == K_F ? b : 0) >> o[1].v & 1
                                : get(d, &o[0], 0) >> (W[o[1].r] & 15) & 1;
        if (op == BTSTC)
            d->C = v;
        else
            d->Z = 1 - v;
        break;
    }
    case BTSS:
    case BTSC: {
        u16 v = get(d, &o[0], b) >> o[1].v & 1;
        if (v == (op == BTSS)) {
            int l = d->ins[nx >> 1].len;
            d->cyc += l / 2;
            return nx + l;
        }
        break;
    }
    case CPSEQ:
    case CPSNE:
    case CPSGT:
    case CPSLT: {
        s32 x = get(d, &o[0], b), y = get(d, &o[1], b);
        if (b) {
            x = (int8_t)x;
            y = (int8_t)y;
        } else {
            x = (s16)x;
            y = (s16)y;
        }
        if (op == CPSEQ ? x == y : op == CPSNE ? x != y : op == CPSGT ? x > y : x < y) {
            int l = d->ins[nx >> 1].len;
            d->cyc += l / 2;
            return nx + l;
        }
        break;
    }
    case EXCH: {
        u16 t = W[o[0].r];
        W[o[0].r] = W[o[1].r];
        W[o[1].r] = t;
        newdst = o[1].r;
        break;
    }
    case SWAP: {
        u16 v = W[o[0].r];
        W[o[0].r] = b ? (v & 0xff00) | (v & 15) << 4 | (v >> 4 & 15) : v >> 8 | v << 8;
        newdst = o[0].r;
        break;
    }
    case TBLRDL:
    case TBLRDH: {
        d->cyc++;
        u32 a = (u32)d->m[0x32] << 16 | ea(d, &o[0], b ? 1 : 2);
        u32 w = (a >> 1) < WORDS ? d->prog[a >> 1] : 0xffffff;
        u16 v = op == TBLRDL ? w & 0xffff : w >> 16;
        if (b)
            v = v >> 8 * (a & 1) & 0xff;
        put(d, &o[1], v, b);
        break;
    }
    case TBLWTL:
    case TBLWTH: {
        d->cyc++;
        u16 v = get(d, &o[0], b);
        u32 a = (u32)d->m[0x32] << 16 | ea(d, &o[1], b ? 1 : 2);
        d->nvm_adr = a & ~1u;
        if (op == TBLWTL)
            d->nvm_lat = (d->nvm_lat & 0xff0000) | v;
        else
            d->nvm_lat = (d->nvm_lat & 0xffff) | (u32)(v & 0xff) << 16;
        break;
    }
    case NOP: {
        if (d->ins[(pc >> 1) - 1].op != REPEAT)
            break;
        u16 k = rd16(d, 0x36);
        if (k > 1) { /* laufendes repeat: bis zum naechsten Ereignis vorspulen */
            u64 room = d->idle_until > d->cyc ? d->idle_until - d->cyc : 0;
            u16 s = k - 1 < room ? k - 1 : room;
            d->cyc += s;
            k -= s + 1;
            wr16(d, 0x36, k);
            if (k)
                return pc;
        } else
            wr16(d, 0x36, 0);
        break;
    }
    case DISI:
        d->disi_until = d->cyc + o[0].v;
        break;
    case RESET:
        lg(d, L_RESET, pc, 0);
        d->resets++;
        sfr_reset(d);
        return 0x5000;
    default:
        fail(d, "unbekannter Befehl", pc);
    }
    return nx;
}
static int irq_pending(Dev *d) {
    int best = -1, bl = d->ipl;
    if (d->cyc < d->disi_until)
        return -1;
    for (int w = 0; w < 2; w++) {
        u16 f = rd16(d, 0x84 + 2 * w) & rd16(d, 0x94 + 2 * w);
        while (f) {
            int n = __builtin_ctz(f);
            f &= f - 1;
            int q = n + 16 * w, l = d->m[0xa4 + q / 2] >> (q & 1 ? 4 : 0) & 7;
            if (l > bl) {
                bl = l;
                best = q;
            }
        }
    }
    return best;
}
/* Laeuft bis Takt 'until', bis ein Modul-Frame fertig ist (Rueckgabe 1), bis PC = brk (2), Sprung in den Bootloader (3) oder Fehler (-1). */
int dev_run(Dev *d, u64 until) {
    d->limit = until;
    d->frame_len = 0;
    next_event(d);
    while (!d->halted) {
        if (d->cyc >= d->idle_until) {
            service(d);
            if (d->cyc >= until)
                return 0;
        }
        int q = irq_pending(d);
        if (q >= 0) {
            push(d, d->pc & 0xffff);
            push(d, (u16)((d->ipl << 5 | d->N << 3 | d->V << 2 | d->Z << 1 | d->C) << 8 | d->pc >> 16));
            d->ipl = d->m[0xa4 + q / 2] >> (q & 1 ? 4 : 0) & 7;
            d->pc = q == 7 || q == 8 ? 0x5014 + 4 * q
                    : q == 11        ? 0x5040
                    : q == 19        ? 0x5058
                    : q == 20        ? 0x505c
                    : q == 27        ? 0x5068
                    : q == 30        ? 0x5074
                                     : 0x5010;
            d->latacc += d->lat256;
            d->cyc += d->latacc >> 8;
            d->latacc &= 255;
            d->irq_cnt[q]++;
            if (d->depth < 31)
                d->irq_stack[d->depth++] = q;
            d->last_dst = -1;
        }
        if (d->pc == 0x200) {
            lg(d, L_RESET, 0x200, 0);
            d->halted = 1;
            return 3;
        } /* Uebergabe an den Bootloader */
        if (d->pc >= 2 * WORDS || d->pc < 0x5000) {
            fail(d, "Sprung aus der Anwendung", d->pc);
            break;
        }
        u64 c0 = d->cyc;
        int dep = d->depth, who = dep ? d->irq_stack[dep - 1] : -1;
        u32 pc = d->pc;
        d->nins++;
        newdst = -1;
        const Ins *I = &d->ins[pc >> 1];
        d->pc = step(d, I, pc);
        d->last_dst = newdst;
        if (who >= 0)
            d->irq_cyc[who] += d->cyc - c0;
        else
            d->main_cyc += d->cyc - c0;
        d->pcprof[pc >> 1] += 1;
        if (I->op == BRAC || (I->op >= BTSS && I->op <= CPSLT))
            d->zweig[pc >> 1] |= d->pc == pc + I->len ? 1 : 2;
        if (d->frame_len && d->stop_on_frame)
            return 1;
        if (d->pc == d->brk) {
            d->bphits++;
            return 2;
        }
    }
    return -1;
}

Dev *dev_new(const u32 *prog, const Ins *ins, u32 seed) {
    Dev *d = calloc(1, sizeof *d);
    memcpy(d->prog, prog, sizeof d->prog);
    d->ins = ins;
    d->flash = malloc(0x400000);
    memset(d->flash, 0xff, 0x400000);
    d->stop_on_frame = 1;
    d->brk = ~0u;
    d->contrast = 0x80;
    d->fl_loesch = 40000;
    d->lat256 = IRQ_LAT * 256;
    for (int i = 0x800; i < 0x4800; i++) {
        seed = seed * 1103515245u + 12345u;
        d->m[i] = seed >> 16;
    } /* RAM nach dem Einschalten: beliebig */
    sfr_reset(d);
    d->dbusy = 0;
    return d;
}
/* Kopie des ganzen Zustands, ohne Protokoll */
Dev *dev_clone(const Dev *q) {
    Dev *d = malloc(sizeof *d);
    *d = *q;
    d->flash = malloc(0x400000);
    memcpy(d->flash, q->flash, 0x400000);
    d->log = 0;
    d->ln = d->lcap = 0;
    d->evn -= d->evp;
    d->evp = 0;
    d->evcap = d->evn + 64;
    d->ev = malloc(d->evcap * sizeof(Ev));
    memcpy(d->ev, q->ev + q->evp, d->evn * sizeof(Ev));
    d->mtn -= d->mtp;
    d->mtp = 0;
    d->mcap = d->mtn + 256;
    d->mtx = malloc(d->mcap);
    if (d->mtn)
        memcpy(d->mtx, q->mtx + q->mtp, d->mtn);
    return d;
}
void dev_free(Dev *d) {
    free(d->flash);
    free(d->log);
    free(d->ev);
    free(d->mtx);
    free(d);
}
void dev_queue(Dev *d, const u8 *p, int n) {
    if (d->mtp == d->mtn)
        d->mtp = d->mtn = 0;
    if (d->mtn + n > d->mcap) {
        d->mcap = d->mtn + n + 4096;
        d->mtx = realloc(d->mtx, d->mcap);
    }
    memcpy(d->mtx + d->mtn, p, n);
    d->mtn += n;
}
int dev_queued(Dev *d) { return d->mtn - d->mtp; }
void dev_event(Dev *d, u64 t, int what, int v) /* Zeitpunkte sortiert halten */
{
    if (d->evn == d->evcap) {
        d->evcap = d->evcap ? 2 * d->evcap : 1024;
        d->ev = realloc(d->ev, d->evcap * sizeof(Ev));
    }
    int i = d->evn++;
    while (i > d->evp && d->ev[i - 1].t > t) {
        d->ev[i] = d->ev[i - 1];
        i--;
    }
    d->ev[i] = (Ev){t, what, v};
}
u64 dev_cyc(Dev *d) { return d->cyc; }
u32 dev_pc(Dev *d) { return d->pc; }
u8 *dev_mem(Dev *d) { return d->m; }
u8 *dev_flash(Dev *d) { return d->flash; }
u8 *dev_gram(Dev *d) {
    bild(d);
    return &d->fertig[0][0];
}
u8 *dev_touch(Dev *d) { return d->touch; }
u8 *dev_rtc(Dev *d) { return d->rtc; }
u8 *dev_amp(Dev *d) { return &d->amp[0][0]; }
u16 *dev_dsp(Dev *d) { return d->dreg; }
u16 *dev_pin(Dev *d) { return d->pin; }
const char *dev_err(Dev *d) { return d->err; }
int dev_frame(Dev *d, u8 *p) {
    memcpy(p, d->frame, d->frame_len);
    return d->frame_len;
}
int dev_logn(Dev *d) { return d->ln; }
Log *dev_log(Dev *d) { return d->log; }
void dev_set(Dev *d, int what, u32 v) {
    switch (what) {
    case 0:
        d->brk = v;
        break;
    case 1:
        d->nak = v;
        break;
    case 2:
        d->dsp_dead = v;
        break;
    case 3:
        d->lat256 = v;
        break;
    case 4:
        d->fl_loesch = (u64)v * 4000;
        break; /* Interrupt-Eintritt in 1/256 Takten: verstellt das Tempo des Hauptprogramms */
    }
}
u64 dev_stat(Dev *d, int i) {
    return i < 64     ? d->irq_cnt[i]
           : i < 128  ? d->irq_cyc[i - 64]
           : i == 128 ? d->main_cyc
           : i == 129 ? d->sp_max
           : i == 130 ? (u64)d->resets
           : i == 131 ? d->u_ovr
           : i == 132 ? (u64)d->oled_on
           : i == 133 ? d->contrast
                      : d->nins;
}
u32 *dev_prof(Dev *d) { return d->pcprof; }
u8 *dev_zweig(Dev *d) { return d->zweig; }
void dev_nolog(Dev *d) { d->ln = 0; }
/* Durchlaufene Befehle (Bit 0) und Zweige (Bit 1 gerade weiter, Bit 2 gesprungen), die in g noch fehlen; merke: dort eintragen */
int dev_neu(Dev *d, u8 *g, int merke) {
    int n = 0;
    for (int i = 0x778c / 2; i < 0x28f9e / 2; i++) {
        u8 b = d->pcprof[i] ? 1 | d->zweig[i] << 1 : 0, x = b & ~g[i];
        if (x) {
            n += __builtin_popcount(x);
            if (merke)
                g[i] |= x;
        }
    }
    return n;
}
/* ---- Einzelne Funktion aufrufen (gezielt.py) ----------------------------------------------------------------------- */
void dev_abbild(Dev *d, const u32 *prog, const Ins *ins) {
    memcpy(d->prog, prog, sizeof d->prog);
    d->ins = ins;
    memset(d->pcprof, 0, sizeof d->pcprof);
    memset(d->zweig, 0, sizeof d->zweig);
}
/* Funktion ab pc mit W0..W7 = w ohne Interrupts bis zur Rueckkehr ausfuehren; 2 = zurueck, 0 = Takte verbraucht, -1 = Fehler */
int dev_ruf(Dev *d, u32 pc, const u16 *w, u64 takte) {
    memcpy(d->W, w, 16);
    d->W[14] = 0x4400;
    d->W[15] = 0x4400;
    d->ipl = 7;
    d->pc = 0x5002;
    push(d, 0x5002);
    push(d, 0);
    d->pc = pc;
    d->brk = 0x5002;
    d->stop_on_frame = 0;
    d->depth = 0;
    d->last_dst = -1;
    int r = dev_run(d, d->cyc + takte);
    d->brk = ~0u;
    return r;
}
u16 dev_w(Dev *d, int i) { return d->W[i]; }
void dev_modul(Dev *d, int (*f)(int)) {
    d->modul = f;
    d->stop_on_frame = 0;
}
u32 dev_prog(Dev *d, u32 pa) { return d->prog[pa >> 1]; }
