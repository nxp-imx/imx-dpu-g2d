/*
 *  Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 *  Copyright 2023-2024 NXP
 *
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <errno.h>
#include <fcntl.h>
#include <KHR/khronos_utils.h>
#include <limits.h>
#include <stdbool.h>
#include <time.h>
#include <string.h>
#include "g2dExt.h"
#include "g2d_macros.h"
#include "g2d_allocator_int.h"

#define g2dFALSE                0
#define g2dTRUE                 1

typedef void *                  g2dPOINTER;

struct g2d_buf_context
{
    void *handle;
    int  cacheable;
    g2d_phys_addr_t physical;
};

#ifndef G2D_DEFAULT_POOL_NAME
#define G2D_DEFAULT_POOL_NAME "/sysram"
#endif

static int g2d_allocator_open(struct g2d_allocator_options *const opts)
{
    char val[_POSIX_PATH_MAX] = { 0 };

    /* Set g2d_buf cache size limit */
    const int rc1 = __khrGetDeviceConfigValue(1, "g2d-temp-buffer-limit", val, sizeof(val));
    if (rc1 == EOK) {
        char *endptr = NULL;
        errno = 0;
        double tbl = strtod(val, &endptr);
        if (errno) {
            g2d_printf("could not parse g2d-temp-buffer-limit '%s'", val);
        } else if (endptr && endptr[0]) {
            g2d_printf("trailing '%s' at end of g2d-temp-buffer-limit '%s'", endptr, val);
        } else {
            opts->max_cache_size = tbl * 1024 * 1024;
        }
    }
    g2d_printf("g2d-temp-buffer-limit set to %g MiB (%zu bytes)", (double)opts->max_cache_size / (1024 * 1024.0), opts->max_cache_size);

    /* Set g2d_buf cache preallocated buffers */
    const int rc2 = __khrGetDeviceConfigValue(1, "g2d-temp-buffer-sizes", val, sizeof(val));
    if (rc2 == EOK) {
        char *nextSize = val;
        size_t prealloc_count = 0;
        opts->preallocated_buffer_size_list = NULL;
        while (nextSize && nextSize[0]) {
            char *endptr = NULL;
            errno = 0;
            double tbl = strtod(nextSize, &endptr);
            if (errno) {
                g2d_printf("could not parse '%s' in g2d-temp-buffer-sizes '%s'", nextSize, val);
                break;
            }

            size_t new_size = tbl * 1024 * 1024;
            if (new_size == 0) {
                g2d_printf("request to preallocate buffer of size 0 ignored (found in '%s')", nextSize);
                continue;
            }

            nextSize = endptr;

            /* Grow the list, leaving space for 0 at the end */
            void *new_list = realloc(opts->preallocated_buffer_size_list, sizeof(size_t) * (prealloc_count + 2));
            /* Stop prealloc if we can't get the buffers */
            if (new_list == NULL) {
                g2d_printf("could not grow preallocated_buffer_size_list, stopped preallocating g2d_bufs");
                break;
            }
            opts->preallocated_buffer_size_list = new_list;
            opts->preallocated_buffer_size_list[prealloc_count] = new_size;
            ++prealloc_count;
        }
        if (opts->preallocated_buffer_size_list) {
            opts->preallocated_buffer_size_list[prealloc_count] = 0;
        }
    }

    /* Set POSIX typed memory name (doesn't need to propagate an option to caller) */
    const int rc = __khrGetDeviceConfigValue(1, "g2d-below4GPoolName", val, sizeof(val));
    if (rc == EOK) {
        g2d_printf("%s: g2d-below4GPoolName set to \"%s\"", __FUNCTION__, val);
    } else {
        const int rc2 = __khrGetDeviceConfigValue(1, "gpu-below4GPoolName", val, sizeof(val));
        if (rc2 == EOK) {
            g2d_printf("%s: gpu-below4GPoolName set to \"%s\"", __FUNCTION__, val);
        } else {
            const int rc3 = __khrGetDeviceConfigValue(1, "g2d-poolName", val, sizeof(val));
            if (rc3 == EOK) {
                g2d_printf("%s: gpu-poolName set to \"%s\"", __FUNCTION__, val);
            } else {
                strncpy(val, G2D_DEFAULT_POOL_NAME, sizeof(val) - 1);
            }
        }
    }

    const int below4Gfd = posix_typed_mem_open(val, O_RDWR, POSIX_TYPED_MEM_ALLOCATE_CONTIG);
    if (below4Gfd < 0) {
        g2d_printf("%s(): posix_typed_mem_open: %s", __FUNCTION__, strerror(errno));
        return G2D_STATUS_FAIL;
    }
    return below4Gfd;
}

static int g2d_allocator_close(int fd)
{
    close(fd);
    return G2D_STATUS_OK;
}

struct g2d_buf * g2d_buf_alloc(int devfd, int size, int cacheable)
{
    off64_t physAddr = 0;
    unsigned int *virtAddr = NULL;
    void *bufHandle= NULL;
    struct g2d_buf *buf = NULL;
    struct g2d_buf_context *bufctx = NULL;
    
    (void)cacheable;    /* Ignore function attributes */
    (void)devfd;

    virtAddr = mmap(0, size, PROT_READ|PROT_WRITE|PROT_NOCACHE, MAP_SHARED|MAP_NOINIT, devfd, 0);
    if( virtAddr == MAP_FAILED ) {
        g2d_printf("%s: mmap failed: %s", __FUNCTION__, strerror(errno));
        return NULL;
    }

    if (mem_offset64(virtAddr, NOFD, 1, &physAddr, 0) == -1) {
        g2d_printf("%s: cannot get physical address of g2d buffer !", __FUNCTION__);
        munmap(virtAddr, size);
        return NULL;
    }

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        munmap(virtAddr, size);
        return NULL;
    }

    bufctx = (struct g2d_buf_context *)malloc(sizeof(struct g2d_buf_context));
    if(!bufctx)
    {
        g2d_printf("%s: malloc g2d_buf_context fail !", __FUNCTION__);
        free(buf);
        munmap(virtAddr, size);
        return NULL;
    }

    bufctx->handle = (void*)bufHandle;
    bufctx->physical = (g2d_phys_addr_t)physAddr;

    buf->buf_handle = (void*)bufctx;
    buf->buf_vaddr = (void*)virtAddr;
    buf->buf_paddr = (g2d_phys_addr_t)physAddr;
    buf->buf_size = (int)size;

    return buf;
}

int g2d_buf_free(int devfd, struct g2d_buf *buf)
{
    int status = G2D_STATUS_OK;
    struct g2d_buf_context *bufctx = NULL;

    (void)devfd;    /* Ignore function attribute */
    if(!buf)
    {
        g2d_printf("%s: invalid g2d buffer !", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    bufctx = (struct g2d_buf_context *)buf->buf_handle;
    if (!bufctx) {
        g2d_printf("%s: invalid g2d buffer context !", __FUNCTION__);
    } else {
        free(bufctx);
    }

    if (buf->buf_vaddr != NULL) {
        status = munmap(buf->buf_vaddr, buf->buf_size);
        if(status != G2D_STATUS_OK)
        {
            g2d_printf("%s: unmap buffer virtual address failed !", __FUNCTION__);
        }
    }

    free(buf);

    return status;
}

struct g2d_buf * g2d_buf_alloc_from_fd(int devfd, int dmafd)
{
    (void) devfd;
    (void) dmafd;
    return NULL;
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
