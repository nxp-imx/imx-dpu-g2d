/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * dpu_lib.h
 * dpu lib implements the intermediate BLT interface exposed to G2D library for IMX9
 */

#ifndef	DPU_LIB_H
#define	DPU_LIB_H

#include <stdint.h>

#include "imxdpuv2_registers.h"
#include "imxdpuv2_be.h"
#include "g2dExt.h"

#define USE_SRC_CONST_COLOR                 0x00000001
#define USE_SRC_BUF                         0x00000002
#define USE_DST_BUF                         0x00000004
#define USE_COORD_BUF                       0x00000008
#define USE_BLEND                           0x00000010
#define USE_SCALER                          0x00000100
#define USE_HSCALER_UP                      0x00000200
#define USE_VSCALER_UP                      0x00000400
#define USE_CSC_MATRIX                      0x00000800
#define USE_SRC_PREMUL_SRC_ALPHA            0x00001000
#define USE_SRC_PREMUL_CONST_ALPHA          0x00002000
#define USE_SEC_PREMUL_SRC_ALPHA            0x00004000
#define USE_SEC_PREMUL_CONST_ALPHA          0x00008000
#define USE_SRC_YUV                         0x00010000
#define USE_DST_YUV                         0x00020000
#define USE_SEC_SOURCE                      0x00100000
#define USE_90_270_ROT_WORKAROUND           0x00200000
#define USE_SRC_CONST_ALPHA                0x00400000
#define USE_SEC_CONST_ALPHA                0x00800000
#if defined(LINUX)
#define USE_DMA_FD                         0x01000000
#endif

#define DPU_HW_SKIP                        0x10000000
#define DPU_HW_NEUTRAL                     0x20000000
#define DPU_HW_WORK                        0x40000000
#define DPU_HW_FETCH_SRC_RGB               0x00000001
#define DPU_HW_FETCH_DST_RGB               0x00000002
#define DPU_HW_FETCH_SRC_YUV               0x00000004
#define DPU_HW_FETCH_DST_YUV               0x00000008
#define DPU_HW_FETCH_CONST_COLOR           0x00000010
#define DPU_HW_FETCH_PREMUL_SRC_ALPHA      0x00000020
#define DPU_HW_FETCH_PREMUL_CONST_ALPHA    0x00000040
#define DPU_HW_FETCH_CONST_ALPHA           0x00000080
#define DPU_HW_PLANE0                      0x00000100
#define DPU_HW_PLANE1                      0x00000200
#define DPU_HW_PLANE2                      0x00000400
#define DPU_HW_COORD                       0x00000800
#define DPU_HW_STORE_RGB                   0x00001000
#define DPU_HW_STORE_YUV                   0x00002000
#define DPU_HW_FETCH_PRIM                  0x00004000

// Alpha pre-multiplication mode, input color is multiplied with input
// alpha
#define DPU_HW_MATRIX_PREMUL               0x00000001
// Matrix mode, input data is multiplied with matrix values
#define DPU_HW_MATRIX_MATRIX               0x00000002

#define DPU_HW_SCALER_UP                   0x00000001
#define DPU_HW_SCALER_DOWN                 0x00000002

#define SCALE_FWIDTH                19

#define DPU_FLOAT_ZERO 0.0f
#define DPU_FLOAT_ONE 1.0f
#define DPU_FLOAT_HALF 0.5f

#define DPU_AUTO_STRIDE 0

/* When spliting the buffer into 16pix strips for better rotation performance,
 * this defines max number of strips per one ioctl call.
 * The value is derived from the available size of command buffer,
 * see description of convert_blitConfig_to_cmd_list(). */
#define DPU_MAX_STRIPS_FOR_ROTATION(blending) ((blending) ? 60 : 87)

#define ALIGN_TO(x, y) (((x) + (y) -1 ) & ~((y) - 1))
#define EVEN_ALIGN(x) (((x) % 2 == 0) ? (x) : ((x) - 1))

