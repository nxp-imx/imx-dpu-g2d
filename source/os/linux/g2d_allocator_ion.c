/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2018, 2020-2021, 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <linux/version.h>
#if !defined(ENABLE_DMABUF_HEAP)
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
#include <linux/dma-buf.h>
#include <linux/ion.h>

#ifdef ANDROID
#include <ion_4.12.h>
#endif

#include <g2dExt.h>
#include "g2d_macros.h"
#include "g2d_allocator_int.h"
#include "g2d_allocator_ion.h"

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

#if LINUX_VERSION_CODE < KERNEL_VERSION(4, 14, 0)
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
        g2d_printf("ioctl ION_IOC_MAP returned fd is negative!\n");
        return G2D_STATUS_FAIL;
    }

    tmp_ptr = mmap(NULL, length, PROT_READ | PROT_WRITE, MAP_SHARED, data.fd, offset);
    if (tmp_ptr == MAP_FAILED) {
        g2d_printf("mmap failed: %s\n", strerror(errno));
        return -errno;
    }

    *map_fd = data.fd;
    *ptr = tmp_ptr;

OnError:
    return ret;
}

#if LINUX_VERSION_CODE < KERNEL_VERSION(4,8,0)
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
#endif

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

static int
g2d_ion_phys_virt_addr(int fd, void *vaddr, unsigned long *paddr, size_t *size)
{
    int ret;
    struct ion_phys_virt_data data = {
        .virt   = (unsigned long)vaddr,
        .phys   = 0,
        .size   = *size,
    };

    struct ion_custom_data custom = {
        .cmd = ION_IOC_PHYS_VIRT,
        .arg = (uintptr_t)&data,
    };

    if(!vaddr)
        return G2D_STATUS_FAIL;

    ret = ioctl(fd, ION_IOC_CUSTOM, &custom);
    g2dONERROR(ret);

    *paddr = data.phys;
    *size  = data.size;

OnError:
    return ret;
}

