/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2019, 2023, 2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef DPU_IOCTL_H
#define DPU_IOCTL_H

#include <stdint.h>
#include "dpu_common.h"
#include "dpu_lib.h"

#if defined(OPENDRMDEVICE)
#include <drm/drm_fourcc.h>
#include <xf86drm.h>
#if defined(ANDROID)
#include <drm/imx_drm.h>
#else
#include <imx/drm/imx_drm.h>
#endif
#endif

#if !defined(OPENDRMDEVICE)
#define	DPU_DEVICE_NAME	"/dev/imxdpu"
#endif


#if defined(OPENDRMDEVICE)
#pragma pack (4)
typedef volatile struct _blit_user_data {
	int32_t dpu_id;
	int32_t use_dma_fd;
	struct drm_imx_dpu_frame_plane_info plane_info;
}blit_user_data;
#pragma pack ()
#endif

int dpuOpen(void);
int dpuClose(int fd);
int dpuIoctlBlit(int fd, dpuCtxPtr pCtx);
int dpuIoctlWait(int fd, int dpu_id);
int dpuIoctlGetDeviceNum(int fd);
int dpuIoctlGetDeviceVersion(int fd);
int dpuIoctlGetFenceFD(int fd);
int dpuIoctlSyncBuf(int fd, int buf_fd, int direction);

#endif
