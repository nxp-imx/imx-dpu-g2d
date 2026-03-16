/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2019 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef DPU_COMMON_H
#define DPU_COMMON_H


struct dpu_frame_info {
	uint32_t width;
	uint32_t height;
	uint32_t stride;
	uint32_t left;
	uint32_t top;
	uint32_t right;
	uint32_t bottom;
	uint32_t format;
	uint32_t tiling;
	uint32_t plane[3];
};

#endif