static struct ion_buf *
g2d_allocator_alloc(int fd, int size)
{
    int dmafd = -1;
    unsigned int *ptr = NULL;
    unsigned long phyAddr = 0;
    size_t ionSize = PAGE_ALIGN(size);
    ion_user_handle_t ionHandle = 0;

    int32_t err = g2d_ion_alloc(fd, ionSize, 8, 1<<ION_CMA_HEAP_ID, 0, &ionHandle);
    if (err) {
        g2d_printf("g2d_ion_alloc failed.\n");
        return NULL;
    }

    err = g2d_ion_map(fd, ionHandle, ionSize, 0, &ptr, &dmafd);
    if(err) {
        g2d_printf("g2d_ion_map failed.\n");
        goto err0;
    }

#if LINUX_VERSION_CODE >= KERNEL_VERSION(4,8,0)
    err = g2d_ion_phys_dma(fd, dmafd, &phyAddr, &ionSize);
#else
    err = g2d_ion_phys(fd, ionHandle, &phyAddr);
#endif
    if(err) {
        g2d_printf("g2d_ion_phys failed.\n");
        goto err0;
    }

    struct ion_buf *ion_buf_ptr = (struct ion_buf *)calloc(1, sizeof(struct ion_buf));
    if(ion_buf_ptr == NULL)
    {
        g2d_printf("failed to alloc ion_buf\n");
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
g2d_allocator_import(int fd, int dmafd, void *vaddr, int size_in)
{
    unsigned long phyAddr = 0;
    size_t size = size_in;
    int32_t err;

    if(fd < 0 || dmafd < -1)
        return NULL;

    if (dmafd >=0) {
      err = g2d_ion_phys_dma(fd, dmafd, &phyAddr, &size);
    } else {
      err = g2d_ion_phys_virt_addr(fd, vaddr, &phyAddr, &size);
    }
    if(err) {
      g2d_printf("%s, failed with dmafd = %d, vaddr = %p.\n", __FUNCTION__, dmafd, vaddr);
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

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        return NULL;
    }

    ion_buf_ptr = g2d_allocator_import(devfd, dmafd, NULL, 0);

    if(ion_buf_ptr->paddr & 0xffffffff00000000)
    {
        g2d_printf("!!! %s, physical address is beyond 4G range, paddr = %p, vaddr = %p, size = %d !!!\n",
                __FUNCTION__, (void *)ion_buf_ptr->paddr, ion_buf_ptr->vaddr, ion_buf_ptr->size);
        free(buf);
        free(ion_buf_ptr);
        return NULL;
    }

    if(ion_buf_ptr->vaddr == 0) {
        buf->buf_vaddr = mmap(NULL, ion_buf_ptr->size, PROT_READ | PROT_WRITE, MAP_SHARED, dmafd, 0);
        if (buf->buf_vaddr == MAP_FAILED) {
                g2d_printf("!! Failed to map DMABUF\n");
        }
    }
    else {
        buf->buf_vaddr = ion_buf_ptr->vaddr;
    }


    buf->buf_paddr = ion_buf_ptr->paddr;
    buf->buf_size  = ion_buf_ptr->size;
    buf->buf_handle = (void *)ion_buf_ptr;

    return buf;
}

 int g2d_alloc_buf_export_fd(int devfd, struct g2d_buf *buf) {
    int ret;
    struct ion_buf * ion_buf_ptr = (struct ion_buf *)buf->buf_handle;
    struct ion_fd_data data = {
        .handle = ion_buf_ptr->handle,
    };

    ret = ioctl(devfd, ION_IOC_SHARE, &data);
    if (ret < 0) {
        return ret;
    }

    if (data.fd < 0) {
        g2d_printf("share ioctl returned negative fd\n");
    }
    return data.fd;
}

struct g2d_buf * g2d_buf_alloc_from_virt_addr(int devfd, void *vaddr, int size) {
    struct ion_buf * ion_buf_ptr = NULL;
    struct g2d_buf *buf = NULL;

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        return NULL;
    }

    ion_buf_ptr = g2d_allocator_import(devfd, -1, vaddr, size);
    if(!ion_buf_ptr)
    {
        g2d_printf("%s: g2d_allocator_import failed !\n", __FUNCTION__);
        free(buf);
        return NULL;
    }

    if(ion_buf_ptr->paddr & 0xffffffff00000000)
    {
        g2d_printf("!!! %s, physical address is beyond 4G range, paddr = %p, vaddr = %p, size = %d !!!\n",
                __FUNCTION__, (void *)ion_buf_ptr->paddr, ion_buf_ptr->vaddr, ion_buf_ptr->size);
        free(buf);
        free(ion_buf_ptr);
        return NULL;
    }

    buf->buf_paddr = ion_buf_ptr->paddr;
    buf->buf_vaddr = ion_buf_ptr->vaddr;
    buf->buf_size  = ion_buf_ptr->size;
    buf->buf_handle = (void *)ion_buf_ptr;

    return buf;
}


#else
static int g2d_ion_ioctl(int fd, int req, void* arg)
{
    int ret = ioctl(fd, req, arg);
    if (ret < 0) {
        g2d_printf("ioctl %x failed with code %d: %s\n", req, ret, strerror(errno));
        return G2D_STATUS_FAIL;
    }
    return ret;
}

static int g2d_ion_query_heap_cnt(int fd, int* cnt)
{
    int ret;
    struct ion_heap_query query;

    memset(&query, 0, sizeof(query));

    ret = g2d_ion_ioctl(fd, ION_IOC_HEAP_QUERY, &query);
    if (ret < 0) return ret;

    *cnt = query.cnt;
    return ret;
}

static int g2d_ion_query_get_heaps(int fd, int cnt, void* buffers)
{
    int ret;
    struct ion_heap_query query = {
        .cnt = cnt, .heaps = (uintptr_t)buffers,
    };

    ret = g2d_ion_ioctl(fd, ION_IOC_HEAP_QUERY, &query);
    return ret;
}

static int g2d_ion_phys_dma(int dmafd, unsigned long *paddr)
{
    int ret = 0;
    struct dma_buf_phys query;

    ret = g2d_ion_ioctl(dmafd, DMA_BUF_IOCTL_PHYS, &query);
    *paddr = query.phys;

    return ret;
}

static int g2d_ion_vaddrs_dma(int dmafd, size_t size, void **vaddr)
{
    void *addr = mmap(0, size, PROT_READ|PROT_WRITE, MAP_SHARED, dmafd, 0);
    if (addr == MAP_FAILED) {
        g2d_printf("Could not mmap %s", strerror(errno));
        return G2D_STATUS_FAIL;
    }

    *vaddr = addr;
    return 0;
}

static int g2d_ion_alloc_fd(int fd, size_t len, size_t align, unsigned int heap_mask, unsigned int flags,
                 int* handle_fd)
{
    int ret;

#ifdef ANDROID
    struct ion_new_allocation_data data = {
#else
    struct ion_allocation_data data = {
#endif
        .len = len,
        .heap_id_mask = heap_mask,
        .flags = flags,
    };

#ifdef ANDROID
    ret = g2d_ion_ioctl(fd, ION_IOC_NEW_ALLOC, &data);
#else
    ret = g2d_ion_ioctl(fd, ION_IOC_ALLOC, &data);
#endif
    if (ret < 0) return ret;
    *handle_fd = data.fd;

    return ret;
}

static struct ion_buf *
g2d_allocator_alloc(int fd, int size)
{
    int dmafd = -1;
    void *ptr = NULL;
    unsigned long phyAddr = 0;
    int heapCnt = 0;
    int heap_mask = 0;
    size_t ionSize = PAGE_ALIGN(size);
    struct ion_heap_data ihd[ION_HEAP_TYPE_CUSTOM + 1];

    int ret = g2d_ion_query_heap_cnt(fd, &heapCnt);
    if (ret != 0 || heapCnt == 0) {
        g2d_printf("can't query heap count");
        return NULL;
    }

    memset(&ihd, 0, sizeof(ihd));
    ret = g2d_ion_query_get_heaps(fd, heapCnt, &ihd);
    if (ret != 0) {
        g2d_printf("can't get ion heaps");
        return NULL;
    }

    // add heap ids from heap type.
    for (int i = 0; i < heapCnt; i++)
    {
        if (ihd[i].type == ION_HEAP_TYPE_DMA )
        {
            heap_mask |=  1 << ihd[i].heap_id;
            continue;
        }
    }

    ret = g2d_ion_alloc_fd(fd, ionSize, 8, heap_mask, 0, &dmafd);
    if (ret) {
        g2d_printf("ion_alloc_fd failed.\n");
        return NULL;
    }

    ret = g2d_ion_phys_dma(dmafd, &phyAddr);

    if(ret) {
        g2d_printf("g2d_ion_phys failed.\n");
        goto err0;
    }

    ret = g2d_ion_vaddrs_dma(dmafd, size, &ptr);

    if(ret) {
        g2d_printf("g2d_ion_phys failed.\n");
        goto err0;
    }
    struct ion_buf *ion_buf_ptr = (struct ion_buf *)calloc(1, sizeof(struct ion_buf));
    if(ion_buf_ptr == NULL)
    {
        g2d_printf("failed to alloc ion_buf\n");
        return NULL;
    }
    ion_buf_ptr->paddr  = phyAddr;
    ion_buf_ptr->vaddr  = (void *)ptr;
    ion_buf_ptr->size   = ionSize;
    ion_buf_ptr->dmafd    = dmafd;

    return ion_buf_ptr;
err0:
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

    if(ion_buf_ptr->dmafd)
    {
        munmap(ion_buf_ptr->vaddr, ion_buf_ptr->size);
        close(ion_buf_ptr->dmafd);
    }

    free(ion_buf_ptr);
}

static struct g2d_buf *
g2d_buf_alloc_from_fd(int devfd, int dmafd) {
    struct ion_buf * ion_buf_ptr = NULL;
    struct g2d_buf *buf = NULL;
	int ret = 0;

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        return NULL;
    }

    ion_buf_ptr = (struct ion_buf *)calloc(1, sizeof(struct ion_buf));
	ret = g2d_ion_phys_dma(dmafd, &ion_buf_ptr->paddr);

	if(ret) {
        g2d_printf("g2d_ion_phys failed.\n");
        goto err0;
    }

    if(ion_buf_ptr->paddr & 0xffffffff00000000)
    {
        g2d_printf("!!! %s, physical address is beyond 4G range, paddr = %p, vaddr = %p, size = %d !!!\n",
                __FUNCTION__, (void *)ion_buf_ptr->paddr, ion_buf_ptr->vaddr, ion_buf_ptr->size);
        goto err0;
    }

    buf->buf_paddr = ion_buf_ptr->paddr;
    buf->buf_handle = (void *)ion_buf_ptr;

    return buf;
err0:
    free(buf);
    free(ion_buf_ptr);
    return NULL;
}

static int
g2d_alloc_buf_export_fd(int devfd, struct g2d_buf *buf) {
    struct ion_buf * ion_buf_ptr = (struct ion_buf *)buf->buf_handle;

    if (ion_buf_ptr->dmafd < 0) {
        g2d_printf("share ioctl returned negative fd\n");
    }
    return ion_buf_ptr->dmafd;
}

struct g2d_buf *
g2d_buf_alloc_from_virt_addr(int devfd, void *vaddr, int size) {
    g2d_printf("%s: g2d_buf_alloc_from_virt_addr not supported !\n", __FUNCTION__);
    return NULL;
}

#endif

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
        g2d_printf("open %s failed!\n", dev_ion);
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
        if(ret < G2D_STATUS_OK)
            return -errno;
        return ret;
    }

    return G2D_STATUS_FAIL;
}

