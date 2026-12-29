// SPDX-License-Identifier: GPL-2.0
/*
 * A USB Bluetooth adapter as /dev/bthci0, for a Bluetooth stack in userspace (module/bt): the module's kernel has
 * neither Bluetooth nor usbfs. The file carries H4, the UART form of HCI: a type byte (1 command, 2 ACL data, 4 event),
 * then the packet. read() gives a stream of whole packets, write() takes one packet a call. SCO (telephony) isn't
 * there. One adapter, one opener. When the adapter goes, read() and write() say ENODEV.
 *
 * raw=1 (a test without an adapter): any device with an interrupt IN endpoint, a mouse or keyboard say, whose
 * reports come as they are, a length byte before each.
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/kref.h>
#include <linux/miscdevice.h>
#include <linux/mutex.h>
#include <linux/poll.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/usb.h>
#include <linux/wait.h>
#include <asm/uaccess.h>

#include "bthci.h"

#define RING       32768 /* a power of 2: ~0.5 s of A2DP */
#define PACKET_MAX 2048
#define BULK_URBS  2
#define BULK_SIZE  2048 /* a multiple of the endpoint's packet, so a transfer never overflows */
#define TX_TIMEOUT 1000 /* ms */

enum { H4_COMMAND = 1, H4_ACL = 2, H4_EVENT = 4 };

static int raw;
module_param(raw, int, 0444);
MODULE_PARM_DESC(raw, "take any device with an interrupt IN endpoint (a test)");

/* A packet put together from an endpoint's transfers */
struct packet {
    u8 type;
    unsigned int header, have;
    u8 data[PACKET_MAX];
};

struct bthci {
    struct kref ref;
    struct usb_device *udev;
    struct usb_interface *intf;
    unsigned int intr_pipe, bulk_in_pipe, bulk_out_pipe;
    int intr_interval;
    unsigned int intr_size;

    struct mutex lock; /* open, write, disconnect */
    int open, gone;

    struct urb *urbs[1 + BULK_URBS];
    void *bufs[1 + BULK_URBS];

    spinlock_t rx_lock; /* from here on */
    wait_queue_head_t rx_wait;
    unsigned int in, out; /* free running */
    unsigned long dropped;
    int error;
    struct packet event, acl;
    u8 ring[RING];
};

static DEFINE_MUTEX(the_lock);
static struct bthci *the;

static void bthci_free(struct kref *ref) {
    struct bthci *b = container_of(ref, struct bthci, ref);
    int i;

    for (i = 0; i < ARRAY_SIZE(b->urbs); i++) {
        usb_free_urb(b->urbs[i]);
        kfree(b->bufs[i]);
    }
    usb_put_dev(b->udev);
    kfree(b);
}

/* ---- what comes in ---- */

static void ring_put(struct bthci *b, const u8 *p, unsigned int n) {
    while (n--)
        b->ring[b->in++ % RING] = *p++;
}

/* A whole packet for the reader, or none of it */
static void packet_done(struct bthci *b, u8 first, const u8 *p, unsigned int n) {
    if (RING - (b->in - b->out) < n + 1) {
        if (!b->dropped++)
            printk(KERN_WARNING "bthci: nobody reads: packets dropped\n");
        return;
    }
    ring_put(b, &first, 1);
    ring_put(b, p, n);
    wake_up_interruptible(&b->rx_wait);
}

static void feed(struct bthci *b, struct packet *k, const u8 *p, unsigned int n) {
    while (n) {
        unsigned int want = k->header, take;

        if (k->have >= k->header) {
            want += k->type == H4_EVENT ? k->data[1] : k->data[2] | k->data[3] << 8;
            if (want > PACKET_MAX) {
                printk(KERN_WARNING "bthci: a packet of %u bytes: out of step, dropped\n", want);
                k->have = 0;
                return;
            }
        }
        take = min(want - k->have, n);
        memcpy(k->data + k->have, p, take);
        k->have += take;
        p += take;
        n -= take;
        if (k->have < k->header)
            return;
        want = k->header + (k->type == H4_EVENT ? k->data[1] : k->data[2] | k->data[3] << 8);
        if (k->have == want) {
            packet_done(b, k->type, k->data, want);
            k->have = 0;
        }
    }
}

