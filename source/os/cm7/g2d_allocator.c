/*
*  Copyright 2024-2025 NXP
*
*  SPDX-License-Identifier: BSD-3-Clauses
*
*  g2d_allocator.c
*  buffer allocation for bare-metal CM7
*
*/

#include <stdlib.h>
#include "g2dExt.h"
#include "g2d_allocator_int.h"
#include "g2d_macros.h"

static int g2d_buf_free(int devfd, struct g2d_buf *buf)
{
    (void)devfd;

    if (buf && buf->buf_paddr != 0) 
    {
        free((void *)buf->buf_paddr);
        buf->buf_paddr = 0;
    } 
    else {
        g2d_printf("%s: Physical address not found or g2d_buf is NULL\n", __FUNCTION__);
    }

    if (buf) {
        free(buf);
        buf = NULL;
    }

    return G2D_STATUS_OK;
}

static struct g2d_buf *g2d_buf_alloc(int devfd, int size, int cacheable)
{
    (void)devfd;

    struct g2d_buf* buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if (!buf) {
        g2d_printf("malloc g2d_buf structure failed! (size = %d)\n", (int)sizeof(struct g2d_buf));
        return NULL;
    }

    void *memory = malloc(size);
    if (!memory) {
        g2d_printf("malloc g2d_buf memory failed! (size = %d)\n", size);
        free(buf);
        return NULL;
    }

    buf->buf_handle = NULL;
    buf->buf_paddr = (unsigned int)memory;
    buf->buf_vaddr = memory;
    buf->buf_size = size;

    if (buf->buf_paddr > 0xFFFFFFFF) {
        g2d_printf("%s: Physical address is beyond 4G range, addr = %X, size = %d\n",
                __FUNCTION__, buf->buf_paddr, buf->buf_size);
        g2d_buf_free(devfd, buf);
        return NULL;
    }
    return buf;
}

static struct g2d_buf *g2d_buf_alloc_from_fd(int devfd, int fd)
{
    (void)devfd;
    (void)fd;
    return NULL;
}

static int g2d_buf_export_fd_stub(int devfd, struct g2d_buf *buf)
{
    (void)devfd;
    (void)buf;
    return -1;
}

static struct g2d_buf *g2d_buf_alloc_from_virt_addr(int devfd, void *vaddr, int size)
{
    (void)devfd;
    (void)vaddr;
    (void)size;
    return NULL;
}

static int g2d_buf_is_cacheable(int devfd, struct g2d_buf *buf)
{
    (void)devfd;
    (void)buf;
    return -1;
}

static int g2d_allocator_open(struct g2d_allocator_options *options)
{
    (void)options;
    return -1;
}

static int g2d_allocator_close(int devfd)
{
    (void)devfd;
    return -1;
}

struct g2d_allocator_interface g2d_allocator_interface_instance = 
{
    .devfd                = -1,
    .open                 = g2d_allocator_open,
    .close                = g2d_allocator_close,
    .alloc                = g2d_buf_alloc,
    .alloc_from_fd        = g2d_buf_alloc_from_fd,
    .export_fd            = g2d_buf_export_fd_stub,
    .alloc_from_virt_addr = g2d_buf_alloc_from_virt_addr,
    .free                 = g2d_buf_free,
    .is_cacheable         = g2d_buf_is_cacheable,
};

struct g2d_allocator_interface *g2d_allocator_interface_get_instance() {
    return &g2d_allocator_interface_instance;
}