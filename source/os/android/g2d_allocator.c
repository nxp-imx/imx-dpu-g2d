/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2020 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <fcntl.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <g2dExt.h>
#include "g2d_macros.h"
#include "g2d_allocator_int.h"

#define g2dONERROR(ret)  \
    do \
    { \
        if (ret < 0) \
        { \
            printf( \
                "g2dONERROR: ret=%d @ %s(%d)", \
                ret, __FUNCTION__, __LINE__); \
            goto OnError; \
        } \
    } \
    while (0)

#define PAGE_ALIGN(x) (((x) + 4095) & ~4095)

/* ------------------------
 * g2d_ion
 * ------------------------
 */
const char *dev_ion = "/dev/ion";

static int
g2d_ion_alloc(int fd, size_t len, size_t align, unsigned int heap_mask,
    unsigned int flags, ion_user_handle_t *handle)
{
    int ret;
    struct ion_allocation_data data = {
        .len = len,
        .align = align,
        .heap_id_mask = heap_mask,
        .flags = flags,
    };

    if (handle == NULL)
        return G2D_STATUS_FAIL;

    ret = ioctl(fd, ION_IOC_ALLOC, &data);
    g2dONERROR(ret);

    *handle = data.handle;

OnError:
    return ret;
}

static int
g2d_ion_free(int fd, ion_user_handle_t handle)
{
    int ret;
    struct ion_handle_data data = {
        .handle = handle,
    };

    ret = ioctl(fd, ION_IOC_FREE, &data);
    g2dONERROR(ret);

OnError:
    return ret;
}

static int
g2d_ion_map(int fd, ion_user_handle_t handle, size_t length, off_t offset,
    unsigned int **ptr, int *map_fd)
{
    int ret;
    unsigned int *tmp_ptr;
    struct ion_fd_data data = {
        .handle = handle,
    };

    if (map_fd == NULL || ptr == NULL)
        return G2D_STATUS_FAIL;

    ret = ioctl(fd, ION_IOC_MAP, &data);
    g2dONERROR(ret);

    if (data.fd < 0) {
        printf("ioctl ION_IOC_MAP returned fd is negative!\n");
        return G2D_STATUS_FAIL;
    }

    tmp_ptr = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, data.fd, offset);
    if (tmp_ptr == MAP_FAILED) {
        printf("mmap failed: %s\n", strerror(errno));
        return -errno;
    }

    *map_fd = data.fd;
    *ptr = tmp_ptr;

OnError:
    return ret;
}

static int
g2d_ion_phys(int fd, ion_user_handle_t handle, unsigned long *paddr)
{
    int ret;
    struct ion_phys_data data = {
        .handle = handle,
        .phys   = 0,
    };

    struct ion_custom_data custom = {
         .cmd = ION_IOC_PHYS,
         .arg = (uintptr_t)&data,
    };

    ret = ioctl(fd, ION_IOC_CUSTOM, &custom);
    g2dONERROR(ret);

    *paddr = data.phys;

OnError:
    return ret;
}

static int
g2d_ion_phys_dma(int fd, int dmafd, unsigned long *paddr, size_t *size)
{
    int ret;
    struct ion_phys_dma_data data = {
        .phys   = 0,
        .size   = 0,
        .dmafd  = dmafd,
    };

    struct ion_custom_data custom = {
        .cmd = ION_IOC_PHYS_DMA,
        .arg = (uintptr_t)&data,
    };

    ret = ioctl(fd, ION_IOC_CUSTOM, &custom);
    g2dONERROR(ret);

    *paddr = data.phys;
    *size  = data.size;

OnError:
    return ret;
}

/* -----------------------
 * g2d_allocator
 * -----------------------
 */
static int
g2d_allocator_open(struct g2d_allocator_options *const opts)
{
    int fd = open(dev_ion, O_RDWR);
    if(fd < 0)
    {
        printf("open %s failed!\n", dev_ion);
        return -errno;
    }

    return fd;
}

static int
g2d_allocator_close(int fd)
{
    int ret = G2D_STATUS_OK;

    if(fd > 0) {
        ret = close(fd);
        if(ret < 0)
            return -errno;
        return ret;
    }

    return G2D_STATUS_FAIL;
}

static struct ion_buf *
g2d_allocator_alloc(int fd, int size)
{
    int dmafd = -1;
    unsigned int *ptr = NULL;
    unsigned long phyAddr = 0;
    int ionSize = PAGE_ALIGN(size);
    ion_user_handle_t ionHandle = 0;

    int32_t err = g2d_ion_alloc(fd, ionSize, 8, 1<<ION_CMA_HEAP_ID, 0, &ionHandle);
    if (err) {
        printf("g2d_ion_alloc failed.\n");
        return NULL;
    }

    err = g2d_ion_map(fd, ionHandle, ionSize, 0, &ptr, &dmafd);
    if(err) {
        printf("g2d_ion_map failed.\n");
        goto err0;
    }

    err = g2d_ion_phys(fd, ionHandle, &phyAddr);
    if(err) {
        printf("g2d_ion_phys failed.\n");
        goto err0;
    }

    struct ion_buf *ion_buf_ptr = (struct ion_buf *)calloc(1, sizeof(struct ion_buf));
    if(ion_buf_ptr == NULL)
    {
        printf("failed to alloc ion_buf\n");
        return NULL;
    }
    ion_buf_ptr->paddr  = phyAddr;
    ion_buf_ptr->vaddr  = (void *)ptr;
    ion_buf_ptr->size   = ionSize;
    ion_buf_ptr->handle = ionHandle;
    ion_buf_ptr->dmafd    = dmafd;

    return ion_buf_ptr;

err0:
    g2d_ion_free(fd, ionHandle);
    if(ptr != MAP_FAILED) {
        munmap(ptr, ionSize);
    }
    if(fd > 0) {
        close(fd);
    }
    return NULL;
}