typedef enum {
    /** 32 bpp */
    DPU_SURF_FORMAT_RGBA8888LE               = 0x00,
    DPU_SURF_FORMAT_ABGR8888BE = DPU_SURF_FORMAT_RGBA8888LE,
    DPU_SURF_FORMAT_ABGR8888LE,
    DPU_SURF_FORMAT_RGBA8888BE = DPU_SURF_FORMAT_ABGR8888LE,
    DPU_SURF_FORMAT_ARGB8888LE,
    DPU_SURF_FORMAT_BGRA8888BE = DPU_SURF_FORMAT_ARGB8888LE,
    DPU_SURF_FORMAT_BGRA8888LE,
    DPU_SURF_FORMAT_ARGB8888BE = DPU_SURF_FORMAT_BGRA8888LE,
    DPU_SURF_FORMAT_BGRX8888LE,
    DPU_SURF_FORMAT_XRGB8888BE = DPU_SURF_FORMAT_BGRX8888LE,
    DPU_SURF_FORMAT_RGBX8888LE,
    DPU_SURF_FORMAT_XBGR8888BE = DPU_SURF_FORMAT_RGBX8888LE,
    DPU_SURF_FORMAT_XBGR8888LE,
    DPU_SURF_FORMAT_RGBX8888BE = DPU_SURF_FORMAT_XBGR8888LE,
    DPU_SURF_FORMAT_XRGB8888LE,
    DPU_SURF_FORMAT_BGRX8888BE = DPU_SURF_FORMAT_XRGB8888LE,
    DPU_SURF_FORMAT_ABGR2101010LE,
    DPU_SURF_FORMAT_RGBA1010102BE = DPU_SURF_FORMAT_ABGR2101010LE,

    /** 24 bpp */
    DPU_SURF_FORMAT_RGB888LE,
    DPU_SURF_FORMAT_BGR888BE = DPU_SURF_FORMAT_RGB888LE,
    DPU_SURF_FORMAT_BGR888LE,
    DPU_SURF_FORMAT_RGB888BE = DPU_SURF_FORMAT_BGR888LE,

    /** 18 bpp */
    DPU_SURF_FORMAT_RGB666LE,
    DPU_SURF_FORMAT_BGR666BE = DPU_SURF_FORMAT_RGB666LE,
    DPU_SURF_FORMAT_BGR666LE,
    DPU_SURF_FORMAT_RGB666BE = DPU_SURF_FORMAT_BGR666LE,

    /** 16 bpp */
    DPU_SURF_FORMAT_RGBA4444LE,
    DPU_SURF_FORMAT_ABGR4444BE = DPU_SURF_FORMAT_RGBA4444LE,
    DPU_SURF_FORMAT_ARGB4444LE,
    DPU_SURF_FORMAT_BGRA4444BE = DPU_SURF_FORMAT_ARGB4444LE,
    DPU_SURF_FORMAT_ABGR4444LE,
    DPU_SURF_FORMAT_RGBA4444BE = DPU_SURF_FORMAT_ABGR4444LE,
    DPU_SURF_FORMAT_BGRA4444LE,
    DPU_SURF_FORMAT_ARGB4444BE = DPU_SURF_FORMAT_BGRA4444LE,

    DPU_SURF_FORMAT_RGBA5551LE,
    DPU_SURF_FORMAT_ABGR1555BE = DPU_SURF_FORMAT_RGBA5551LE,
    DPU_SURF_FORMAT_ARGB1555LE,
    DPU_SURF_FORMAT_BGRA5551BE = DPU_SURF_FORMAT_ARGB1555LE,
    DPU_SURF_FORMAT_ABGR1555LE,
    DPU_SURF_FORMAT_RGBA5551BE = DPU_SURF_FORMAT_ABGR1555LE,
    DPU_SURF_FORMAT_BGRA5551LE,
    DPU_SURF_FORMAT_ARGB1555BE = DPU_SURF_FORMAT_BGRA5551LE,

    DPU_SURF_FORMAT_XRGB1555LE,
    DPU_SURF_FORMAT_BGRX5551BE = DPU_SURF_FORMAT_XRGB1555LE,
    DPU_SURF_FORMAT_XBGR1555LE,
    DPU_SURF_FORMAT_RGBX5551BE = DPU_SURF_FORMAT_XBGR1555LE,

    DPU_SURF_FORMAT_RGB565LE,
    DPU_SURF_FORMAT_BGR565BE = DPU_SURF_FORMAT_RGB565LE,
    DPU_SURF_FORMAT_BGR565LE,
    DPU_SURF_FORMAT_RGB565BE = DPU_SURF_FORMAT_BGR565LE,

    /** used for gray or indexed image buffer */
    DPU_SURF_FORMAT_A8RGB8,
    DPU_SURF_FORMAT_A4RGB4,
    DPU_SURF_FORMAT_GRAY8,
    DPU_SURF_FORMAT_GRAY10,

    /** alpha format */
    DPU_SURF_FORMAT_A8,
    DPU_SURF_FORMAT_A4,
    DPU_SURF_FORMAT_A2,
    DPU_SURF_FORMAT_A1,

    /** black/white buffer */
    DPU_SURF_FORMAT_RGB1,

    /** YUV */
    DPU_SURF_FORMAT_YUYV422,
    DPU_SURF_FORMAT_YVYU422,
    DPU_SURF_FORMAT_UYVY422,
    DPU_SURF_FORMAT_VYUY422,
    DPU_SURF_FORMAT_NV12,
    DPU_SURF_FORMAT_NV21,
    DPU_SURF_FORMAT_YV12,
    DPU_SURF_FORMAT_I420,
    DPU_SURF_FORMAT_NV16,
    DPU_SURF_FORMAT_NV61,
    DPU_SURF_FORMAT_NV12_P010,

    DPU_SURF_FORMAT_INVALID,

} DPU_SURF_FORMAT;