static void rx_complete(struct urb *urb) {
    struct bthci *b = urb->context;
    unsigned long flags;
    int err;

    switch (urb->status) {
    case 0:
        break;
    case -ENOENT: /* killed */
    case -ECONNRESET:
    case -ESHUTDOWN:
    case -ENODEV:
        return;
    default: /* a bad transfer: what was there of its packet is lost */
        spin_lock_irqsave(&b->rx_lock, flags);
        (urb == b->urbs[0] ? &b->event : &b->acl)->have = 0;
        if (b->error++ < 5)
            printk(KERN_WARNING "bthci: transfer error %d\n", urb->status);
        if (b->error > 100 || urb->status == -EPIPE) { /* it is on its way out, or needs a new start */
            b->error = 1000;
            wake_up_interruptible(&b->rx_wait);
            spin_unlock_irqrestore(&b->rx_lock, flags);
            return;
        }
        spin_unlock_irqrestore(&b->rx_lock, flags);
        goto again;
    }
    spin_lock_irqsave(&b->rx_lock, flags);
    if (urb->actual_length)
        b->error = 0;
    if (raw)
        packet_done(b, urb->actual_length, urb->transfer_buffer, urb->actual_length);
    else
        feed(b, urb == b->urbs[0] ? &b->event : &b->acl, urb->transfer_buffer, urb->actual_length);
    spin_unlock_irqrestore(&b->rx_lock, flags);
again:
    err = usb_submit_urb(urb, GFP_ATOMIC);
    if (err && err != -EPERM && err != -ENODEV && err != -ESHUTDOWN) {
        printk(KERN_WARNING "bthci: resubmit: %d\n", err);
        spin_lock_irqsave(&b->rx_lock, flags);
        b->error = 1000;
        wake_up_interruptible(&b->rx_wait);
        spin_unlock_irqrestore(&b->rx_lock, flags);
    }
}

/* Broken for good: the opener should close, and open again */
static int bthci_state(struct bthci *b) { return b->gone ? -ENODEV : b->error >= 1000 ? -EIO : 0; }

/* ---- the file ---- */

static void stop(struct bthci *b) {
    int i;

    for (i = 0; i < ARRAY_SIZE(b->urbs); i++)
        if (b->urbs[i])
            usb_kill_urb(b->urbs[i]);
}

static int start(struct bthci *b) {
    int i, err;

    b->in = b->out = 0;
    b->dropped = b->error = 0;
    b->event.have = b->acl.have = 0;
    for (i = 0; i < ARRAY_SIZE(b->urbs); i++) {
        if (!b->urbs[i])
            continue;
        err = usb_submit_urb(b->urbs[i], GFP_KERNEL);
        if (err) {
            printk(KERN_WARNING "bthci: submit: %d\n", err);
            stop(b);
            return err;
        }
    }
    return 0;
}

static int bthci_open(struct inode *inode, struct file *file) {
    struct bthci *b;
    int err;

    mutex_lock(&the_lock);
    b = the;
    if (b)
        kref_get(&b->ref);
    mutex_unlock(&the_lock);
    if (!b)
        return -ENODEV;
    mutex_lock(&b->lock);
    err = b->gone ? -ENODEV : b->open ? -EBUSY : start(b);
    if (!err)
        b->open = 1;
    mutex_unlock(&b->lock);
    if (err)
        kref_put(&b->ref, bthci_free);
    else
        file->private_data = b;
    return err;
}

static int bthci_release(struct inode *inode, struct file *file) {
    struct bthci *b = file->private_data;

    mutex_lock(&b->lock);
    stop(b);
    b->open = 0;
    mutex_unlock(&b->lock);
    kref_put(&b->ref, bthci_free);
    return 0;
}

static ssize_t bthci_read(struct file *file, char __user *to, size_t n, loff_t *pos) {
    struct bthci *b = file->private_data;
    unsigned int have, at;
    int err;

    /* one reader (one opener): only `in` moves under our feet, and only forward */
    while (b->in == b->out) {
        err = bthci_state(b);
        if (err)
            return err;
        if (file->f_flags & O_NONBLOCK)
            return -EAGAIN;
        if (wait_event_interruptible(b->rx_wait, b->in != b->out || bthci_state(b)))
            return -ERESTARTSYS;
    }
    spin_lock_irq(&b->rx_lock);
    have = b->in - b->out;
    spin_unlock_irq(&b->rx_lock);
    at = b->out % RING;
    n = min_t(size_t, n, min(have, RING - at));
    if (copy_to_user(to, b->ring + at, n))
        return -EFAULT;
    spin_lock_irq(&b->rx_lock);
    b->out += n;
    spin_unlock_irq(&b->rx_lock);
    return n;
}

