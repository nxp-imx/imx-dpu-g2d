/*
 * Copyright 2021-2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#if defined(ENABLE_DMABUF_HEAP)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <g2dExt.h>
#include <linux/const.h>
#include <linux/dma-heap.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

//#include <linux/dma-buf.h>
//replace this with above when _PHYS ioctl was disable
#if defined(ANDROID)
#include <linux/dma-buf-imx.h>
#else
#include <imx/linux/dma-buf.h>
#endif

#include "g2d_allocator_int.h"
#include "g2d_macros.h"

/* to align the pointer to the (next) page boundary */
#define __PAGE_ALIGN(addr) __ALIGN(addr, __PAGE_SIZE)

#define __PAGE_SHIFT 12
#define __PAGE_SIZE (_AC(1, UL) << __PAGE_SHIFT)

#define __ALIGN(x, a) __ALIGN_MASK(x, (typeof(x))(a)-1)
#define __ALIGN_MASK(x, mask) (((x) + (mask)) & ~(mask))

#define DEVPATH "/dev/dma_heap"
#if defined(ANDROID)
#define HEAPNAME_CACHED "reserved"
#define HEAPNAME_UNCACHED "reserved-uncached"
#else
#define HEAPNAME_CACHED "linux,cma"
#define HEAPNAME_UNCACHED "linux,cma-uncached"
#endif

struct dma_buf {
    unsigned long       paddr;
    void                *vaddr;
    int                 size;
    void                *handle;
    int                 dmafd;
    bool                cacheable;
};

static int devfd_cached;