typedef enum {
    /** The surface describes one RGBA image */
    DPU_SURF_COLOR_FORMAT_RGBA            = 0x0,
    /** The surface describes an YUV422 image with one packed YUV buffer: 2 neighbor pixels in a line are described by a common UV component but individual Y components. U comes always before V in memory. */
    DPU_SURF_COLOR_FORMAT_YUV_1PLANE      = 0x1,
    DPU_SURF_COLOR_FORMAT_YUV_2PLANE_420  = 0x2,
    DPU_SURF_COLOR_FORMAT_YUV_3PLANE_420  = 0x3,
    DPU_SURF_COLOR_FORMAT_YUV_2PLANE_422  = 0x4,
} DPU_SURF_COLOR_FORMAT;

/** Color Space */
typedef enum {
    /** Standard RGB color space */
    DPU_SURF_COLOR_SPACE_RGB                        = 0x0,
    /** YUV color space conforming to ITU-R BT.601. Y data in the range [16, 235] and UV data in the range [16, 239]. */
    DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_STUDIO     = 0x1,
    /** YUV color space conforming to ITU-R BT.601. Y data and UV data in the range [0, 255]. Default color space for YUV format. */
    DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_FULL       = 0x2,
    /** YUV color space conforming to ITU-R BT.709. Y data in the range [16, 235] and UV data in the range [16, 239]. */
    DPU_SURF_COLOR_SPACE_YUV_BT709_SWING_STUDIO     = 0x3
} DPU_SURF_COLOR_SPACE;

typedef enum {
    DPU_0_DEGREE =0,
    DPU_90_DEGREE,
    DPU_180_DEGREE,
    DPU_270_DEGREE,
    DPU_FLIP_X,
    DPU_FLIP_Y,
}DPU_SURF_ROT;

