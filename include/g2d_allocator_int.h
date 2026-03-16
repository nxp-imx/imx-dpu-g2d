/*
 * Copyright (C) 2013-2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2021, 2023 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_ALLOCATOR_INT_H
#define G2D_ALLOCATOR_INT_H
 
struct g2d_allocator_options {
    /// Maximum g2d_buf cache size
    size_t max_cache_size;

    /// NULL, or pointer to size_t array ending with a 0 value
    size_t *preallocated_buffer_size_list;

    /// Cacheable allocator?
    int cacheable;
};

struct g2d_allocator_interface {
    int devfd;

    int (*open)(struct g2d_allocator_options *);
    int (*close)(int);
    struct g2d_buf * (*alloc)(int, int, int);
    struct g2d_buf * (*alloc_from_fd)(int, int);
    struct g2d_buf * (*alloc_from_virt_addr)(int, void *, int);
    int (*free)(int, struct g2d_buf *);
    int (*export_fd)(int, struct g2d_buf *);
    int (*is_cacheable)(int, struct g2d_buf *);
};

struct g2d_allocator_interface *g2d_allocator_interface_get_instance(void);

#endif
