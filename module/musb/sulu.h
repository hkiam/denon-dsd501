/* SPDX-License-Identifier: GPL-2.0 */
/* The MUSB core as BridgeCo's Sulu (DM870) has it: EPINFO 0x77, RAMINFO 0x0b, no DMA channels. Kernel 2.6.24.7. */
#ifndef MUSB_SULU_H
#define MUSB_SULU_H

#define MUSB_SULU
#define CONFIG_USB_MUSB_HDRC_HCD 1
#define CONFIG_USB_MUSB_HOST     1
#define CONFIG_MUSB_PIO_ONLY     1

#define MUSB_C_NUM_EPS     ((u8)8)
#define MUSB_C_DYNFIFO_DEF 1
#define MUSB_C_RAM_BITS    11 /* 8 KB */

#include <linux/err.h>
#include <linux/clk.h>
/* Nokia's kernel has no clock API; the USB block's clock is sulu.c's business */
#define clk_get(dev, id) ((struct clk *)ERR_PTR(-ENODEV))
#define clk_put(clk)                                                                                                   \
    do {                                                                                                               \
    } while (0)
#define clk_enable(clk) 0
#define clk_disable(clk)                                                                                               \
    do {                                                                                                               \
    } while (0)

struct platform_device;
extern int sulu_take(void);
extern int sulu_device_add(void);
extern void sulu_device_del(void);

#endif
