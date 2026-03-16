/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_ALLOCATOR_H
#define G2D_ALLOCATOR_H

#include <linux/ion.h>

#define ION_CMA_HEAP_ID     0

struct ion_phys_data {
    ion_user_handle_t handle;
    unsigned long phys;
};

struct ion_phys_dma_data {
   unsigned long phys;
   size_t size;
   int dmafd;
};

#define ION_IOC_PHYS   _IOWR(ION_IOC_MAGIC, 7, struct ion_phys_data)
#define ION_IOC_PHYS_DMA   _IOWR(ION_IOC_MAGIC, 7, struct ion_phys_dma_data)

struct ion_buf {
    unsigned long       paddr;
    void                *vaddr;
    int                 size;
    ion_user_handle_t   handle;
    int                 dmafd;
};

#endif