struct g2d_buf * g2d_buf_alloc(int devfd, int size, int cacheable) {
    struct ion_buf * ion_buf_ptr = NULL;
    struct g2d_buf *buf = NULL;

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if(!buf)
    {
        g2d_printf("%s: malloc g2d_buf fail !\n", __FUNCTION__);
        return NULL;
    }

    ion_buf_ptr = g2d_allocator_alloc(devfd, size);

    if(ion_buf_ptr == NULL)
    {
        free(buf);
        return NULL;
    }
    if(ion_buf_ptr->paddr & 0xffffffff00000000)
    {
        g2d_printf("!!! %s, physical address is beyond 4G range, paddr = %p, vaddr = %p, size = %d !!!\n",
                __FUNCTION__, (void *)ion_buf_ptr->paddr, ion_buf_ptr->vaddr, ion_buf_ptr->size);
        free(buf);
        g2d_allocator_free(devfd, ion_buf_ptr);
        return NULL;
    }

    buf->buf_paddr = (int)ion_buf_ptr->paddr;
    buf->buf_vaddr = ion_buf_ptr->vaddr;
    buf->buf_size  = (int)ion_buf_ptr->size;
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
    .export_fd      = g2d_alloc_buf_export_fd,
    .alloc_from_virt_addr  = g2d_buf_alloc_from_virt_addr,
    .free           = g2d_buf_free,
};

struct g2d_allocator_interface *g2d_allocator_interface_get_instance()
{
    return &g2d_allocator_interface_instance;
}

#endif /* LINUX_VERSION_CODE < KERNEL_VERSION(5, 11, 0) && !defined(ENABLE_DMABUF_HEAP) */