/* Blit Blend function */
typedef enum {
    DPU_BF_GL_ZERO                     = 0x0U,
    DPU_BF_GL_ONE                      = 0x1U,
    DPU_BF_GL_SRC_COLOR                = 0x300U,
    DPU_BF_GL_ONE_MINUS_SRC_COLOR      = 0x301U,
    DPU_BF_GL_SRC_ALPHA                = 0x302U,
    DPU_BF_GL_ONE_MINUS_SRC_ALPHA      = 0x303U,
    DPU_BF_GL_DST_ALPHA                = 0x304U,
    DPU_BF_GL_ONE_MINUS_DST_ALPHA      = 0x305U,
    DPU_BF_GL_DST_COLOR                = 0x306U,
    DPU_BF_GL_ONE_MINUS_DST_COLOR      = 0x307U,
    DPU_BF_GL_SRC_ALPHA_SATURATE       = 0x308U,
    DPU_BF_GL_CONSTANT_COLOR           = 0x8001U,
    DPU_BF_GL_ONE_MINUS_CONSTANT_COLOR = 0x8002U,
    DPU_BF_GL_CONSTANT_ALPHA           = 0x8003U,
    DPU_BF_GL_ONE_MINUS_CONSTANT_ALPHA = 0x8004U
} DPU_BF;

/* Blit Blend mode definition */
typedef enum {
    DPU_BM_GL_FUNC_ADD                 = 0x8006U,
    DPU_BM_GL_MIN                      = 0x8007U,
    DPU_BM_GL_MAX                      = 0x8008U,
    DPU_BM_GL_FUNC_SUBTRACT            = 0x800AU,
    DPU_BM_GL_FUNC_REVERSE_SUBTRACT    = 0x800BU,
    DPU_BM_VG_BLEND_SRC                = 0x2000U,
    DPU_BM_VG_BLEND_SRC_OVER           = 0x2001U,
    DPU_BM_VG_BLEND_DST_OVER           = 0x2002U,
    DPU_BM_VG_BLEND_SRC_IN             = 0x2003U,
    DPU_BM_VG_BLEND_DST_IN             = 0x2004U,
    DPU_BM_VG_BLEND_MULTIPLY           = 0x2005U,
    DPU_BM_VG_BLEND_SCREEN             = 0x2006U,
    DPU_BM_VG_BLEND_DARKEN             = 0x2007U,
    DPU_BM_VG_BLEND_LIGHTEN            = 0x2008U,
    DPU_BM_VG_BLEND_ADDITIVE           = 0x2009U
} DPU_BM;

/* Blit Blend mode definition */
typedef enum {
    DPU_PREMUL_SRC_ALPHA                 = 0x9001U,
    DPU_PREMUL_CONST_ALPHA               = 0x9002U
} DPU_PREMUL;

typedef struct _dpuPlane
{
    uint64_t phyAddr;
    uint32_t offset;
#if defined(LINUX)
    int      fd;
    uint32_t fd_offset;
#endif
    uint32_t width;
    uint32_t height;
    uint32_t stride_bytes; ///< in bytes
    uint32_t bpp;          ///< in bits
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
    uint32_t colorBits;
    uint32_t colorShift;

    uint32_t frameWidth;
    uint32_t frameHeight;
    uint32_t swapDirection;
    uint32_t startX;
    uint32_t startY;
    uint32_t deltaX;
    uint32_t deltaY;
    uint32_t layerXOffset;
    uint32_t layerYOffset;
    uint32_t clipXOffset;
    uint32_t clipYOffset;

    uint32_t control;
}dpuPlane, *dpuPlanePtr;

typedef struct _dpuSurf
{
    uint32_t tiling;
    uint32_t width;
    uint32_t height;
    uint32_t bpp; //in bytes
    uint32_t format;
    uint32_t left;
    uint32_t top;
    uint32_t right;
    uint32_t bottom;
    uint32_t constColor;
    uint32_t rot;
    uint32_t colorFormat;
    uint32_t colorSpace;
    uint32_t validYUVPlane;
    uint32_t deinterlace;

    dpuPlane plane[3];
}dpuSurf, *dpuSurfPtr;