static ssize_t bthci_write(struct file *file, const char __user *from, size_t n, loff_t *pos) {
    struct bthci *b = file->private_data;
    int err, sent;
    u8 *p;

    if (raw || n < 4 || n > PACKET_MAX)
        return -EINVAL;
    p = kmalloc(n, GFP_KERNEL);
    if (!p)
        return -ENOMEM;
    err = -EFAULT;
    if (copy_from_user(p, from, n))
        goto out;
    mutex_lock(&b->lock);
    if (b->gone) {
        err = -ENODEV;
    } else if (p[0] == H4_COMMAND) {
        /* the buffer the HCD gets starts at a word */
        memmove(p, p + 1, n - 1);
        err = usb_control_msg(b->udev, usb_sndctrlpipe(b->udev, 0), 0, USB_TYPE_CLASS, 0, 0, p, n - 1, TX_TIMEOUT);
    } else if (p[0] == H4_ACL) {
        memmove(p, p + 1, n - 1);
        err = usb_bulk_msg(b->udev, b->bulk_out_pipe, p, n - 1, &sent, TX_TIMEOUT);
    } else {
        err = -EINVAL;
    }
    mutex_unlock(&b->lock);
    if (err >= 0)
        err = n;
out:
    kfree(p);
    return err;
}

static unsigned int bthci_poll(struct file *file, poll_table *wait) {
    struct bthci *b = file->private_data;
    unsigned int mask = POLLOUT | POLLWRNORM;

    poll_wait(file, &b->rx_wait, wait);
    if (b->in != b->out)
        mask |= POLLIN | POLLRDNORM;
    if (bthci_state(b))
        mask |= POLLIN | POLLERR | POLLHUP;
    return mask;
}

static int bthci_ioctl(struct inode *inode, struct file *file, unsigned int cmd, unsigned long arg) {
    struct bthci *b = file->private_data;
    __u16 id[2];

    if (cmd != BTHCI_ID)
        return -ENOTTY;
    id[0] = le16_to_cpu(b->udev->descriptor.idVendor);
    id[1] = le16_to_cpu(b->udev->descriptor.idProduct);
    return copy_to_user((void __user *)arg, id, sizeof(id)) ? -EFAULT : 0;
}

static const struct file_operations bthci_fops = {
    .owner = THIS_MODULE,
    .open = bthci_open,
    .release = bthci_release,
    .read = bthci_read,
    .write = bthci_write,
    .poll = bthci_poll,
    .ioctl = bthci_ioctl,
};

static struct miscdevice bthci_misc = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "bthci0",
    .fops = &bthci_fops,
};

/* ---- the adapter ---- */

