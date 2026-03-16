/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2018, 2020, 2024, 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <util/error_string.h>
#if defined(INTEGRITY)
#include <driver/display/imx8x/imx_be_dev.h>
#else
#include <driver/video/imx_be_dev.h>
#endif
#include "g2dExt.h"
#include "g2d_macros.h"
#include "g2d_allocator_int.h"

#define g2dFALSE                0
#define g2dTRUE                 1

#define BE_DEVICE               "BEDev"
#define BUFFER_NAME_LENGTH      32

typedef void *                  g2dPOINTER;

RESOURCE_IMPORT(BeIodHandle, BE_DEVICE);
RESOURCE_IMPORT(BufferPool0Handle, "BE_BUF0");
RESOURCE_IMPORT(BufferPool1Handle, "BE_BUF1");

struct g2d_buf_context
{
    MemoryRegion region;
    Value  buf_num;
};

static int g2d_allocator_open(struct g2d_allocator_options *const opts)
{
    return G2D_STATUS_OK;
}

static int g2d_allocator_close(int fd)
{
    (void)fd;
    return G2D_STATUS_OK;
}

static struct g2d_buf * g2d_buf_alloc(int devfd, int size, int cacheable)
{
    struct g2d_buf *buf = NULL;
    struct g2d_buf_context *bufctx = NULL;
    IODevice iodev = NULL;
    Value buf_num, max_size;
    int physicalAddress;
    void *virtualAddress = NULL;
    char buf_name[BUFFER_NAME_LENGTH];
    MemoryRegion bufferPool = NULLMemoryRegion;
    Error rc;

    iodev = (IODevice)TryToResolveResourceByName(BE_DEVICE);
    if (iodev == NULLIODevice) {
        g2d_printf("%s: function TryToResolveResourceByName failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(ResourceNotAvailable));
        return NULL;
    }
    if ((rc = ReadIODeviceRegister(iodev, IMX_BE_REG_GET_FREE_BUF, &buf_num)) != Success) {
        g2d_printf("%s: function ReadIODeviceRegister failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(rc));
        CloseIODevice(iodev);
        return NULL;
    }
    if ((rc = ReadIODeviceRegister(iodev, IMX_BE_REG_GET_BUF_MAX_SIZE, &max_size)) != Success) {
        g2d_printf("%s: function ReadIODeviceRegister failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(rc));
        CloseIODevice(iodev);
        return NULL;
    }
    if (size > max_size) {
        g2d_printf("%s: buffer size %d bytes is not supported. Maximal size is %lu bytes\n", __FUNCTION__, size, max_size);
        CloseIODevice(iodev);
        return NULL;
    }

    /* Get physical address from allocated memory in bsp */
    if ((rc = ReadIODeviceRegister(iodev, IMX_BE_REG_PADDR_BUF0 + buf_num, (Address *)&physicalAddress)) != Success) {
        g2d_printf("%s: function ReadIODeviceRegister failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(rc));
        CloseIODevice(iodev);
        return NULL;
    }
    CloseIODevice(iodev);

    buf = malloc(sizeof(struct g2d_buf));
    if (!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail: %s\n", __FUNCTION__, strerror(errno));
        return NULL;
    }

    bufctx = malloc(sizeof(struct g2d_buf_context));
    if (!bufctx)
    {
        g2d_printf("%s: malloc g2d_buf_context fail: %s\n", __FUNCTION__, strerror(errno));
        free(buf);
        return NULL;
    }

    snprintf(buf_name, BUFFER_NAME_LENGTH, "BE_BUF%lu", (buf_num));
    bufferPool = (MemoryRegion)TryToResolveResourceByName(buf_name);
    if (bufferPool == NULLMemoryRegion) {
        free(bufctx);
        free(buf);
        return NULL;
    }
    /* Map virtual memory from the allocated memory */
    if (MapMemory(__ghs_VirtualMemoryRegionPool, bufferPool, &(bufctx->region), (Address *)&virtualAddress, NULL) != Success) {
        free(bufctx);
        free(buf);
        return NULL;
    }

    bufctx->buf_num = buf_num;
    buf->buf_handle = bufctx;
    buf->buf_vaddr = virtualAddress;
    buf->buf_paddr = physicalAddress;
    buf->buf_size = size;

    CloseMemoryRegion(bufferPool);

    return buf;
}

static int g2d_buf_free(int devfd, struct g2d_buf *buf)
{
    struct g2d_buf_context *bufctx = NULL;
    IODevice iodev = NULL;
    Error rc;

    if (!buf)
    {
        g2d_printf("%s: invalid g2d buffer !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    bufctx = (struct g2d_buf_context *)buf->buf_handle;
    if (!bufctx) {
        g2d_printf("%s: invalid g2d buffer context !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    /* Unmap virtual address */
    if ((rc = UnmapMemory( __ghs_VirtualMemoryRegionPool, bufctx->region)) != Success) {
        g2d_printf("%s: function UnmapMemory failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(rc));
    }
    /* Mark buffer as not used */
    iodev = (IODevice)TryToResolveResourceByName(BE_DEVICE);
    if (iodev == NULLIODevice) {
        g2d_printf("%s: function TryToResolveResourceByName failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(ResourceNotAvailable));
        CloseIODevice(iodev);
        return G2D_STATUS_FAIL;
    }
    if ((rc = WriteIODeviceRegister( iodev, IMX_BE_FREE_BUF, bufctx->buf_num)) != Success) {
        g2d_printf("%s: function WriteIODeviceRegister failed with code %d: %s\n", __FUNCTION__, rc, ErrorString(rc));
        CloseIODevice(iodev);
    }
    CloseIODevice(iodev);

    free(buf);
    free(bufctx);

    if (devfd) {
        close(devfd);
    }

    return G2D_STATUS_OK;
}

static struct g2d_buf * g2d_buf_alloc_from_fd(int devfd, int dmafd)
{
    (void) devfd;
    (void) dmafd;
    return NULL;
}

static struct g2d_allocator_interface g2d_allocator_interface_instance;

struct g2d_allocator_interface *g2d_allocator_interface_get_instance(void)
{
    g2d_allocator_interface_instance.open = g2d_allocator_open;
    g2d_allocator_interface_instance.close = g2d_allocator_close;
    g2d_allocator_interface_instance.alloc = g2d_buf_alloc;
    g2d_allocator_interface_instance.alloc_from_fd = g2d_buf_alloc_from_fd;
    g2d_allocator_interface_instance.free = g2d_buf_free;
    return &g2d_allocator_interface_instance;
}