typedef struct _dpuWarpCoord
{
    uint32_t format;
    uint32_t arb_start_x;
    uint32_t arb_start_y;
    uint32_t arb_delta;

    dpuPlane map;
}dpuWarpCoord, *dpuWarpCoordPtr;

typedef struct _dpuState
{
    uint32_t flag;
    uint32_t ditherEnable;
    uint32_t blendEnable;
    uint32_t srcColorBlendFunc;
    uint32_t dstColorBlendFunc;
    uint32_t srcAlphaBlendFunc;
    uint32_t dstAlphaBlendFunc;
    uint32_t colorBlendMode;
    uint32_t alphaBlendMode;
    uint32_t blendConstColor;
    uint32_t vscalerPhaseOffset;
    uint32_t hscalerFactor;
    uint32_t vscalerFactor;
    uint32_t houtputSize;
    uint32_t voutputSize;
}dpuState, *dpuStatePtr;


typedef struct _dpuBlockState
{
    uint32_t state;
    uint32_t primSel;
    uint32_t secSel;
    uint32_t tertSel;
}dpuBlockState, *dpuBlockStatePtr;

typedef struct _dpuHwState
{
    dpuBlockState fetchDecode;
    dpuBlockState fetchPersp;
    dpuBlockState fetchEco;
    dpuBlockState store;
    dpuBlockState rop;
    dpuBlockState matrix;
    dpuBlockState hscaler;
    dpuBlockState vscaler;
    dpuBlockState blitblend;
    uint32_t  burst_length;
    uint32_t  burst_bufnum;
}dpuHwState, *dpuHwStatePtr;

typedef struct be_blit_cfg blitConfig, *blitConfigPtr;

typedef struct _dpuCtx
{
    dpuSurf src;
    dpuSurf sec;
    dpuSurf dst;
    dpuWarpCoord coord;
    dpuState state;
    dpuHwState hwState;
    blitConfig blitCfg;
    DPU_SURF_COLOR_SPACE colorSpace;
    uint32_t baseAddrOffset;
    int32_t fd;
    uint8_t dpu_version;
}dpuCtx, *dpuCtxPtr;


enum {
    DPU_BUF_SYNC_TO_CPU,
    DPU_BUF_SYNC_TO_DEVICE,
    DPU_BUF_SYNC_TO_BOTH,
};

int DpuInit(dpuCtxPtr* ppCtx);
int DpuUninit(dpuCtxPtr pCtx);

int DpuDispatch(dpuCtxPtr pCtx, int imxdpu_id);
int DpuFlush(dpuCtxPtr pCtx);
int DpuWaitCompletion(dpuCtxPtr pCtx, int imxdpu_id);
int DpuSetSourceDeinterlace(dpuCtxPtr pCtx, uint32_t deinterlace);
int DpuSetYUVConversionMode(dpuCtxPtr pCtx, DPU_SURF_COLOR_SPACE mode);
int DpuSetSource(dpuCtxPtr pCtx, enum g2d_tiling, uint32_t width, uint32_t height,
                  uint32_t stride,uint64_t phyAddr,
                  DPU_SURF_FORMAT format, DPU_SURF_ROT rot);
int DpuSetSourcePlane(dpuCtxPtr pCtx, uint32_t stride, uint64_t phyAddr, uint32_t id);
int DpuSetSourceRec(dpuCtxPtr pCtx, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom);

int DpuSetSecSource(dpuCtxPtr pCtx, uint32_t width, uint32_t height,
                     uint32_t stride,uint64_t phyAddr,
                     DPU_SURF_FORMAT format, DPU_SURF_ROT rot);
int DpuSetSecSourceRec(dpuCtxPtr pCtx, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom);
#if defined(LINUX)
int DpuSetSrcPlaneFd(dpuCtxPtr pCtx, int *src_plane_fd, uint32_t *src_plane_offset);
#endif

int DpuSetDst(dpuCtxPtr pCtx, uint32_t width, uint32_t height,
               uint32_t stride,uint64_t phyAddr,
               DPU_SURF_FORMAT format, DPU_SURF_ROT rot);