static int g2d_dev_open(int cacheable)
{
    int ret;
    int fd = -1;
    char device[256];

    if (cacheable)
        ret = snprintf(device, 256, "%s/%s", DEVPATH, HEAPNAME_CACHED);
    else
        ret = snprintf(device, 256, "%s/%s", DEVPATH, HEAPNAME_UNCACHED);

    if (ret < 0) {
        g2d_printf("%s: snprintf failed\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    fd = open(device, O_RDWR);
    if (fd < 0) {
        g2d_printf("%s: open %s failed, %s\n", __FUNCTION__, device,
                   strerror(errno));
        return G2D_STATUS_FAIL;
    }

    return fd;
}

static int g2d_allocator_open(struct g2d_allocator_options *const opts)
{
    DIR *d;

    /* initial check for dma_heap availability */
    d = opendir(DEVPATH);
    if (!d) {
        g2d_printf("No %s directory?\n", DEVPATH);
        return G2D_STATUS_FAIL;
    }
    closedir(d);

    devfd_cached = g2d_dev_open(true);

    return g2d_dev_open(opts->cacheable);
}

static int g2d_dev_close(int fd)
{
    if (fd < 0) {
        g2d_printf("%s: Invalid argument\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if (close(fd) < 0) {
        g2d_printf("%s: close fd %d failed, %s\n", __FUNCTION__, fd,
                   strerror(errno));
        return G2D_STATUS_FAIL;
    }

    return G2D_STATUS_OK;
}

static int g2d_allocator_close(int fd)
{
    int retu = g2d_dev_close(fd);
    int retc = g2d_dev_close(devfd_cached);

    return ((retu == G2D_STATUS_OK) && (retc == G2D_STATUS_OK)) ?
            G2D_STATUS_OK : G2D_STATUS_FAIL;
}

static int dmabuf_map(int fd, size_t size, void **vaddr)
{
    void *addr;

    addr = mmap(0, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (addr == MAP_FAILED) {
        g2d_printf("%s: Could not mmap %s", __FUNCTION__, strerror(errno));
        return G2D_STATUS_FAIL;
    }

    *vaddr = addr;
    return G2D_STATUS_OK;
}

static void dmabuf_unmap(void *vaddr, size_t size)
{
    munmap(vaddr, size);
}

static int dmabuf_ioctl(int fd, int req, void *arg)
{
    if (ioctl(fd, req, arg) < 0) {
        g2d_printf("%s: ioctl %x failed: %s\n", __FUNCTION__, req,
                   strerror(errno));
        return G2D_STATUS_FAIL;
    }

    return G2D_STATUS_OK;
}

static int dmabuf_get_phys(int dmafd, unsigned long *paddr)
{
#if defined(ANDROID)
    struct dmabuf_imx_phys_data data;
    int fd_;
#else
    struct dma_buf_phys query;
    int ret;
#endif

    if (!paddr) {
        g2d_printf("%s: Invalid argument\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

#if defined(ANDROID)
    fd_ = open("/dev/dmabuf_imx", O_RDONLY | O_CLOEXEC);
    if (fd_ < 0) {
        ALOGE("open /dev/dmabuf_imx failed: %s", strerror(errno));
        return -EINVAL;
    }
    data.dmafd = dmafd;
    if (dmabuf_ioctl(fd_, DMABUF_GET_PHYS, &data) < 0) {
        g2d_printf("%s DMABUF_GET_PHYS  failed",__func__);
        close(fd_);
        return -EINVAL;
    } else
        *paddr = data.phys;
    close(fd_);
    return 0;
#else
    ret = dmabuf_ioctl(dmafd, DMA_BUF_IOCTL_PHYS, &query);
    *paddr = query.phys;

    return ret;
#endif
}

static int dmabuf_heap_alloc_fdflags(int fd, size_t len, unsigned int fd_flags,
                                     unsigned int heap_flags, int *dmafd)
{
    struct dma_heap_allocation_data query = {
        .len = len,
        .fd = 0,
        .fd_flags = fd_flags,
        .heap_flags = heap_flags,
    };
    int ret;

    if (!dmafd) {
        g2d_printf("%s: Invalid argument\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    ret = dmabuf_ioctl(fd, DMA_HEAP_IOCTL_ALLOC, &query);
    *dmafd = (int)query.fd;

    return ret;
}

static int dmabuf_heap_alloc(int fd, size_t len, unsigned int flags,
                             int *dmafd)
{
    return dmabuf_heap_alloc_fdflags(fd, len, O_RDWR | O_CLOEXEC, flags, dmafd);
}

static struct g2d_buf *g2d_dmabuf_alloc(int fd, int size, int cacheable)
{
    struct g2d_buf *buf;
    struct dma_buf * dma_buf_ptr = NULL;
    size_t alignedSize = __PAGE_ALIGN(size);

    dma_buf_ptr = (struct dma_buf *)calloc(1, sizeof(struct dma_buf));
    dma_buf_ptr->cacheable = cacheable;

    // override fd according to cacheability
    fd = cacheable ? devfd_cached : fd;

    if (dmabuf_heap_alloc(fd, alignedSize, 0, &dma_buf_ptr->dmafd)) {
        g2d_printf("%s: dmabuf heap alloc failed\n", __FUNCTION__);
        return NULL;
    }

    if (dmabuf_get_phys(dma_buf_ptr->dmafd, &dma_buf_ptr->paddr)) {
        g2d_printf("%s: dmabuf get phys failed\n", __FUNCTION__);
        goto err_close;
    }

    if (dmabuf_map(dma_buf_ptr->dmafd, alignedSize, &dma_buf_ptr->vaddr)) {
        g2d_printf("%s: dmabuf map failed\n", __FUNCTION__);
        goto err_close;
    }

    dma_buf_ptr->size = alignedSize;

    buf = (struct g2d_buf *)calloc(1, sizeof(struct g2d_buf));
    if (!buf) {
        g2d_printf("%s: calloc g2d_buf failed\n", __FUNCTION__);
        goto err_unmap;
    }

    buf->buf_handle = (void *)dma_buf_ptr;
    buf->buf_vaddr = dma_buf_ptr->vaddr;
    buf->buf_paddr = (g2d_phys_addr_t)dma_buf_ptr->paddr;
    buf->buf_size = (int)dma_buf_ptr->size;

    return buf;

err_unmap:
    dmabuf_unmap(dma_buf_ptr->vaddr, alignedSize);
err_close:
    close(dma_buf_ptr->dmafd);
    free(dma_buf_ptr);

    return NULL;
}

static int g2d_dmabuf_free(int fd, struct g2d_buf *buf)
{
    struct dma_buf * dma_buf_ptr = NULL;

    if (!buf || !buf->buf_handle) {
        g2d_printf("%s: Invalid argument\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    dma_buf_ptr = (struct dma_buf *)buf->buf_handle;
    if(dma_buf_ptr->dmafd >= 0) {
        dmabuf_unmap(dma_buf_ptr->vaddr, dma_buf_ptr->size);
        close(dma_buf_ptr->dmafd);
    }
    free(dma_buf_ptr);
    free(buf);

    return G2D_STATUS_OK;
}

static struct g2d_buf *g2d_dmabuf_alloc_from_fd(int fd, int dmafd)
{
    struct g2d_buf *buf;
    struct dma_buf *dma_buf_ptr = NULL;

    dma_buf_ptr = (struct dma_buf *)calloc(1, sizeof(struct dma_buf));
    dma_buf_ptr->dmafd = -1;

    if (dmabuf_get_phys(dmafd, &dma_buf_ptr->paddr)) {
        g2d_printf("%s: dmabuf get phys failed\n", __FUNCTION__);
        free(dma_buf_ptr);
        return NULL;
    }

    buf = (struct g2d_buf *)calloc(1, sizeof(struct g2d_buf));
    if (!buf) {
        g2d_printf("%s: calloc g2d_buf failed\n", __FUNCTION__);
        free(dma_buf_ptr);
        return NULL;
    }

    buf->buf_handle = (void *)dma_buf_ptr;
    buf->buf_paddr = dma_buf_ptr->paddr;

    return buf;
}

static int g2d_dmabuf_export_fd(int fd, struct g2d_buf *buf)
{
    struct dma_buf * dma_buf_ptr = (struct dma_buf *)buf->buf_handle;

    if (dma_buf_ptr->dmafd < 0) {
        g2d_printf("%s: Invalid fd\n", __FUNCTION__);
        return -EINVAL;
    }

    return dma_buf_ptr->dmafd;
}

struct g2d_buf *g2d_dmabuf_alloc_from_virt_addr(int fd, void *vaddr, int size)
{
    g2d_printf("%s: NOT SUPPORTED\n", __FUNCTION__);

    return NULL;
}

static int g2d_is_cacheable(int fd, struct g2d_buf *buf)
{
    struct dma_buf * dma_buf_ptr = (struct dma_buf *)buf->buf_handle;

    if (dma_buf_ptr->dmafd < 0) {
        g2d_printf("%s: Invalid fd\n", __FUNCTION__);
        return -EINVAL;
    }

    return dma_buf_ptr->cacheable;
}

struct g2d_allocator_interface g2d_allocator_interface_instance = {
    .devfd = -1,

    .open = g2d_allocator_open,
    .close = g2d_allocator_close,
    .alloc = g2d_dmabuf_alloc,
    .alloc_from_fd = g2d_dmabuf_alloc_from_fd,
    .export_fd = g2d_dmabuf_export_fd,
    .alloc_from_virt_addr = g2d_dmabuf_alloc_from_virt_addr,
    .free = g2d_dmabuf_free,
    .is_cacheable = g2d_is_cacheable,
};

struct g2d_allocator_interface *g2d_allocator_interface_get_instance()
{
    return &g2d_allocator_interface_instance;
}

#endif /*defined(ENABLE_DMABUF_HEAP) */
