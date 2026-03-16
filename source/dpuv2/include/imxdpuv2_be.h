/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef IMXDPUV2_BE_H
#define IMXDPUV2_BE_H

#include <stdint.h>
#define __iomem

#if defined(OPENDRMDEVICE)
#if defined(ANDROID)
#include <drm/imx_drm.h>
#else
#include <imx/drm/imx_drm.h>
#endif
#endif

#ifdef CONFIG_COMPAT
#include <linux/compat.h>
#endif

#if USE_COMMAND_SEQUENCER
#define MAX_DPU_BLIT_COMMAND_NUM	3072
#endif

struct fetch_unit {
	uint32_t in_pipeline;
	uint32_t control;
	uint32_t tiling;
    uint32_t burst_buf;
	uint32_t buf_address;
	uint32_t buf_addressMSB;
	uint32_t buf_attributes;
	uint32_t buf_dimension;
	uint32_t color_bits;
	uint32_t color_shift;
	uint32_t layer_offset;
	uint32_t clip_offset;
	uint32_t clip_dimension;
	uint32_t const_color;
	uint32_t layer_property;
	uint32_t frame_dimension;
	uint32_t frame_resample;
    uint32_t frame_property;
    uint32_t warp_control;
    uint32_t arb_start_x;
    uint32_t arb_start_y;
    uint32_t arb_delta;
};

struct store_unit {
	uint32_t in_pipeline;
	uint32_t control;
	uint32_t burst_buf;
	uint32_t buf_address0;
	uint32_t buf_addressMSB0;
	uint32_t buf_attributes0;
	uint32_t buf_address1;
	uint32_t buf_addressMSB1;
	uint32_t buf_attributes1;
	uint32_t buf_address2;
	uint32_t buf_addressMSB2;
	uint32_t buf_attributes2;
	uint32_t buf_dimension;
	uint32_t frame_offset;
	uint32_t color_bits;
	uint32_t color_shift;
	uint32_t encode_control;
	uint32_t dst_buf_len;
};
struct rop_unit {
	uint32_t in_pipeline;
	uint32_t control;
};
struct matrix_unit {
	uint32_t in_pipeline;
	uint32_t control;
	uint32_t red0;   ///< register: matrix values for calculation of the red output value.
	uint32_t red1;   ///< register: matrix values for calculation of the red output value.
	uint32_t green0; ///< register: matrix values for calculation of the green output value.
	uint32_t green1; ///< register: matrix values for calculation of the green output value.
	uint32_t blue0;  ///< register: matrix values for calculation of the blue output value.
	uint32_t blue1;  ///< register: matrix values for calculation of the blue output value.
	uint32_t alpha0; ///< register: matrix values for calculation of the alpha output value.
	uint32_t alpha1; ///< register: matrix values for calculation of the alpha output value.
};
struct hscaler_unit {
	uint32_t in_pipeline;
	uint32_t control;
	uint32_t setup1;
	uint32_t setup2;
};
struct vscaler_unit {
	uint32_t in_pipeline;
	uint32_t control;
	uint32_t setup1;
	uint32_t setup2;
};
struct blitblend_unit {
	uint32_t in_pipeline;
	uint32_t control;
	uint32_t const_color;
	uint32_t red_func;
	uint32_t green_func;
	uint32_t blue_func;
	uint32_t alpha_func;
	uint32_t blend_mode1;
	uint32_t blend_mode2;
};
struct engcfg_unit {
	uint32_t fetchpersp9_dynamic;
	uint32_t fetchdecode9_dynamic;
	uint32_t rop9_dynamic;
	uint32_t matrix9_dynamic;
	uint32_t hscaler9_dynamic;
	uint32_t vscaler9_dynamic;
	uint32_t blitblend9_dynamic;
	uint32_t store9_dynamic;
};

struct be_blit_cfg {
	struct fetch_unit fetch_decode;
	struct fetch_unit fetch_persp;
	struct fetch_unit fetch_eco;
	struct store_unit store;
	struct rop_unit rop;
	struct matrix_unit matrix;
	struct hscaler_unit hscaler;
	struct vscaler_unit vscaler;
	struct blitblend_unit blitblend;
	struct engcfg_unit engcfg;

	int imxdpuv2_id;

#if defined(OPENDRMDEVICE)
	int imxdpuv2_use_dma_fd;
	struct drm_imx_dpu_frame_plane_info imxdpuv2_plane_info;
#endif

#if USE_COMMAND_SEQUENCER
	uint16_t cmd_count;
	uint32_t cmd_list[MAX_DPU_BLIT_COMMAND_NUM];
#endif
};

#ifdef CONFIG_COMPAT
typedef struct fetch_unit       compat_fetch_unit;
typedef struct store_unit       compat_store_unit;
typedef struct rop_unit         compat_rop_unit;
typedef struct matrix_unit      compat_matrix_unit;
typedef struct hscaler_unit     compat_hscaler_unit;
typedef struct vscaler_unit     compat_vscaler_unit;
typedef struct blitblend_unit   compat_blitblend_unit;
typedef struct engcfg_unit      compat_engcfg_unit;

struct compat_be_blit_cfg {
	compat_fetch_unit fetch_decode;
	compat_fetch_unit fetch_persp;
	compat_fetch_unit fetch_eco;
	compat_store_unit store;
	compat_rop_unit rop;
	compat_matrix_unit matrix;
	compat_hscaler_unit hscaler;
	compat_vscaler_unit vscaler;
	compat_blitblend_unit blitblend;
	compat_engcfg_unit engcfg;

	compat_int_t imxdpuv1_id;
};
#endif

struct cmdSeq_unit {
	uint32_t in_use;
	uint32_t hif;
	uint32_t lock_unlock_hif;
	uint32_t lock_status_hif;
	uint32_t lock_unlock;
	uint32_t lock_status;
	uint32_t buffer_address;
	uint32_t buffer_size;
	uint32_t watermark_control;
	uint32_t control;
	uint32_t status;
	uint32_t reserved;
};

/* PRIVATE DATA */
struct imxdpuv1_info {
	/*reg */
	void __iomem *base;
};


/**
 * enum imxdpuv1_dpu_param - ioctl argument for IMXDPUV1_IOC_GET_PARAM
 */
enum imxdpuv1_dpu_param {
	IMXDPUV1_MAX_DPUS = 0,      /* Query number of available DPU units */
	IMXDPUV2_GET_VERSION = 1,   /* Query DPUV2 version */
	IMXDPUV1_LAST_DPU_PARAM
};

#define IMXDPUV1_IOC_MAGIC       'i'
#if !defined(INTEGRITY) && !defined(CORTEX_M7)
#define IMXDPUV1_IOC_BLIT       _IOW(IMXDPUV1_IOC_MAGIC,1,struct be_blit_cfg)
#define IMXDPUV1_IOC_WAIT       _IOW(IMXDPUV1_IOC_MAGIC,2,int)
#define IMXDPUV1_IOC_GET_PARAM  _IOW(IMXDPUV1_IOC_MAGIC,3,enum imxdpuv1_dpu_param)
#else
#define IMXDPUV1_IOC_BLIT       1
#define IMXDPUV1_IOC_WAIT       2
#define IMXDPUV1_IOC_GET_PARAM  3
#endif

#ifdef CONFIG_COMPAT
#define COMPAT_IMXDPUV1_IOC_BLIT      _IOW(IMXDPUV1_IOC_MAGIC,1,struct compat_be_blit_cfg)
#define COMPAT_IMXDPUV1_IOC_WAIT      _IO(IMXDPUV1_IOC_MAGIC,2)
#endif

#endif