int DpuSetDstPlane(dpuCtxPtr pCtx, uint32_t stride, uint64_t phyAddr, uint32_t id);
int DpuSetDstRec(dpuCtxPtr pCtx, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom);
#if defined(LINUX)
int DpuSetDstPlaneFd(dpuCtxPtr pCtx, int *dst_plane_fd, uint32_t *dst_plane_offset);
#endif

int DpuSetMatrixElements(dpuCtxPtr pCtx, const uint32_t *in_matrix);

int DpuClearColor(dpuCtxPtr pCtx, uint32_t rgba8888);
int DpuBlit(dpuCtxPtr pCtx);

int DpuEnableAlphaBlend(dpuCtxPtr pCtx, DPU_BF srcColorBF, DPU_BF dstColorBF,DPU_BF srcAlphaBF, DPU_BF dstAlphaBF, DPU_BM colorBM, DPU_BM alphaBM, uint32_t constColor);
int DpuDisableAlphaBlend(dpuCtxPtr pCtx);

int DpuEnableSourceConstColor(dpuCtxPtr pCtx, uint32_t rgba8888);
int DpuDisableSourceConstColor(dpuCtxPtr pCtx);

int DpuEnableStretch(dpuCtxPtr pCtx, uint32_t srcH, uint32_t dstH, uint32_t srcV, uint32_t dstV, DPU_SURF_ROT rot);
int DpuDisableStretch(dpuCtxPtr pCtx);

int DpuEnableSourcePremul(dpuCtxPtr pCtx, uint32_t rgba8888, DPU_PREMUL type);
int DpuDisableSourcePremul(dpuCtxPtr pCtx);

int DpuEnableSecPremul(dpuCtxPtr pCtx, uint32_t rgba8888, DPU_PREMUL type);
int DpuDisableSecPremul(dpuCtxPtr pCtx);

int DpuEnableSourceGlobalAlpha(dpuCtxPtr pCtx, uint8_t global_alpha);
int DpuDisableSourceGlobalAlpha(dpuCtxPtr pCtx);
int DpuEnableSecGlobalAlpha(dpuCtxPtr pCtx, uint8_t global_alpha);
int DpuDisableSecGlobalAlpha(dpuCtxPtr pCtx);

int DpuEnableMultiblit(dpuCtxPtr pCtx);
int DpuDisableMultiblit(dpuCtxPtr pCtx);

int DpuEnableCscMatrix(dpuCtxPtr pCtx);
int DpuDisableCscMatrix(dpuCtxPtr pCtx);

int DpuEnableRotationWorkaround(dpuCtxPtr pCtx);
int DpuDisableRotationWorkaround(dpuCtxPtr pCtx);

#if defined(LINUX)
int DpuEnableDmaFd(dpuCtxPtr pCtx);
int DpuDisableDmaFd(dpuCtxPtr pCtx);
#endif

int DpuGetRotStripNumber(dpuCtxPtr pCtx);
int DpuRotStripBlit(dpuCtxPtr pCtx, int stripIdx);

int DpuGetDeviceNum(dpuCtxPtr pCtx);
int DpuGetDeviceVersion(dpuCtxPtr pCtx);

int DpuGetFenceFD(dpuCtxPtr pCtx);
int DpuSyncBuf(dpuCtxPtr pCtx, int dmabuf, int direction);

int DpuSetWarpCoord(dpuCtxPtr pCtx, uint64_t phyAddr, uint32_t format,
                    uint16_t width, uint16_t height, uint16_t bpp);
int DpuSetWarpCoordExtraParams(dpuCtxPtr pCtx, uint32_t arb_start_x,
                               uint32_t arb_start_y, uint32_t arb_delta);
int DpuSetWarpCoordStripe(dpuCtxPtr pCtx, uint32_t stripe_offset, uint32_t stripe_width);
int DpuDisableWarp(dpuCtxPtr pCtx);

int DpuGetDeviceFD(void);
#endif
