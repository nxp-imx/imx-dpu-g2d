/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2018, 2020, 2022-2023, 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef DPU_IOCTL_H
#define DPU_IOCTL_H

#include <stdint.h>
#include "dpu_common.h"
#include "dpu_lib.h"

#if defined(OPENDRMDEVICE)
#include <xf86drm.h>
#if defined(ANDROID)
#include <drm/drm_fourcc.h>
#include <drm/imx_drm.h>
#else
#include <libdrm/drm_fourcc.h>
#include <imx/drm/imx_drm.h>
#endif
#endif

#if !defined(OPENDRMDEVICE)
#define	DPU_DEVICE_NAME	"/dev/imxdpu"
#endif


#if defined(OPENDRMDEVICE)
/* avoid the address of f_info to do 8 bytes alignment */
#pragma pack (4)
typedef volatile struct _blit_user_data {
	int32_t dpu_id;
	struct drm_imx_dpu_frame_info f_info;
}blit_user_data;
#pragma pack ()
#endif

int dpuOpen(void);
int dpuClose(int fd);
int dpuIoctlBlit(int fd, dpuCtxPtr pCtx,
		 struct dpu_frame_info f_info);
int dpuIoctlWait(int fd, int dpu_id);
int dpuIoctlGetDeviceNum(int fd);
int dpuIoctlGetFenceFD(int fd);
int dpuIoctlSyncBuf(int fd, int buf_fd, int direction);

#endif
