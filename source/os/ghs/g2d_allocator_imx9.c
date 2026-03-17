/*
 * Copyright 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2018, 2023-2024, 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdlib.h>
#include "g2dExt.h"
#include "g2d_allocator_int.h"
#include <malloc_pool.h>
#include <imx95_g2d_dpu_res_mgr.h>

static MallocPool mp = NULLMallocPool;      // reserved pool for contigous (de)allocations
static MemoryRegion vmr = NULLMemoryRegion; // virtual memory region for g2d dpu pool mapping from devicetree
static IODevice g2d_dpu_iod = NULL;         // io device for translation virtual address to physical

__attribute__((weak)) char *g2d_alloc_pool = "g2d_dpu_alloc_buffer"; //default pool name

RESOURCE_IMPORT(G2dDpuIodHandle, "g2d_dpu_iod");
RESOURCE_IMPORT(G2dDpuPmrHandle, "g2d_dpu_alloc_buffer");

static Address virtual_to_physical(Address virtual)
{
    Buffer buff[2];
    Value IOArguments[4] = {0};

    if (g2d_dpu_iod == NULL)
    {
        printf("G2D DPU IOD is NULL, cannot translate address!\n");
        return 0;
    }

    buff[0].BufferType   = BufferType_DataBuffer;
    buff[0].TheAddress   = virtual;
    buff[0].Length       = 1;
    buff[0].Transferred  = 0;
    buff[1].BufferType   = BufferType_DataRead | LastBuffer;
    buff[1].TheAddress   = 0;
    buff[1].Length       = 0;
    buff[1].Transferred  = 0;

    if (SynchronousSendIORequest(g2d_dpu_iod, G2D_DPU_TRANSLATE_ADDRESS, IOArguments, buff) != Success)
    {
        return 0;
    }

    return buff[1].TheAddress;
}

static int g2d_allocator_open(struct g2d_allocator_options *const opts)
{
    MemoryRegion pmr = NULLMemoryRegion;    // physical memory region for g2d dpu pool mapping from devicetree
    Address address = 0;                    // logical memory returned from map memory

    if (g2d_dpu_iod == NULL)
    {
        g2d_dpu_iod = (IODevice)TryToResolveResourceByName("g2d_dpu_iod");
        if (g2d_dpu_iod == NULLIODevice)
	    {
            printf("Failed to read g2d_dpu iod info!\n");
            return -1;
	    }
    }

    if (mp == NULLMallocPool)
    {
        pmr = (MemoryRegion)TryToResolveResourceByName(g2d_alloc_pool);
        if (pmr == NULLMemoryRegion)
        {
            printf("Failed to resolve the buffer memory region!\n");
            return -1;
        }

        Error E = MapMemory(__ghs_VirtualMemoryRegionPool, pmr, &vmr, &address, NULL);
        if ((E != Success) || (address == 0))
        {
            printf("Failed to request virtual address for pool!\n");
            return -1;
        }

        E = initMallocPool(&mp, vmr);

        if (E != Success)
        {
            printf("Failed to init MallocPool!\n");
            return -1;
        }
    }
    else
    {
        printf("Malloc pool already initialized!\n");
        return -1;
    }

    return 0;
}

static int g2d_allocator_close(int fd)
{
    while(mp != NULLMallocPool)
    {
        Error E = getMemoryRegionFromPool(&mp, &vmr);
        if (E != Success)
        {
          printf("Could not retrieve memory region from pool!\n");
        }
    }

    Error E = UnmapMemory(__ghs_VirtualMemoryRegionPool, vmr);
    if (E != Success)
    {
        printf("Could not unmap G2D DPU memory pool correctly!\n");
        return G2D_STATUS_FAIL;
    }

    vmr = NULLMemoryRegion;
    return G2D_STATUS_OK;
}

static struct g2d_buf * g2d_buf_alloc(int devfd, int size, int cacheable)
{
    struct g2d_buf *buf = NULL;
    Address physAddr = 0;

    if (devfd < 0)
    {
        printf("Initialization of g2d allocator was not successful!\n");
        return NULL;
    }

    buf = (struct g2d_buf *)malloc(sizeof(struct g2d_buf));
    if (!buf)
    {
        printf("Malloc g2d_buf failed!\n");
        return NULL;
    }

    void *buffer = (size < 0) ? NULL : mallocFromPool(mp, (unsigned long)size);
    if (!buffer)
    {
        free(buf);
        printf("MallocFromPool could not allocate contiguous memory!\nIf using temporary buffers g2d_finish() will be called and retry to allocate contiguous memory with g2d_buf_alloc().\n");
        return NULL;
    }

    physAddr = virtual_to_physical((Address)buffer);
    if (physAddr == 0)
    {
        free(buf);
        freeToPool(mp, buffer);
        printf("Virtual to physical failed, got 0 as physical address!\n");
        return NULL;
    }

    buf->buf_handle     = NULL;
    buf->buf_vaddr      = (void*)buffer;
    buf->buf_paddr      = (g2d_phys_addr_t)physAddr;
    buf->buf_size       = (int)size;

    return buf;
}

static int g2d_buf_free(int devfd, struct g2d_buf *buf)
{
    if (!buf)
    {
        printf("Invalid g2d buffer!\n");
        return G2D_STATUS_FAIL;
    }

    freeToPool(mp, buf->buf_vaddr);
    free(buf);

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
