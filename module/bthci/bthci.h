/* SPDX-License-Identifier: GPL-2.0 WITH Linux-syscall-note */
#ifndef BTHCI_H
#define BTHCI_H

#include <linux/ioctl.h>
#include <linux/types.h>

/* The adapter's USB vendor and product */
#define BTHCI_ID _IOR('b', 0x71, __u16[2])

#endif
