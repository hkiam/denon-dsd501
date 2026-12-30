// SPDX-License-Identifier: GPL-2.0
/*
 * MUSB on BridgeCo's Sulu, in the place of the kernel's own sulu-usb-hcd.
 *
 * sulu-usb-hcd takes no interrupt transfers and leaves out the data stage of control OUT, so no USB Bluetooth adapter
 * works with it. It is built in, but can be unbound. Its shutdown ends the USB session though, and a session started
 * after that comes up as a B-device (DEVCTL 0x99) until the next reboot. So the session must never end: sulu_take()
 * holds the block's clock and points the old driver at plain memory before it unbinds it, and nothing in this driver
 * writes DEVCTL without the session bit.
 */
#include <linux/device.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/string.h>
#include <linux/vmalloc.h>
#include <asm/io.h>

#include "musb_core.h"

#define SULU_USB_PHYS   0xb0000000
#define SULU_USB_IRQ    8
#define SULU_USB_GATE   8
#define SULU_USB_HWVERS 0x06bc
#define OLD_REGS        0xc0 /* in sulu-usb-hcd's struct usb_hcd: the registers, then their physical address */

extern int sulu_power_enable(unsigned int gate);

static int match(struct device *dev, void *name) { return !strcmp(dev->bus_id, name); }

int sulu_take(void) {
    struct device *dev = bus_find_device(&platform_bus_type, NULL, "sulu-usb-hcd.0", match);
    unsigned long flags;
    void __iomem *regs;
    void *dummy;
    u32 *old;
    u8 *hcd;
    int ret = -ENODEV;

    BUILD_BUG_ON(offsetof(struct usb_hcd, hcd_priv) != OLD_REGS);
    if (!dev)
        return -ENODEV;
    if (!dev->driver) { /* taken by an earlier load */
        ret = 0;
        goto out;
    }
    hcd = dev_get_drvdata(dev);
    if (!hcd)
        goto out;
    old = (u32 *)(hcd + OLD_REGS);
    regs = (void __iomem *)old[0];
    if (old[1] != SULU_USB_PHYS || !regs || musb_readw(regs, MUSB_HWVERS) != SULU_USB_HWVERS) {
        printk(KERN_ERR "musb_sulu: not the sulu-usb-hcd this knows\n");
        goto out;
    }
    if (musb_readb(regs, MUSB_DEVCTL) & MUSB_DEVCTL_BDEVICE)
        printk(KERN_WARNING "musb_sulu: the controller is a B-device: no host until a reboot\n");
    /* the old driver's remove gives this to iounmap in the registers' place; its pages stay allocated */
    dummy = vmalloc(2 * PAGE_SIZE);
    if (!dummy) {
        ret = -ENOMEM;
        goto out;
    }
    memset(dummy, 0, 2 * PAGE_SIZE);
    sulu_power_enable(SULU_USB_GATE); /* counted: remove's disable leaves the clock on */
    local_irq_save(flags);
    musb_writew(regs, MUSB_INTRTXE, 0);
    musb_writew(regs, MUSB_INTRRXE, 0);
    musb_writeb(regs, MUSB_INTRUSBE, 0);
    (void)musb_readw(regs, MUSB_INTRTX);
    (void)musb_readw(regs, MUSB_INTRRX);
    (void)musb_readb(regs, MUSB_INTRUSB);
    old[0] = (u32)dummy;
    local_irq_restore(flags);
    device_release_driver(dev);
    ret = 0;
out:
    put_device(dev);
    return ret;
}

static struct musb_hdrc_platform_data sulu_data = {
    .mode = MUSB_HOST,
    .multipoint = 1,
    .power = 250, /* 500 mA */
};

static struct resource sulu_resources[] = {
    {.start = SULU_USB_PHYS, .end = SULU_USB_PHYS + 0xfff, .flags = IORESOURCE_MEM},
    {.start = SULU_USB_IRQ, .end = SULU_USB_IRQ, .flags = IORESOURCE_IRQ},
};

static struct platform_device *sulu_device;

int sulu_device_add(void) {
    int ret = -ENOMEM;

    sulu_device = platform_device_alloc("musb_hdrc", -1);
    if (!sulu_device)
        return -ENOMEM;
    ret = platform_device_add_resources(sulu_device, sulu_resources, ARRAY_SIZE(sulu_resources));
    if (!ret)
        ret = platform_device_add_data(sulu_device, &sulu_data, sizeof(sulu_data));
    if (!ret)
        ret = platform_device_add(sulu_device);
    if (ret)
        platform_device_put(sulu_device);
    return ret;
}

void sulu_device_del(void) { platform_device_unregister(sulu_device); }

/* the socket's power is the PIC's */
static void sulu_set_vbus(struct musb *musb, int is_on) {}

void musb_platform_enable(struct musb *musb) {}
void musb_platform_disable(struct musb *musb) {}

int __init musb_platform_init(struct musb *musb) {
    musb->board_set_vbus = sulu_set_vbus;
    return 0;
}

int musb_platform_exit(struct musb *musb) { return 0; }