static void
g2d_allocator_free(int fd, struct ion_buf * ion_buf_ptr)
{
    if(fd < 0 || !ion_buf_ptr) {
        return;
    }

    if(ion_buf_ptr->handle)
    {
        ion_user_handle_t ionHandle = ion_buf_ptr->handle;
        munmap(ion_buf_ptr->vaddr, ion_buf_ptr->size);
        close(ion_buf_ptr->dmafd);

        g2d_ion_free(fd, ionHandle);
    }

    free(ion_buf_ptr);
}

static struct ion_buf *
g2d_allocator_import(int fd, int dmafd)
{
    unsigned long phyAddr = 0;
    size_t size = 0;

    if(fd < 0 || dmafd < 0)
        return NULL;

    int32_t err = g2d_ion_phys_dma(fd, dmafd, &phyAddr, &size);
    if(err) {
        printf("g2d_ion_phys_dma failed.\n");
        return NULL;
    }

    struct ion_buf *ion_buf_ptr = (struct ion_buf *)calloc(1, sizeof(struct ion_buf));
    if(ion_buf_ptr == NULL)
    {
        printf("failed to alloc ion_buf\n");
        return NULL;
    }
    ion_buf_ptr->paddr  = phyAddr;
    ion_buf_ptr->dmafd  = dmafd;
    ion_buf_ptr->size   = size;

    return ion_buf_ptr;
}

struct g2d_buf * g2d_buf_alloc_from_fd(int devfd, int dmafd) {
    struct ion_buf * ion_buf_ptr = NULL;
    struct g2d_buf *buf = NULL;

    ion_buf_ptr = g2d_allocator_import(devfd, dmafd);


    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        return NULL;
    }

    if(ion_buf_ptr->paddr & 0xffffffff00000000)
    {
        printf("!!! %s, physical address is beyond 4G range, paddr = %p, vaddr = %p, size = %d !!!\n",
                __FUNCTION__, (void *)ion_buf_ptr->paddr, ion_buf_ptr->vaddr, ion_buf_ptr->size);
        return NULL;
    }

    buf->buf_paddr = ion_buf_ptr->paddr;
    buf->buf_vaddr = ion_buf_ptr->vaddr;
    buf->buf_size  = ion_buf_ptr->size;
    buf->buf_handle = (void *)ion_buf_ptr;

    return buf;
}

struct g2d_buf * g2d_buf_alloc(int devfd, int size, int cacheable) {
    struct ion_buf * ion_buf_ptr = NULL;
    struct g2d_buf *buf = NULL;
    cacheable = 0;

    ion_buf_ptr = g2d_allocator_alloc(devfd, size);

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        return NULL;
    }

    if(ion_buf_ptr->paddr & 0xffffffff00000000)
    {
        printf("!!! %s, physical address is beyond 4G range, paddr = %p, vaddr = %p, size = %d !!!\n",
                __FUNCTION__, (void *)ion_buf_ptr->paddr, ion_buf_ptr->vaddr, ion_buf_ptr->size);
        return NULL;
    }

    buf->buf_paddr = ion_buf_ptr->paddr;
    buf->buf_vaddr = ion_buf_ptr->vaddr;
    buf->buf_size  = ion_buf_ptr->size;
    buf->buf_handle = (void *)ion_buf_ptr;

    return buf;
}

int g2d_buf_free(int devfd, struct g2d_buf *buf)
{
    struct ion_buf * ion_buf_ptr = NULL;

    if(!buf || !buf->buf_handle)
    {
        g2d_printf("%s: invalid g2d buf handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    ion_buf_ptr = (struct ion_buf *)buf->buf_handle;
    g2d_allocator_free(devfd, ion_buf_ptr);

    free(buf);

    return G2D_STATUS_OK;
}

struct g2d_allocator_interface g2d_allocator_interface_instance = {
    .devfd          = -1,

    .open           = g2d_allocator_open,
    .close          = g2d_allocator_close,
    .alloc          = g2d_buf_alloc,
    .alloc_from_fd  = g2d_buf_alloc_from_fd,
    .free           = g2d_buf_free,
};

struct g2d_allocator_interface *g2d_allocator_interface_get_instance()
{
    return &g2d_allocator_interface_instance;
}