static int bthci_probe(struct usb_interface *intf, const struct usb_device_id *id) {
    struct usb_host_interface *alt = intf->cur_altsetting;
    struct usb_endpoint_descriptor *intr = NULL, *bulk_in = NULL, *bulk_out = NULL;
    struct usb_device *udev = interface_to_usbdev(intf);
    struct bthci *b;
    int i, err = -ENOMEM;

    for (i = 0; i < alt->desc.bNumEndpoints; i++) {
        struct usb_endpoint_descriptor *e = &alt->endpoint[i].desc;

        if (usb_endpoint_is_int_in(e) && !intr)
            intr = e;
        else if (usb_endpoint_is_bulk_in(e) && !bulk_in)
            bulk_in = e;
        else if (usb_endpoint_is_bulk_out(e) && !bulk_out)
            bulk_out = e;
    }
    if (!intr || (!raw && (id->driver_info || !bulk_in || !bulk_out)))
        return -ENODEV; /* the SCO interface, or not a Bluetooth adapter */

    b = kzalloc(sizeof(*b), GFP_KERNEL);
    if (!b)
        return -ENOMEM;
    kref_init(&b->ref);
    mutex_init(&b->lock);
    spin_lock_init(&b->rx_lock);
    init_waitqueue_head(&b->rx_wait);
    b->udev = usb_get_dev(udev);
    b->intf = intf;
    b->event.type = H4_EVENT;
    b->event.header = 2;
    b->acl.type = H4_ACL;
    b->acl.header = 4;
    b->intr_pipe = usb_rcvintpipe(udev, intr->bEndpointAddress);
    b->intr_size = le16_to_cpu(intr->wMaxPacketSize) & 0x7ff;
    b->intr_interval = intr->bInterval;
    for (i = 0; i < (raw ? 1 : ARRAY_SIZE(b->urbs)); i++) {
        unsigned int size = i ? BULK_SIZE : b->intr_size;

        b->urbs[i] = usb_alloc_urb(0, GFP_KERNEL);
        b->bufs[i] = kmalloc(size, GFP_KERNEL);
        if (!b->urbs[i] || !b->bufs[i])
            goto fail;
        if (i) {
            b->bulk_in_pipe = usb_rcvbulkpipe(udev, bulk_in->bEndpointAddress);
            b->bulk_out_pipe = usb_sndbulkpipe(udev, bulk_out->bEndpointAddress);
            usb_fill_bulk_urb(b->urbs[i], udev, b->bulk_in_pipe, b->bufs[i], size, rx_complete, b);
        } else {
            usb_fill_int_urb(b->urbs[i], udev, b->intr_pipe, b->bufs[i], size, rx_complete, b, b->intr_interval);
        }
    }

    mutex_lock(&the_lock);
    if (the) {
        mutex_unlock(&the_lock);
        printk(KERN_INFO "bthci: a second adapter: not used\n");
        err = -EBUSY;
        goto fail;
    }
    the = b;
    mutex_unlock(&the_lock);
    usb_set_intfdata(intf, b);
    err = misc_register(&bthci_misc);
    if (err) {
        mutex_lock(&the_lock);
        the = NULL;
        mutex_unlock(&the_lock);
        usb_set_intfdata(intf, NULL);
        goto fail;
    }
    printk(KERN_INFO "bthci: %04x:%04x is /dev/bthci0 (interrupt IN: %u bytes every %d)\n",
           le16_to_cpu(udev->descriptor.idVendor), le16_to_cpu(udev->descriptor.idProduct), b->intr_size,
           b->intr_interval);
    return 0;
fail:
    kref_put(&b->ref, bthci_free);
    return err;
}

static void bthci_disconnect(struct usb_interface *intf) {
    struct bthci *b = usb_get_intfdata(intf);

    misc_deregister(&bthci_misc);
    usb_set_intfdata(intf, NULL);
    mutex_lock(&the_lock);
    the = NULL;
    mutex_unlock(&the_lock);
    b->gone = 1; /* a write under way ends by itself: the device's transfers fail */
    mutex_lock(&b->lock);
    stop(b);
    mutex_unlock(&b->lock);
    wake_up_interruptible(&b->rx_wait);
    printk(KERN_INFO "bthci: gone\n");
    kref_put(&b->ref, bthci_free);
}

static const struct usb_device_id bthci_ids[] = {
    {USB_DEVICE_INFO(USB_CLASS_WIRELESS_CONTROLLER, 1, 1)},
    {USB_INTERFACE_INFO(USB_CLASS_WIRELESS_CONTROLLER, 1, 1)},
    {USB_INTERFACE_INFO(USB_CLASS_HID, 1, 1), .driver_info = 1}, /* only with raw=1 */
    {USB_INTERFACE_INFO(USB_CLASS_HID, 1, 2), .driver_info = 1},
    {USB_INTERFACE_INFO(USB_CLASS_HID, 0, 0), .driver_info = 1},
    {}};
MODULE_DEVICE_TABLE(usb, bthci_ids);

static struct usb_driver bthci_driver = {
    .name = "bthci",
    .probe = bthci_probe,
    .disconnect = bthci_disconnect,
    .id_table = bthci_ids,
};

static int __init bthci_init(void) { return usb_register(&bthci_driver); }

static void __exit bthci_exit(void) { usb_deregister(&bthci_driver); }

module_init(bthci_init);
module_exit(bthci_exit);
MODULE_DESCRIPTION("USB Bluetooth adapter as an H4 stream (/dev/bthci0)");
MODULE_LICENSE("GPL");
