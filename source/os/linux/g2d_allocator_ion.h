/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2017, 2018 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_ALLOCATOR_H
#define G2D_ALLOCATOR_H

#include <linux/ion.h>
#include <linux/version.h>

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4, 14, 0)
#ifndef ANDROID
typedef void * ion_user_handle_t;
#endif
#endif

struct ion_buf {
    unsigned long       paddr;
    void                *vaddr;
    int                 size;
#ifdef ANDROID
    void               *handle;
#else
    ion_user_handle_t   handle;
#endif
    int                 dmafd;
};

#endif
