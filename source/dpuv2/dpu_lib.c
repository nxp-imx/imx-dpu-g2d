/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2025 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * dpu_lib.c
 * dpu lib implements the intermediate BLT interface exposed to G2D library for IMX9
 */

#include <stdio.h>
#include <stdlib.h>
#if !defined(CORTEX_M7)
#include <sys/mman.h>
#include <sys/ioctl.h>
#endif
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <pthread.h>
#include <string.h>
#include <math.h>
#include <strings.h>
#include <stdbool.h>
#include <limits.h>
#include <assert.h>

#include "g2dExt.h"
#include "dpu_lib.h"
#include "dpu_ioctl.h"
#include "g2d_macros.h"

#if defined(__QNX__)
#include <screen/screen.h>
#include <WF/wfd.h>
#include <WF/wfdext.h>
#endif

static int fd = -1;
static int openCount=0;
#if defined(LINUX) || defined(__QNX__)
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
#endif

#define IS_PACKED_YUV(fmt) (fmt == DPU_SURF_FORMAT_YUYV422 || \
                            fmt == DPU_SURF_FORMAT_YVYU422 || \
                            fmt == DPU_SURF_FORMAT_UYVY422 || \
                            fmt == DPU_SURF_FORMAT_VYUY422)
#define IS_PLANAR_YUV(fmt) (fmt == DPU_SURF_FORMAT_NV12 || \
                            fmt == DPU_SURF_FORMAT_NV21 || \
                            fmt == DPU_SURF_FORMAT_NV16 || \
                            fmt == DPU_SURF_FORMAT_NV61 || \
                            fmt == DPU_SURF_FORMAT_I420 || \
                            fmt == DPU_SURF_FORMAT_YV12 || \
                            fmt == DPU_SURF_FORMAT_NV12_P010)
#define IS_YUV(fmt)        (IS_PACKED_YUV(fmt) || IS_PLANAR_YUV(fmt))

#define DBG_DEBUG		3
#define DBG_INFO		2
#define DBG_WARNING		1
#define DBG_ERR			0

static int debug_level = DBG_ERR;
#define dbg(flag, fmt, args...)	{ if(flag <= debug_level)  g2d_printf("%s:%d "fmt, __FILE__, __LINE__,##args);}

static inline void EnableFlag(dpuCtxPtr pCtx, unsigned flag)
{
    pCtx->state.flag |= flag;
}

static inline void DisableFlag(dpuCtxPtr pCtx, unsigned flag)
{
    pCtx->state.flag &= ~flag;
}

static void DpuSetReg(uint32_t *regVal,uint32_t val,uint32_t shift,uint32_t mask)
{
    *regVal=(*regVal & ~(mask))|((val<<shift) & mask);
}

/**
 * This function checks if it is possible to use fast fill.
 * For 32 bpp fast fill operation (doubles maximum fill rate):
 *    Set DestinationBufferAttributes.BitsPerPixel of the destination buffer to 64 bpp.
 *    Setup source plane width to half the of the actual buffer dimension.
 * In that case the 32-bit constant color value is converted to 64-bit fill value by replication into high and low word.
 * The destination rectangle must have even coordinates.
 * @param   pPlane  Pointer to the destination plane
 * @return  Execution status.
 * @retval  true  Fast fill can be used.
 * @retval  false Use normal fill
 */
static inline bool DpuCheckFastFill(dpuPlanePtr pPlane) {
    if(pPlane->bpp != 32) {
        return false;
    }
    if(pPlane->right != EVEN_ALIGN(pPlane->right)) {
        return false;
    }
    if(pPlane->left != EVEN_ALIGN(pPlane->left)) {
        return false;
    }
    return true;
}

static int DpuFloat2sFix(float fIn,uint32_t intBits,uint32_t fractionBits,
                               uint32_t shift,uint32_t *val)
{
    int32_t ret;
    uint32_t retU;

    fIn *= (float)(1U << fractionBits);
    if (fIn > DPU_FLOAT_ZERO)
    {
        fIn += DPU_FLOAT_HALF;
    }
    else
    {
        fIn -= DPU_FLOAT_HALF;
    }
    ret = (int32_t)(fIn);
    if (ret < 0)
    {
    /* for symmetry reason we report the same error like on positive direction
       although we can support one more value. */
        if (( ((uint32_t)(-ret)) & (0xffffffffU << (intBits + fractionBits)) ) != 0U)
        {
            return -1;
        }
        retU = (uint32_t)ret;
        if ((intBits + fractionBits) < 32U)
        {
            retU &= ((1U << (intBits + fractionBits)) - 1U);
        }
    }
    else
    {
        retU = (uint32_t)ret;
        if (( retU & (0xffffffffU << (intBits + fractionBits)) ) != 0U)
        {
            return -1;
        }
    }
    retU <<= shift;
    *val = retU;
    return 0;
}

static int DpuFloat2sFixDown(float fIn, uint32_t intBits, uint32_t fractionBits,
                             uint32_t shift, uint32_t *val)
{
    int32_t ret;
    uint32_t retU;
    float fInFraq;

    dbg(DBG_INFO, "param fIn:%f\n",fIn);
    fIn *= (float)(1U << fractionBits);
    fInFraq = fIn - (float)floorf(fIn);
    if (fInFraq != DPU_FLOAT_HALF)
    {
        if (fIn > DPU_FLOAT_ZERO)
        {
            fIn += DPU_FLOAT_HALF;
        }
        else
        {
            fIn -= DPU_FLOAT_HALF;
        }
    }
    ret = (int32_t)(fIn);
    dbg(DBG_INFO, "fIn:%f\n",fIn);
    if (ret < 0)
    {
    /* for symmetry reason we report the same error like on positive direction
       although we can support one more value. */
        if (( ((uint32_t)(-ret)) & (0xffffffffU << (intBits + fractionBits)) ) != 0U)
        {
            return -1;
        }
        retU = (uint32_t)ret;
        if ((intBits + fractionBits) < 32U)
        {
            retU &= ((1U << (intBits + fractionBits)) - 1U);
        }
    }
    else
    {
        retU = (uint32_t)ret;
        if (( retU & (0xffffffffU << (intBits + fractionBits)) ) != 0U)
        {
            return -1;
        }
    }
    retU <<= shift;
    *val = retU;
    return 0;
}

/**
 * Create and initialize the dpu context.
 * @param   ppCtx  Pointer to the dpu context handle to initialize.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuInit(dpuCtxPtr* ppCtx)
{
    dpuCtxPtr pCtx=NULL;

    if(ppCtx==NULL)
    {
        dbg(DBG_ERR, "invalid handle\n");
        return -1;
    }
    pCtx = (dpuCtxPtr)calloc(1, sizeof(dpuCtx));
    if(pCtx==NULL)
    {
        dbg(DBG_ERR, "failed to alloc dpuCtx\n");
        return -1;
    }
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_lock(&lock);
#endif
    if (++openCount == 1) {
        fd = dpuOpen();
        if (fd < 0) {
            dbg(DBG_ERR, "open file error.\n");
            --openCount;
#if defined(LINUX) || defined(__QNX__)
            pthread_mutex_unlock(&lock);
#endif
            free(pCtx);
            return -1;
        }
        dbg(DBG_DEBUG, "open file fd:%d\n",pCtx->fd);
    }
    pCtx->fd=fd;
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_unlock(&lock);
#endif
    *ppCtx = pCtx;

    return 0;
}

/**
 * Destroy the dpu context.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuUninit(dpuCtxPtr pCtx)
{
    if(pCtx == NULL)
    {
        dbg(DBG_ERR, "invalid dpuCtxPtr\n");
        return -1;
    }
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_lock(&lock);
#endif
    if(openCount==0)
    {
#if defined(LINUX) || defined(__QNX__)
        pthread_mutex_unlock(&lock);
#endif
        return 0;
    }
    if(--openCount==0)
    {
	dpuClose(fd);
        fd=-1;
    }
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_unlock(&lock);
#endif
    free(pCtx);
    return 0;
}

/**
 * Set source surface parameters.
 * This function will setup only plane 0 of the source surface.
 * @param   pCtx    Dpu context handle.
 * @param   tiling  Tiling of the source surface (see enum g2d_tiling)
 * @param   width   Width of the source surface
 * @param   height  Height of the source surface
 * @param   stride  Stride of the source surface (plane 0) in bytes.
 *                  If zero is passed, stride will be calculated from width and format.
 * @param   phyAddr Physical address of the source surface (plane 0)
 * @param   format  Format of the source surface
 * @param   rot     Rotation of the source surface.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSource(dpuCtxPtr pCtx,
                 enum g2d_tiling tiling,
                 uint32_t width,
                 uint32_t height,
                 uint32_t stride,
                 uint64_t phyAddr,
                 DPU_SURF_FORMAT format,
                 DPU_SURF_ROT rot)
{
    if(phyAddr==0) {
        DisableFlag(pCtx, USE_SRC_BUF);
    } else {
        EnableFlag(pCtx, USE_SRC_BUF);
    }
    memset(&pCtx->src,0x0,sizeof(dpuSurf));
    pCtx->src.plane[0].phyAddr=phyAddr;
    pCtx->src.tiling = tiling;
    pCtx->src.width=width;
    pCtx->src.height=height;
    pCtx->src.plane[0].stride_bytes = stride;
    pCtx->src.format=format;
    pCtx->src.rot=rot;
    pCtx->src.left=0;
    pCtx->src.top=0;
    pCtx->src.right=width;
    pCtx->src.bottom=height;
    return 0;
}

/**
 * Set index of the interlaced field.
 * @param   pCtx  Dpu context handle.
 * @param   deinterlace Index of the interlaced field (0 = even, 1 = odd)
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSourceDeinterlace(dpuCtxPtr pCtx, uint32_t deinterlace)
{
    pCtx->src.deinterlace = deinterlace;
    return 0;
}

/**
 * Set color conversion mode for YUV.
 * @param   pCtx  Dpu context handle.
 * @param   mode  Color space mode for YUV conversion (0x0 = off, 0x1 = bt.601, 0x2 = bt.601-FR, 0x3 = bt.709)
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetYUVConversionMode(dpuCtxPtr pCtx, DPU_SURF_COLOR_SPACE mode)
{
    pCtx->colorSpace = mode;
    return 0;
}

/**
 * Setup a selected plane of the source surface.
 * @param   pCtx    Dpu context handle.
 * @param   stride  Stride of the source surface in bytes
 *                  If zero is passed, stride will be calculated from width and format of the surface.
 * @param   phyAddr Physical address of the source surface.
 * @param   id  Index of the plane to setup (0, 1, 2)
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSourcePlane(dpuCtxPtr pCtx, uint32_t stride, uint64_t phyAddr, uint32_t id)
{
    if(id >= 3)
    {
        dbg(DBG_ERR, "invalid Plane id:%d\n",id);
        return -1;
    }
    pCtx->src.plane[id].phyAddr=phyAddr;
    pCtx->src.plane[id].stride_bytes = stride;
    return 0;
}

/**
 * Setup the rectangle  of the source surface.
 * @param   pCtx    Dpu context handle.
 * @param   left    Left side of the source rectangle
 * @param   top     Top side of the source rectangle
 * @param   right   Right side of the source rectangle
 * @param   bottom  Bottom side of the source rectangle
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSourceRec(dpuCtxPtr pCtx, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom)
{
    pCtx->src.left=left;
    pCtx->src.top=top;
    pCtx->src.right=right;
    pCtx->src.bottom=bottom;
    return 0;
}

/**
 * Set the secondary source surface parameters.
 * This function will setup only plane 0 of the secondary source surface.
 * @param   pCtx    Dpu context handle.
 * @param   width   Width of the source surface
 * @param   height  Height of the source surface
 * @param   stride  Stride of the source surface (plane 0) in bytes
 *                  If zero is passed, stride will be calculated from width and format.
 * @param   phyAddr Physical address of the source surface (plane 0)
 * @param   format  Format of the source surface
 * @param   rot     Rotation of the source surface.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSecSource(dpuCtxPtr pCtx,
                    uint32_t width,
                    uint32_t height,
                    uint32_t stride,
                    uint64_t phyAddr,
                    DPU_SURF_FORMAT format,
                    DPU_SURF_ROT rot)
{
    if(phyAddr==0) {
        DisableFlag(pCtx, USE_SRC_BUF);
    } else {
        EnableFlag(pCtx, USE_SRC_BUF);
    }
    memset(&pCtx->sec,0x0,sizeof(dpuSurf));
    pCtx->sec.plane[0].phyAddr=phyAddr;
    pCtx->sec.tiling=G2D_LINEAR;
    pCtx->sec.width=width;
    pCtx->sec.height=height;
    pCtx->sec.plane[0].stride_bytes = stride;
    pCtx->sec.format=format;
    pCtx->sec.rot=rot;
    pCtx->sec.left=0;
    pCtx->sec.top=0;
    pCtx->sec.right=width;
    pCtx->sec.bottom=height;
    return 0;
}

/**
 * Setup the rectangle  of the secondary source surface.
 * @param   pCtx    Dpu context handle.
 * @param   left    Left side of the source rectangle
 * @param   top     Top side of the source rectangle
 * @param   right   Right side of the source rectangle
 * @param   bottom  Bottom side of the source rectangle
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSecSourceRec(dpuCtxPtr pCtx, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom)
{
    pCtx->sec.left=left;
    pCtx->sec.top=top;
    pCtx->sec.right=right;
    pCtx->sec.bottom=bottom;
    return 0;
}

#if defined(LINUX)
/**
 * Setup the plane fd and offset of the source surface.
 * @param   pCtx              Dpu context handle.
 * @param   src_plane_fd      Plane fd array of the source buffer
 * @param   src_plane_offset  Plane offset array of the source buffer
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetSrcPlaneFd(dpuCtxPtr pCtx, int *src_plane_fd, uint32_t *src_plane_offset)
{
    int i;

    for (i = 0; i < 3; i++) {
        pCtx->src.plane[i].fd = src_plane_fd[i];
        pCtx->src.plane[i].fd_offset = src_plane_offset[i];
    }

    return 0;
}
#endif

/**
 * Enable and setup alphablending of the blit.
 * SRC corresponds to primary, DST to secondary.
 * @param   pCtx        Dpu context handle.
 * @param   srcColorBF  Source color blending function
 * @param   dstColorBF  Destination color blending function
 * @param   srcAlphaBF  Source alpha channel blending function
 * @param   dstAlphaBF  Destination alpha channel blending function
 * @param   colorBM     Blending mode for color
 * @param   alphaBM     Blending mode for alpha channel
 * @param   constColor  Constant color used for blending
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableAlphaBlend(dpuCtxPtr pCtx, DPU_BF srcColorBF, DPU_BF dstColorBF, DPU_BF srcAlphaBF, DPU_BF dstAlphaBF, DPU_BM colorBM, DPU_BM alphaBM, uint32_t constColor)
{
    EnableFlag(pCtx, USE_BLEND);
    pCtx->state.srcColorBlendFunc=srcColorBF;
    pCtx->state.dstColorBlendFunc=dstColorBF;
    pCtx->state.srcAlphaBlendFunc=srcAlphaBF;
    pCtx->state.dstAlphaBlendFunc=dstAlphaBF;
    pCtx->state.colorBlendMode=colorBM;
    pCtx->state.alphaBlendMode=alphaBM;
    pCtx->state.blendConstColor=constColor;
    return 0;
}

/**
 * Disable alphablending of the blit.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableAlphaBlend(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_BLEND);
    return 0;
}

/**
 * Enable stretching of the blit.
 * This function calculates horizontal and vertical scaling factor for a given blit.
 * @param   pCtx    Dpu context handle.
 * @param   srcH    Horizontal size of the source rectangle
 * @param   dstH    Horizontal size of the destination rectangle
 * @param   srcV    Vertical size of the source rectangle
 * @param   dstV    Vertical size of the destination rectangle
 * @param   rot     Requested rotation
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableStretch(dpuCtxPtr pCtx, uint32_t srcH, uint32_t dstH, uint32_t srcV, uint32_t dstV, DPU_SURF_ROT rot)
{
    float hFactor=0.0,vFactor=0.0;

    if(rot == DPU_90_DEGREE || rot == DPU_270_DEGREE)
    {
        uint32_t tmp=srcH;
        srcH = srcV;
        srcV = tmp;
    }

    EnableFlag(pCtx, USE_SCALER);
    if(srcH<=dstH)
    {
        hFactor=(float)srcH/(float)dstH;
        EnableFlag(pCtx, USE_HSCALER_UP);
    }
    else
    {
        hFactor=(float)dstH/(float)srcH;
    }

    if(srcV<=dstV)
    {
        vFactor=(float)srcV/(float)dstV;
        EnableFlag(pCtx, USE_VSCALER_UP);
    }
    else
    {
        vFactor=(float)dstV/(float)srcV;
    }
    pCtx->state.houtputSize=dstH;
    pCtx->state.voutputSize=dstV;
    /* Scale factor values are in unsigned fixed-point 1.19 notation */
    DpuFloat2sFix(hFactor,1,19,0,&(pCtx->state.hscalerFactor));
    DpuFloat2sFix(vFactor,1,19,0,&(pCtx->state.vscalerFactor));
    DpuFloat2sFix(0.25,2,19,0,&(pCtx->state.vscalerPhaseOffset));

    dbg(DBG_INFO, "==factor: hFactor:%f 0x%08x vFactor:%f 0x%08x\n",hFactor,pCtx->state.hscalerFactor,vFactor,pCtx->state.vscalerFactor);

    return 0;
}

/**
 * Disable stretching of the blit.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableStretch(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_SCALER);
    DisableFlag(pCtx, USE_HSCALER_UP);
    DisableFlag(pCtx, USE_VSCALER_UP);
    return 0;
}

/**
 * Enable and setup constant source color.
 * @param   pCtx      Dpu context handle.
 * @param   rgba8888  Value of the constant source color in RGBA format.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableSourceConstColor(dpuCtxPtr pCtx, uint32_t rgba8888)
{
    pCtx->src.constColor=rgba8888;
    EnableFlag(pCtx, USE_SRC_CONST_COLOR);
    return 0;
}

/**
 * Disable constant source color.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableSourceConstColor(dpuCtxPtr pCtx)
{
    pCtx->src.constColor=0;
    DisableFlag(pCtx, USE_SRC_CONST_COLOR);
    return 0;
}

/**
 * Enable and setup the premultiplid alpha for the source
 * @param   pCtx      Dpu context handle.
 * @param   rgba8888  Value of the constant source color in RGBA format.
 * @param   type    Type of the permultiplied alpha.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableSourcePremul(dpuCtxPtr pCtx, uint32_t rgba8888, DPU_PREMUL type)
{
    pCtx->src.constColor=rgba8888;
    if(DPU_PREMUL_SRC_ALPHA==type) {
        EnableFlag(pCtx, USE_SRC_PREMUL_SRC_ALPHA);
    } else if(DPU_PREMUL_CONST_ALPHA==type) {
        EnableFlag(pCtx, USE_SRC_PREMUL_CONST_ALPHA);
    } else {
        dbg(DBG_INFO, "invalid premul %x\n",type);
        return -1;
    }
    return 0;
}

/**
 * Disable the premultiplid alpha for the source
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableSourcePremul(dpuCtxPtr pCtx)
{
    pCtx->src.constColor=0;
    DisableFlag(pCtx, USE_SRC_PREMUL_SRC_ALPHA);
    DisableFlag(pCtx, USE_SRC_PREMUL_CONST_ALPHA);
    return 0;
}

/**
 * Enable and setup the premultiplid alpha for the secondary source
 * @param   pCtx      Dpu context handle.
 * @param   rgba8888  Value of the constant source color in RGBA format.
 * @param   type    Type of the permultiplied alpha.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableSecPremul(dpuCtxPtr pCtx, uint32_t rgba8888, DPU_PREMUL type)
{
    pCtx->sec.constColor=rgba8888;
    pCtx->dst.constColor=rgba8888;
    if(DPU_PREMUL_SRC_ALPHA==type) {
        EnableFlag(pCtx, USE_SEC_PREMUL_SRC_ALPHA);
    } else if(DPU_PREMUL_CONST_ALPHA==type) {
        EnableFlag(pCtx, USE_SEC_PREMUL_CONST_ALPHA);
    } else {
        dbg(DBG_INFO, "invalid premul %x\n",type);
        return -1;
    }
    return 0;
}

/**
 * Disable the premultiplid alpha for the secondary source
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuDisableSecPremul(dpuCtxPtr pCtx)
{
    pCtx->sec.constColor=0;
    pCtx->dst.constColor=0;
    DisableFlag(pCtx, USE_SEC_PREMUL_SRC_ALPHA);
    DisableFlag(pCtx, USE_SEC_PREMUL_CONST_ALPHA);
    return 0;
}

/**
 * Enable and setup the global alpha for the source
 * @param   pCtx      Dpu context handle.
 * @param   global_alpha  Value of the global alpha (0..255)
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuEnableSourceGlobalAlpha(dpuCtxPtr pCtx, uint8_t global_alpha)
{
    EnableFlag(pCtx, USE_SRC_CONST_ALPHA);
    pCtx->src.constColor=global_alpha;
    return 0;
}

/**
 * Disable the global alpha for the source
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuDisableSourceGlobalAlpha(dpuCtxPtr pCtx)
{
    pCtx->src.constColor=0;
    DisableFlag(pCtx, USE_SRC_CONST_ALPHA);
    return 0;
}

/**
 * Enable and setup the global alpha for the secondary source
 * @param   pCtx      Dpu context handle.
 * @param   global_alpha  Value of the global alpha (0..255)
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuEnableSecGlobalAlpha(dpuCtxPtr pCtx, uint8_t global_alpha)
{
    EnableFlag(pCtx, USE_SEC_CONST_ALPHA);
    pCtx->dst.constColor= global_alpha;
    return 0;
}

/**
 * D Disable the global alpha for the secondary source
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuDisableSecGlobalAlpha(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_SEC_CONST_ALPHA);
    return 0;
}


/**
 * Enable multiblit
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableMultiblit(dpuCtxPtr pCtx)
{
    EnableFlag(pCtx, USE_SEC_SOURCE);
    return 0;
}

/**
 * Disable multiblit
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableMultiblit(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_SEC_SOURCE);
    return 0;
}

/**
 * Enable color space conversion matrix
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuEnableCscMatrix(dpuCtxPtr pCtx)
{
    EnableFlag(pCtx, USE_CSC_MATRIX);

    return 0;
}

/**
 * Disable color space conversion matrix
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableCscMatrix(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_CSC_MATRIX);

    return 0;
}
/**
 * Enable the workaround for more efficient memory access for the 90/270deg rotation.
 * This will split the source rectangle into strips, each 16 pixels high.
 * Only usable when no scaling and for RGB formats.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuEnableRotationWorkaround(dpuCtxPtr pCtx)
{
    EnableFlag(pCtx, USE_90_270_ROT_WORKAROUND);
    return 0;
}

/**
 * Disable the workaround for the 90/270deg rotation.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */

int DpuDisableRotationWorkaround(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_90_270_ROT_WORKAROUND);
    return 0;
}

#if defined(LINUX)
/**
 * Enable dmabuf fd and offset instead of physical address for source/destination surface.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuEnableDmaFd(dpuCtxPtr pCtx)
{
    EnableFlag(pCtx, USE_DMA_FD);
    return 0;
}

/**
 * Disable dmabuf fd and offset, use physical address for source/destination surface.
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  0   Success.
 */
int DpuDisableDmaFd(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_DMA_FD);
    return 0;
}
#endif

/**
 * Set destination surface parameters.
 * This function will setup only plane 0 of the source surface.
 * @param   pCtx    Dpu context handle.
 * @param   width   Width of the destination surface
 * @param   height  Height of the destination surface
 * @param   stride  Stride of the destination surface in bytes
 *                  If zero is passed, stride will be calculated from width and format.
 * @param   phyAddr Physical address of the destination surface
 * @param   format  Format of the destination surface
 * @param   rot     Rotation of the destination surface.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetDst(dpuCtxPtr pCtx,
              uint32_t width,
              uint32_t height,
              uint32_t stride,
              uint64_t phyAddr,
              DPU_SURF_FORMAT format,
              DPU_SURF_ROT rot)
{
    memset(&pCtx->dst,0x0,sizeof(dpuSurf));
    pCtx->dst.plane[0].phyAddr=phyAddr;
    pCtx->dst.tiling=G2D_LINEAR;
    pCtx->dst.width=width;
    pCtx->dst.height=height;
    pCtx->dst.plane[0].stride_bytes = stride;
    pCtx->dst.format=format;
    pCtx->dst.rot=rot;
    pCtx->dst.left=0;
    pCtx->dst.top=0;
    pCtx->dst.right=width;
    pCtx->dst.bottom=height;
    return 0;
}

/**
 * Setup a selected plane of the destination surface.
 * @param   pCtx    Dpu context handle.
 * @param   stride  Stride of the destination surface in bytes
 *                  If zero is passed, stride will be calculated from width and format of the surface.
 * @param   phyAddr Physical address of the destination surface.
 * @param   id  Index of the plane to setup (0, 1, 2)
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetDstPlane(dpuCtxPtr pCtx, uint32_t stride, uint64_t phyAddr, uint32_t id)
{
    if(id >= 3)
    {
        dbg(DBG_ERR, "invalid Plane id:%d\n",id);
        return -1;
    }
    pCtx->dst.plane[id].phyAddr=phyAddr;
    pCtx->dst.plane[id].stride_bytes = stride;
    return 0;
}

/**
 * Setup the rectangle  of the destination surface.
 * @param   pCtx    Dpu context handle.
 * @param   left    Left side of the destination rectangle
 * @param   top     Top side of the destination rectangle
 * @param   right   Right side of the destination rectangle
 * @param   bottom  Bottom side of the destination rectangle
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetDstRec(dpuCtxPtr pCtx, uint32_t left, uint32_t top, uint32_t right, uint32_t bottom)
{
    pCtx->dst.left=left;
    pCtx->dst.top=top;
    pCtx->dst.right=right;
    pCtx->dst.bottom=bottom;
    return 0;
}

#if defined(LINUX)
/**
 * Setup the plane fd and offset of the destination surface.
 * @param   pCtx              Dpu context handle.
 * @param   dst_plane_fd      Plane fd array of the destination buffer
 * @param   dst_plane_offset  Plane offset array of the destination buffer
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetDstPlaneFd(dpuCtxPtr pCtx, int *dst_plane_fd, uint32_t *dst_plane_offset)
{
    int i;

    for (i = 0; i < 3; i++) {
        pCtx->dst.plane[i].fd = dst_plane_fd[i];
        pCtx->dst.plane[i].fd_offset = dst_plane_offset[i];
    }

    return 0;
}
#endif

/**
 * Setup a plane for requested rotation.
 * @param   pPlane  Pointer to a plane to setup.
 * @param   xFactor Ratio of pixels to bytes in x axis.
 * @param   yFactor Ratio of pixels to bytes in x axis.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuGetRotParam(uint32_t rot, dpuPlanePtr pPlane, uint32_t xFactor, uint32_t yFactor)
{
    switch(rot)
    {
        case DPU_0_DEGREE:
        default:
            pPlane->frameWidth=(pPlane->right-pPlane->left)*xFactor-1;
            pPlane->frameHeight=(pPlane->bottom-pPlane->top)*yFactor-1;
            pPlane->swapDirection=0;
            pPlane->layerXOffset = 0;
            pPlane->layerYOffset = 0;
            pPlane->startX = 0;
            pPlane->startY = 0;
            /* DeltaX/Y values are given in signed fixed-point 4.2 two's complement notation */
            DpuFloat2sFix(1.0f/xFactor,4,2,0,&pPlane->deltaX);
            DpuFloat2sFix(1.0f/yFactor,4,2,0,&pPlane->deltaY);
            break;
        case DPU_90_DEGREE:
            /*swap width and height*/
            pPlane->frameWidth=(pPlane->bottom-pPlane->top)*yFactor-1;
            pPlane->frameHeight=(pPlane->right-pPlane->left)*xFactor-1;
            pPlane->swapDirection=1;
            /*substract original height*/
            if(yFactor == 1){
                DpuFloat2sFixDown(-(float)(pPlane->bottom-pPlane->top-1),15,0,0,&pPlane->layerYOffset);
                pPlane->startY = 0;
            } else {
                DpuFloat2sFixDown(-(float)(pPlane->bottom-pPlane->top),15,0,0,&pPlane->layerYOffset);
                DpuFloat2sFixDown(-1.0f,15,0,0,&pPlane->startY);
            }
            pPlane->layerXOffset = 0;
            pPlane->startX = 0;
            /* DeltaX/Y values are given in signed fixed-point 4.2 two's complement notation */
            DpuFloat2sFix(-1.0f/yFactor,4,2,0,&pPlane->deltaX);
            DpuFloat2sFix(1.0f/xFactor,4,2,0,&pPlane->deltaY);
            break;
        case DPU_180_DEGREE:
            pPlane->frameWidth=(pPlane->right-pPlane->left)*xFactor-1;
            pPlane->frameHeight=(pPlane->bottom-pPlane->top)*yFactor-1;
            pPlane->swapDirection=0;
            if(xFactor == 1){
                DpuFloat2sFixDown(-(float)(pPlane->right-pPlane->left-1),15,0,0,&pPlane->layerXOffset);
                pPlane->startX = 0;
            } else {
                DpuFloat2sFixDown(-(float)(pPlane->right-pPlane->left),15,0,0,&pPlane->layerXOffset);
                DpuFloat2sFixDown(-1.0f,15,0,0,&pPlane->startX);
            }
            if(yFactor == 1){
                DpuFloat2sFixDown(-(float)(pPlane->bottom-pPlane->top-1),15,0,0,&pPlane->layerYOffset);
                pPlane->startY = 0;
            } else {
                DpuFloat2sFixDown(-(float)(pPlane->bottom-pPlane->top),15,0,0,&pPlane->layerYOffset);
                DpuFloat2sFixDown(-1.0f,15,0,0,&pPlane->startY);
            }
            /* DeltaX/Y values are given in signed fixed-point 4.2 two's complement notation */
            DpuFloat2sFix(-1.0f/xFactor,4,2,0,&pPlane->deltaX);
            DpuFloat2sFix(-1.0f/yFactor,4,2,0,&pPlane->deltaY);
            break;
        case DPU_270_DEGREE:
            /*swap width and height*/
            pPlane->frameWidth=(pPlane->bottom-pPlane->top)*yFactor-1;
            pPlane->frameHeight=(pPlane->right-pPlane->left)*xFactor-1;
            pPlane->swapDirection=1;
            /*substract original width*/
            if(xFactor == 1){
                DpuFloat2sFixDown(-(float)(pPlane->right-pPlane->left-1),15,0,0,&pPlane->layerXOffset);
                pPlane->startX = 0;
            } else {
                DpuFloat2sFixDown(-(float)(pPlane->right-pPlane->left),15,0,0,&pPlane->layerXOffset);
                DpuFloat2sFixDown(-1.0f,15,0,0,&pPlane->startX);
            }
            pPlane->layerYOffset = 0;
            pPlane->startY = 0;
            /* DeltaX/Y values are given in signed fixed-point 4.2 two's complement notation */
            DpuFloat2sFix(1.0f/yFactor,4,2,0,&pPlane->deltaX);
            DpuFloat2sFix(-1.0f/xFactor,4,2,0,&pPlane->deltaY);
            break;
        case DPU_FLIP_X:
            pPlane->frameWidth=(pPlane->right-pPlane->left)*xFactor-1;
            pPlane->frameHeight=(pPlane->bottom-pPlane->top)*yFactor-1;
            pPlane->swapDirection=0;
            if(xFactor == 1){
                DpuFloat2sFixDown(-(float)(pPlane->right-pPlane->left-1),15,0,0,&pPlane->layerXOffset);
                pPlane->startX = 0;
            } else {
                DpuFloat2sFixDown(-(float)(pPlane->right-pPlane->left),15,0,0,&pPlane->layerXOffset);
                DpuFloat2sFixDown(-1.0f,15,0,0,&pPlane->startX);
            }
            pPlane->layerYOffset = 0;
            pPlane->startY = 0;
            /* DeltaX/Y values are given in signed fixed-point 4.2 two's complement notation */
            DpuFloat2sFix(-1.0f/xFactor,4,2,0,&pPlane->deltaX);
            DpuFloat2sFix(1.0f/yFactor,4,2,0,&pPlane->deltaY);
            break;
        case DPU_FLIP_Y:
            pPlane->frameWidth=(pPlane->right-pPlane->left)*xFactor-1;
            pPlane->frameHeight=(pPlane->bottom-pPlane->top)*yFactor-1;
            pPlane->swapDirection=0;
            pPlane->layerXOffset = 0;
            pPlane->startX = 0;
            if(yFactor == 1){
                DpuFloat2sFixDown(-(float)(pPlane->bottom-pPlane->top-1),15,0,0,&pPlane->layerYOffset);
                pPlane->startY = 0;
            } else {
                DpuFloat2sFixDown(-(float)(pPlane->bottom-pPlane->top),15,0,0,&pPlane->layerYOffset);
                DpuFloat2sFixDown(-1.0f,15,0,0,&pPlane->startY);
            }
            /* DeltaX/Y values are given in signed fixed-point 4.2 two's complement notation */
            DpuFloat2sFix(1.0f/xFactor,4,2,0,&pPlane->deltaX);
            DpuFloat2sFix(-1.0f/yFactor,4,2,0,&pPlane->deltaY);
            break;
    }
    pPlane->clipXOffset=pPlane->layerXOffset;
    pPlane->clipYOffset=pPlane->layerYOffset;
    return 0;
}

int DpuSetWarpCoord(dpuCtxPtr pCtx, uint64_t phyAddr, uint32_t format,
                    uint16_t width, uint16_t height, uint16_t bpp)
{
    EnableFlag(pCtx, USE_COORD_BUF);
    pCtx->coord.map.phyAddr = phyAddr;
    pCtx->coord.map.width = width;
    pCtx->coord.map.height = height;
    pCtx->coord.map.left = 0;
    pCtx->coord.map.top = 0;
    pCtx->coord.map.right = width;
    pCtx->coord.map.bottom = height;
    pCtx->coord.map.frameWidth = width - 1;
    pCtx->coord.map.frameHeight = height - 1;
    pCtx->coord.map.bpp = bpp;
    pCtx->coord.map.stride_bytes = width * bpp / 8;

    pCtx->coord.format = format;

    DpuGetRotParam(DPU_0_DEGREE, &pCtx->coord.map, 1, 1);

    return 0;
}

int DpuSetWarpCoordExtraParams(dpuCtxPtr pCtx, uint32_t arb_start_x,
                               uint32_t arb_start_y, uint32_t arb_delta)
{
    pCtx->coord.arb_start_x = arb_start_x;
    pCtx->coord.arb_start_y = arb_start_y;
    pCtx->coord.arb_delta = arb_delta;

    return 0;
}

int DpuSetWarpCoordStripe(dpuCtxPtr pCtx, uint32_t stripe_offset, uint32_t stripe_width)
{
    dpuPlanePtr pPlane = &pCtx->coord.map;

    DpuFloat2sFixDown(-(float)(stripe_offset),15,0,0,&pPlane->layerXOffset);
    pCtx->coord.map.frameWidth = stripe_width;

    return 0;
}

/**
 * Disable Warp/Dewarp
 * @param   pCtx  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDisableWarp(dpuCtxPtr pCtx)
{
    DisableFlag(pCtx, USE_COORD_BUF);
    return 0;
}

static void CheckStrideAlignment(int bpp, int width, uint32_t *stride_bytes)
{
    int sb = *stride_bytes;

    if (sb == DPU_AUTO_STRIDE) {
        sb = (width * bpp) / CHAR_BIT;
    }

    if (bpp == 32) {
        sb = ALIGN_TO(sb,4);
    } else {
        sb = ALIGN_TO(sb,2);
    }

    *stride_bytes = sb;
}


/**
 * Setup a surface.
 * @param   pSurf  Surface to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuSetSurfInfo(dpuSurfPtr pSurf)
{
#define RSHL(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTRED0_MASK   & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTRED0_SHIFT))
#define GSHL(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTGREEN0_MASK & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTGREEN0_SHIFT))
#define BSHL(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTBLUE0_MASK  & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTBLUE0_SHIFT))
#define ASHL(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTALPHA0_MASK & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTALPHA0_SHIFT))

#define RBIT(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSRED0_MASK   & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSRED0_SHIFT))
#define GBIT(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSGREEN0_MASK & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSGREEN0_SHIFT))
#define BBIT(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSBLUE0_MASK  & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSBLUE0_SHIFT))
#define ABIT(val)  (IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSALPHA0_MASK & (val << IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSALPHA0_SHIFT))

    int ret=0;
    switch(pSurf->format)
    {
        case DPU_SURF_FORMAT_RGBA8888LE:    /* same as DPU_SURF_FORMAT_ABGR8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(8);
            pSurf->plane[0].colorShift  = RSHL(24)|GSHL(16)|BSHL(8)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_ABGR8888LE:    /* same as DPU_SURF_FORMAT_RGBA8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(8);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(8)|BSHL(16)|ASHL(24);
            break;
        case DPU_SURF_FORMAT_RGBX8888LE:    /* same as DPU_SURF_FORMAT_XBGR8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(24)|GSHL(16)|BSHL(8)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_XBGR8888LE:    /* same as DPU_SURF_FORMAT_RGBX8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(8)|BSHL(16)|ASHL(24);
            break;
        case DPU_SURF_FORMAT_XRGB8888LE:    /* same as DPU_SURF_FORMAT_BGRX8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(16)|GSHL(8)|BSHL(0)|ASHL(24);
            break;
        case DPU_SURF_FORMAT_ABGR2101010LE:    /* same as DPU_SURF_FORMAT_RGBA1010102BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(10)|GBIT(10)|BBIT(10)|ABIT(2);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(10)|BSHL(20)|ASHL(30);
            break;
        case DPU_SURF_FORMAT_RGB888LE:    /* same as DPU_SURF_FORMAT_BGR888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 24;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(16)|GSHL(8)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_BGR888LE:    /* same as DPU_SURF_FORMAT_RGB888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 24;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(8)|BSHL(16)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_RGB666LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 18;
            pSurf->plane[0].colorBits   = RBIT(6)|GBIT(6)|BBIT(6)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(12)|GSHL(6)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_RGBA4444LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(4)|GBIT(4)|BBIT(4)|ABIT(4);
            pSurf->plane[0].colorShift  = RSHL(12)|GSHL(8)|BSHL(4)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_ARGB4444LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(4)|GBIT(4)|BBIT(4)|ABIT(4);
            pSurf->plane[0].colorShift  = RSHL(8)|GSHL(4)|BSHL(0)|ASHL(12);
            break;
        case DPU_SURF_FORMAT_RGBA5551LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(5)|BBIT(5)|ABIT(1);
            pSurf->plane[0].colorShift  = RSHL(11)|GSHL(6)|BSHL(1)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_RGB565LE:  /* same as DPU_SURF_FORMAT_BGR565BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(6)|BBIT(5)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(11)|GSHL(5)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_BGR565LE:    /* same as DPU_SURF_FORMAT_RGB565BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(6)|BBIT(5)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(5)|BSHL(11)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_A8RGB8:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(8);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(8);
            break;
        case DPU_SURF_FORMAT_GRAY8:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_GRAY10:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(10)|GBIT(10)|BBIT(10)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_A8:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(0)|GBIT(0)|BBIT(0)|ABIT(8);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_A4RGB4:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(4)|GBIT(4)|BBIT(4)|ABIT(4);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(4);
            break;
        case DPU_SURF_FORMAT_A4:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 4;
            pSurf->plane[0].colorBits   = RBIT(0)|GBIT(0)|BBIT(0)|ABIT(4);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_A2:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 2;
            pSurf->plane[0].colorBits   = RBIT(0)|GBIT(0)|BBIT(0)|ABIT(2);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_A1:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 1;
            pSurf->plane[0].colorBits   = RBIT(0)|GBIT(0)|BBIT(0)|ABIT(1);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_RGB1:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 1;
            pSurf->plane[0].colorBits   = RBIT(1)|GBIT(1)|BBIT(1)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        /* The following formats are used by VEU module */
        case DPU_SURF_FORMAT_ARGB8888LE:    /* same as DPU_SURF_FORMAT_BGRA8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(8);
            pSurf->plane[0].colorShift  = RSHL(16)|GSHL(8)|BSHL(0)|ASHL(24);
            break;
        case DPU_SURF_FORMAT_BGRA8888LE:    /* same as DPU_SURF_FORMAT_ARGB8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(8);
            pSurf->plane[0].colorShift  = RSHL(8)|GSHL(16)|BSHL(24)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_BGRX8888LE:    /* same as DPU_SURF_FORMAT_XRGB8888BE */
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 32;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(8)|GSHL(16)|BSHL(24)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_ARGB1555LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(5)|BBIT(5)|ABIT(1);
            pSurf->plane[0].colorShift  = RSHL(10)|GSHL(5)|BSHL(0)|ASHL(15);
            break;
        case DPU_SURF_FORMAT_ABGR1555LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(5)|BBIT(5)|ABIT(1);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(5)|BSHL(10)|ASHL(15);
            break;
        case DPU_SURF_FORMAT_BGRA5551LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(5)|BBIT(5)|ABIT(1);
            pSurf->plane[0].colorShift  = RSHL(1)|GSHL(6)|BSHL(11)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_XRGB1555LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(5)|BBIT(5)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(10)|GSHL(5)|BSHL(0)|ASHL(15);
            break;
        case DPU_SURF_FORMAT_XBGR1555LE:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_RGBA;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(5)|GBIT(5)|BBIT(5)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(5)|BSHL(10)|ASHL(15);
            break;
        case DPU_SURF_FORMAT_YUYV422:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_1PLANE;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(8)|BSHL(8)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_YVYU422:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_1PLANE;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(8)|BSHL(8)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_VYUY422:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_1PLANE;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(8)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_UYVY422:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_1PLANE;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(8)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_NV12:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_2PLANE_420;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 16;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(0)|BSHL(8)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_NV21:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_2PLANE_420;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 16;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(8)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_YV12:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_3PLANE_420;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 8;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(0)|BBIT(8)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[2].bpp = 8;
            pSurf->plane[2].colorBits   = RBIT(0)|GBIT(8)|BBIT(0)|ABIT(0);
            pSurf->plane[2].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_I420:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_3PLANE_420;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 8;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(8)|BBIT(0)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[2].bpp = 8;
            pSurf->plane[2].colorBits   = RBIT(0)|GBIT(0)|BBIT(8)|ABIT(0);
            pSurf->plane[2].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_NV16:
            pSurf->colorFormat = DPU_SURF_COLOR_FORMAT_YUV_2PLANE_422;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 16;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(0)|BSHL(8)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_NV61:
            pSurf->colorFormat = DPU_SURF_COLOR_FORMAT_YUV_2PLANE_422;
            pSurf->plane[0].bpp = 8;
            pSurf->plane[0].colorBits   = RBIT(8)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(0)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 16;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(8)|BBIT(8)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(8)|BSHL(0)|ASHL(0);
            break;
        case DPU_SURF_FORMAT_NV12_P010:
            pSurf->colorFormat  = DPU_SURF_COLOR_FORMAT_YUV_2PLANE_420;
            pSurf->plane[0].bpp = 16;
            pSurf->plane[0].colorBits   = RBIT(10)|GBIT(0)|BBIT(0)|ABIT(0);
            pSurf->plane[0].colorShift  = RSHL(6)|GSHL(0)|BSHL(0)|ASHL(0);
            pSurf->plane[1].bpp = 32;
            pSurf->plane[1].colorBits   = RBIT(0)|GBIT(10)|BBIT(10)|ABIT(0);
            pSurf->plane[1].colorShift  = RSHL(0)|GSHL(6)|BSHL(22)|ASHL(0);
            break;
        default:
            dbg(DBG_ERR, "unknown surface format\n");
            ret = -1;
            break;
    }

    if (IS_YUV(pSurf->format))
    {
        pSurf->colorSpace   = DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_FULL;
    } else {
        pSurf->colorSpace   = DPU_SURF_COLOR_SPACE_RGB;
    }

    pSurf->plane[0].width = pSurf->width;
    pSurf->plane[0].height = pSurf->height;
    pSurf->plane[0].left = pSurf->left;
    pSurf->plane[0].top = pSurf->top;
    pSurf->plane[0].right = pSurf->right;
    pSurf->plane[0].bottom = pSurf->bottom;

    CheckStrideAlignment(pSurf->plane[0].bpp, pSurf->plane[0].width, &pSurf->plane[0].stride_bytes);

    pSurf->plane[0].offset=(pSurf->plane[0].left*pSurf->plane[0].bpp>>3)
                          +(pSurf->plane[0].top*pSurf->plane[0].stride_bytes);
    DpuGetRotParam(pSurf->rot,&pSurf->plane[0],1,1);
    switch(pSurf->colorFormat)
    {
        case DPU_SURF_COLOR_FORMAT_YUV_2PLANE_422:
            if (pSurf->plane[0].phyAddr > 0 && pSurf->plane[1].phyAddr > 0)
            {
                /* Path for hw supported 2plane format */
                pSurf->plane[1].width = pSurf->width>>1;
                pSurf->plane[1].height = pSurf->height;
                pSurf->plane[1].left = pSurf->left>>1;
                pSurf->plane[1].top = pSurf->top;
                pSurf->plane[1].right = pSurf->right>>1;
                pSurf->plane[1].bottom = pSurf->bottom;
            } else
            {
                /* Path for a workaround when each plane is done in a separate blit.
                 * Resize of the chroma plane is already done in a higher layer. */
                pSurf->plane[1].width = pSurf->width;
                pSurf->plane[1].height = pSurf->height;
                pSurf->plane[1].left = pSurf->left;
                pSurf->plane[1].top = pSurf->top;
                pSurf->plane[1].right = pSurf->right;
                pSurf->plane[1].bottom = pSurf->bottom;
            }

            CheckStrideAlignment(pSurf->plane[1].bpp, pSurf->plane[1].width, &pSurf->plane[1].stride_bytes);
            pSurf->plane[1].offset=(pSurf->plane[1].left*pSurf->plane[1].bpp>>3)
                                + (pSurf->plane[1].top*pSurf->plane[1].stride_bytes);
            DpuGetRotParam(pSurf->rot,&pSurf->plane[1],2,1);
            pSurf->validYUVPlane=2;
            break;
        case DPU_SURF_COLOR_FORMAT_YUV_2PLANE_420:
            if (pSurf->plane[0].phyAddr > 0 && pSurf->plane[1].phyAddr > 0)
            {
                /* Path for hw supported 2plane format */
                pSurf->plane[1].width = pSurf->width>>1;
                pSurf->plane[1].height = pSurf->height>>1;
                pSurf->plane[1].left = pSurf->left>>1;
                pSurf->plane[1].top = pSurf->top>>1;
                pSurf->plane[1].right = pSurf->right>>1;
                pSurf->plane[1].bottom = pSurf->bottom>>1;
            } else
            {
                /* Path for a workaround when each plane is done in a separate blit.
                 * Resize of the chroma plane is already done in a higher layer. */
                pSurf->plane[1].width = pSurf->width;
                pSurf->plane[1].height = pSurf->height;
                pSurf->plane[1].left = pSurf->left;
                pSurf->plane[1].top = pSurf->top;
                pSurf->plane[1].right = pSurf->right;
                pSurf->plane[1].bottom = pSurf->bottom;
            }

            CheckStrideAlignment(pSurf->plane[1].bpp, pSurf->plane[1].width, &pSurf->plane[1].stride_bytes);
            pSurf->plane[1].offset=(pSurf->plane[1].left*pSurf->plane[1].bpp>>3)
                                  +(pSurf->plane[1].top*pSurf->plane[1].stride_bytes);
            DpuGetRotParam(pSurf->rot,&pSurf->plane[1],2,2);
            pSurf->validYUVPlane=2;
            break;
        case DPU_SURF_COLOR_FORMAT_YUV_3PLANE_420:
            if (pSurf->plane[0].phyAddr > 0 && pSurf->plane[1].phyAddr > 0 && pSurf->plane[2].phyAddr > 0)
            {
                /* Path for hw supported 3plane format */
                pSurf->plane[1].width = pSurf->width>>1;
                pSurf->plane[1].height = pSurf->height>>1;
                pSurf->plane[1].left = pSurf->left>>1;
                pSurf->plane[1].top = pSurf->top>>1;
                pSurf->plane[1].right = pSurf->right>>1;
                pSurf->plane[1].bottom = pSurf->bottom>>1;

                pSurf->plane[2].width = pSurf->width>>1;
                pSurf->plane[2].height = pSurf->height>>1;
                pSurf->plane[2].left = pSurf->left>>1;
                pSurf->plane[2].top = pSurf->top>>1;
                pSurf->plane[2].right = pSurf->right>>1;
                pSurf->plane[2].bottom = pSurf->bottom>>1;
            } else
            {
                /* Path for a workaround when each plane is done in a separate blit.
                 * Resize of the chroma plane is already done in a higher layer. */
                pSurf->plane[1].width = pSurf->width;
                pSurf->plane[1].height = pSurf->height;
                pSurf->plane[1].left = pSurf->left;
                pSurf->plane[1].top = pSurf->top;
                pSurf->plane[1].right = pSurf->right;
                pSurf->plane[1].bottom = pSurf->bottom;

                pSurf->plane[2].width = pSurf->width;
                pSurf->plane[2].height = pSurf->height;
                pSurf->plane[2].left = pSurf->left;
                pSurf->plane[2].top = pSurf->top;
                pSurf->plane[2].right = pSurf->right;
                pSurf->plane[2].bottom = pSurf->bottom;
            }


            CheckStrideAlignment(pSurf->plane[1].bpp, pSurf->plane[1].width, &pSurf->plane[1].stride_bytes);
            pSurf->plane[1].offset=(pSurf->plane[1].left*pSurf->plane[1].bpp>>3)
                                  +(pSurf->plane[1].top*pSurf->plane[1].stride_bytes);

            CheckStrideAlignment(pSurf->plane[2].bpp, pSurf->plane[2].width, &pSurf->plane[2].stride_bytes);
            pSurf->plane[2].offset=(pSurf->plane[2].left*pSurf->plane[2].bpp>>3)
                                  +(pSurf->plane[2].top*pSurf->plane[2].stride_bytes);
            DpuGetRotParam(pSurf->rot,&pSurf->plane[1],2,2);
            DpuGetRotParam(pSurf->rot,&pSurf->plane[2],2,2);
            pSurf->validYUVPlane=3;
            break;
        case DPU_SURF_COLOR_FORMAT_YUV_1PLANE:
            pSurf->validYUVPlane=1;
            break;
        case DPU_SURF_COLOR_FORMAT_RGBA:
        default:
            pSurf->validYUVPlane=0;
        break;
    }
    //dbg(DBG_INFO, "stride:%08d offset:0x%08x\n",pSurf->stride,pSurf->offset);

    //dbg(DBG_INFO, "delat 0x%x 0x%x  layeroffset: 0x%x 0x%x\n",pSurf->deltaX,pSurf->deltaY,pSurf->layerXOffset,pSurf->layerYOffset);
    return ret;
#undef EVEN_ALIGN
#undef RSHL
#undef GSHL
#undef BSHL
#undef ASHL
#undef RBIT
#undef GBIT
#undef BBIT
#undef ABIT
}

/**
 * Prepare register configuration for a fetchdecode unit.
 * @param   pCtx    Blit context
 * @param   fetch   Pointer to a fetchdecode unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuProgramFetchDecode(dpuCtxPtr pCtx, struct fetch_unit *fetch)
{
    dpuSurfPtr pSurf=&pCtx->src;
    dpuPlanePtr pPlane=&pSurf->plane[0];
#if defined(LINUX)
    blitConfigPtr pBlitCfg = &pCtx->blitCfg;
#endif

    if(pCtx->hwState.fetchDecode.state & DPU_HW_FETCH_DST_RGB)
    {
        pSurf=&pCtx->dst;
        pPlane=&pSurf->plane[0];
    }

    if(pCtx->hwState.fetchDecode.state & DPU_HW_WORK)
    {
        fetch->in_pipeline = 1;

        /*set tiling mode*/
        fetch->tiling = pSurf->tiling;

        DpuSetReg(&fetch->burst_buf, pCtx->hwState.burst_length,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_SETBURSTLENGTH_SHIFT,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_SETBURSTLENGTH_MASK);
        DpuSetReg(&fetch->burst_buf, pCtx->hwState.burst_bufnum,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_SETNUMBUFFERS_SHIFT,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_SETNUMBUFFERS_MASK);

        DpuSetReg(&fetch->burst_buf, 1,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_COMBINERLINEFLUSH_ENABLE_SHIFT,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_COMBINERLINEFLUSH_ENABLE_MASK);
        DpuSetReg(&fetch->burst_buf, 1,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_COMBINERTIMEOUT_ENABLE_SHIFT,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_COMBINERTIMEOUT_ENABLE_MASK);
        DpuSetReg(&fetch->burst_buf, 255,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_COMBINERTIMEOUT_SHIFT,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_COMBINERTIMEOUT_MASK);
        DpuSetReg(&fetch->burst_buf, 63,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_SETMAXBURSTLENGTH_SHIFT,
                   IMXDPUV2_FETCHDECODE9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHDECODE9_SETMAXBURSTLENGTH_MASK);


        if(pCtx->hwState.fetchDecode.state & DPU_HW_FETCH_CONST_COLOR)
        {
            /*set const color*/
            DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTRED0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTRED0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTRED0_MASK);
            DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTGREEN0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTGREEN0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTGREEN0_MASK);
            DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTBLUE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTBLUE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTBLUE0_MASK);
            DpuSetReg(&fetch->const_color,pSurf->constColor,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTALPHA0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTALPHA0_MASK);
            /*layer property*/
            DpuSetReg(&fetch->layer_property,IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_TILEMODE0__TILE_FILL_CONSTANT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_TILEMODE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_TILEMODE0_MASK);
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_ALPHASRCENABLE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_ALPHASRCENABLE0_MASK);
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_CLIPWINDOWENABLE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_CLIPWINDOWENABLE0_MASK);
            DpuSetReg(&fetch->layer_property,0,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_SOURCEBUFFERENABLE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_SOURCEBUFFERENABLE0_MASK);
        }
        else if (pCtx->hwState.fetchDecode.state & (DPU_HW_FETCH_SRC_RGB|DPU_HW_FETCH_SRC_YUV|DPU_HW_FETCH_DST_RGB))
        {
            uint32_t stride = pPlane->stride_bytes;
            uint32_t offset = pPlane->offset;
            uint32_t width = pPlane->width;
            uint32_t height = pPlane->height;

            /*set const color*/
            DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTRED0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTRED0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTRED0_MASK);
            DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTGREEN0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTGREEN0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTGREEN0_MASK);
            DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTBLUE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTBLUE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTBLUE0_MASK);
            if (pCtx->hwState.fetchDecode.state & (DPU_HW_FETCH_CONST_COLOR | DPU_HW_FETCH_CONST_ALPHA | DPU_HW_FETCH_PREMUL_CONST_ALPHA))
                DpuSetReg(&fetch->const_color,pSurf->constColor,
                           IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTALPHA0_SHIFT,
                           IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTALPHA0_MASK);
            else
                DpuSetReg(&fetch->const_color,0xff,
                           IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTALPHA0_SHIFT,
                           IMXDPUV2_FETCHDECODE9_CONSTANTCOLOR0_PIXENG_FETCHDECODE9_CONSTANTALPHA0_MASK);
            /*set buf*/
            DpuSetReg(&fetch->buf_address,(pPlane->phyAddr+offset) & 0xFFFFFFFF,
                       IMXDPUV2_FETCHDECODE9_BASEADDRESS0_PIXENG_FETCHDECODE9_BASEADDRESS0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_BASEADDRESS0_PIXENG_FETCHDECODE9_BASEADDRESS0_MASK);
            DpuSetReg(&fetch->buf_addressMSB, (pPlane->phyAddr+offset) >> 32,
                                   IMXDPUV2_FETCHDECODE9_BASEADDRESSMSB0_PIXENG_FETCHDECODE9_BASEADDRESSMSB0_SHIFT,
                                   IMXDPUV2_FETCHDECODE9_BASEADDRESSMSB0_PIXENG_FETCHDECODE9_BASEADDRESSMSB0_MASK);
#if defined(LINUX)
            if (pBlitCfg->imxdpuv2_use_dma_fd) {
                pBlitCfg->imxdpuv2_plane_info.src_plane_fd[0] = pPlane->fd;
                pBlitCfg->imxdpuv2_plane_info.src_plane_offset[0] = pPlane->fd_offset + pPlane->offset;
            }
#endif
            DpuSetReg(&fetch->buf_attributes,stride-1,
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHDECODE9_STRIDE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHDECODE9_STRIDE0_MASK);
            DpuSetReg(&fetch->buf_attributes,pPlane->bpp,
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHDECODE9_BITSPERPIXEL0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHDECODE9_BITSPERPIXEL0_MASK);
            DpuSetReg(&fetch->buf_dimension,(width-1),
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHDECODE9_LINEWIDTH0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHDECODE9_LINEWIDTH0_MASK);
            DpuSetReg(&fetch->buf_dimension,(height-1),
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHDECODE9_LINECOUNT0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHDECODE9_LINECOUNT0_MASK);

            //color bits and shift
            DpuSetReg(&fetch->color_bits,pPlane->colorBits,
                       IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSALPHA0_SHIFT,0xffffffff);
            DpuSetReg(&fetch->color_shift,pPlane->colorShift,
                       IMXDPUV2_FETCHDECODE9_COLORCOMPONENTSHIFT0_PIXENG_FETCHDECODE9_COMPONENTSHIFTALPHA0_SHIFT,0xffffffff);
            /*layer property*/
            DpuSetReg(&fetch->layer_property,IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_TILEMODE0__TILE_FILL_ZERO,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_TILEMODE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_TILEMODE0_MASK);
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_ALPHASRCENABLE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_ALPHASRCENABLE0_MASK);
            if(pCtx->hwState.fetchDecode.state & DPU_HW_FETCH_CONST_ALPHA) {
                DpuSetReg(&fetch->layer_property,1,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_ALPHACONSTENABLE0_SHIFT,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_ALPHACONSTENABLE0_MASK);
            }
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_CLIPWINDOWENABLE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_CLIPWINDOWENABLE0_MASK);
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_SOURCEBUFFERENABLE0_SHIFT,
                       IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_SOURCEBUFFERENABLE0_MASK);

            if(pCtx->hwState.fetchDecode.state & DPU_HW_FETCH_PREMUL_SRC_ALPHA)
                DpuSetReg(&fetch->layer_property,1,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_RGBALPHASRCENABLE0_SHIFT,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_RGBALPHASRCENABLE0_MASK);
            if(pCtx->hwState.fetchDecode.state & DPU_HW_FETCH_PREMUL_CONST_ALPHA)
                DpuSetReg(&fetch->layer_property,1,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_RGBALPHACONSTENABLE0_SHIFT,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_RGBALPHACONSTENABLE0_MASK);

            if(pCtx->hwState.fetchDecode.state & DPU_HW_FETCH_SRC_YUV)
                DpuSetReg(&fetch->layer_property, pSurf->colorSpace,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_YUVCONVERSIONMODE0_SHIFT,
                           IMXDPUV2_FETCHDECODE9_LAYERPROPERTY0_PIXENG_FETCHDECODE9_YUVCONVERSIONMODE0_MASK);
        }
        /*set clip region*/
        DpuSetReg(&fetch->clip_offset,pPlane->clipXOffset,
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWOFFSET0_PIXENG_FETCHDECODE9_CLIPWINDOWXOFFSET0_SHIFT,
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWOFFSET0_PIXENG_FETCHDECODE9_CLIPWINDOWXOFFSET0_MASK);
        DpuSetReg(&fetch->clip_offset,pPlane->clipYOffset,
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWOFFSET0_PIXENG_FETCHDECODE9_CLIPWINDOWYOFFSET0_SHIFT,
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWOFFSET0_PIXENG_FETCHDECODE9_CLIPWINDOWYOFFSET0_MASK);
        DpuSetReg(&fetch->clip_dimension,(pPlane->right-pPlane->left-1),
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHDECODE9_CLIPWINDOWWIDTH0_SHIFT,
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHDECODE9_CLIPWINDOWWIDTH0_MASK);
        DpuSetReg(&fetch->clip_dimension,(pPlane->bottom-pPlane->top-1),
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHDECODE9_CLIPWINDOWHEIGHT0_SHIFT,
                   IMXDPUV2_FETCHDECODE9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHDECODE9_CLIPWINDOWHEIGHT0_MASK);
        /*set layer offset*/
        DpuSetReg(&fetch->layer_offset,pPlane->layerXOffset,
                   IMXDPUV2_FETCHDECODE9_LAYEROFFSET0_PIXENG_FETCHDECODE9_LAYERXOFFSET0_SHIFT,
                   IMXDPUV2_FETCHDECODE9_LAYEROFFSET0_PIXENG_FETCHDECODE9_LAYERXOFFSET0_MASK);
        DpuSetReg(&fetch->layer_offset,pPlane->layerYOffset,
                   IMXDPUV2_FETCHDECODE9_LAYEROFFSET0_PIXENG_FETCHDECODE9_LAYERYOFFSET0_SHIFT,
                   IMXDPUV2_FETCHDECODE9_LAYEROFFSET0_PIXENG_FETCHDECODE9_LAYERYOFFSET0_MASK);
        /*set frame region and resample direction*/
        if(pCtx->state.flag == USE_SRC_CONST_COLOR && DpuCheckFastFill(&(pCtx->dst.plane[0])))
        {
            DpuSetReg(&fetch->frame_dimension,pPlane->frameWidth>>1,
                        IMXDPUV2_FETCHDECODE9_FRAMEDIMENSIONS_PIXENG_FETCHDECODE9_FRAMEWIDTH_SHIFT,
                        IMXDPUV2_FETCHDECODE9_FRAMEDIMENSIONS_PIXENG_FETCHDECODE9_FRAMEWIDTH_MASK);
        }
        else
        {
            DpuSetReg(&fetch->frame_dimension,pPlane->frameWidth,
                        IMXDPUV2_FETCHDECODE9_FRAMEDIMENSIONS_PIXENG_FETCHDECODE9_FRAMEWIDTH_SHIFT,
                        IMXDPUV2_FETCHDECODE9_FRAMEDIMENSIONS_PIXENG_FETCHDECODE9_FRAMEWIDTH_MASK);
        }
        DpuSetReg(&fetch->frame_dimension,pPlane->frameHeight,
                   IMXDPUV2_FETCHDECODE9_FRAMEDIMENSIONS_PIXENG_FETCHDECODE9_FRAMEHEIGHT_SHIFT,
                   IMXDPUV2_FETCHDECODE9_FRAMEDIMENSIONS_PIXENG_FETCHDECODE9_FRAMEHEIGHT_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->startX,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_STARTX_SHIFT,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_STARTX_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->startY,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_STARTY_SHIFT,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_STARTY_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->deltaX,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_DELTAX_SHIFT,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_DELTAX_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->deltaY,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_DELTAY_SHIFT,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_DELTAY_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->swapDirection,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_SWAPDIRECTION_SHIFT,
                   IMXDPUV2_FETCHDECODE9_FRAMERESAMPLING_PIXENG_FETCHDECODE9_SWAPDIRECTION_MASK);

        DpuSetReg(&fetch->frame_property,pSurf->deinterlace,
            IMXDPUV2_FETCHDECODE9_FRAMEPROPERTIES0_PIXENG_FETCHDECODE9_FIELDID0_SHIFT,
            IMXDPUV2_FETCHDECODE9_FRAMEPROPERTIES0_PIXENG_FETCHDECODE9_FIELDID0_MASK);

        //control setup
        DpuSetReg(&fetch->control,pPlane->control,
                   IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE_SHIFT,0xffffffff);
    }
    else
    {
        fetch->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a fetchrot unit.
 * @param   pCtx    Blit context
 * @param   fetch   Pointer to a fetchrot unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuProgramFetchPersp(dpuCtxPtr pCtx, struct fetch_unit *fetch)
{
    dpuSurfPtr pSurf=NULL;
    dpuPlanePtr pPlane=NULL;
    dpuWarpCoordPtr pWarpCoord = NULL;
    dpuPlanePtr pCoordMap = NULL;
#if defined(LINUX)
    blitConfigPtr pBlitCfg = &pCtx->blitCfg;
#endif

    if(pCtx->hwState.fetchPersp.state & DPU_HW_WORK)
    {
        fetch->in_pipeline = 1;

        /*set tiling mode*/
        pSurf=&pCtx->src;
        fetch->tiling = pSurf->tiling;

        DpuSetReg(&fetch->burst_buf, pCtx->hwState.burst_length,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_SETBURSTLENGTH_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_SETBURSTLENGTH_MASK);
        DpuSetReg(&fetch->burst_buf, pCtx->hwState.burst_bufnum,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_SETNUMBUFFERS_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_SETNUMBUFFERS_MASK);
        DpuSetReg(&fetch->burst_buf,IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_LINEMODE__BLIT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_LINEMODE_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_LINEMODE_MASK);

        DpuSetReg(&fetch->burst_buf, 1,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_COMBINERLINEFLUSH_ENABLE_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_COMBINERLINEFLUSH_ENABLE_MASK);
        DpuSetReg(&fetch->burst_buf, 1,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_COMBINERTIMEOUT_ENABLE_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_COMBINERTIMEOUT_ENABLE_MASK);
        DpuSetReg(&fetch->burst_buf, 255,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_COMBINERTIMEOUT_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_COMBINERTIMEOUT_MASK);
        DpuSetReg(&fetch->burst_buf, 63,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_SETMAXBURSTLENGTH_SHIFT,
                   IMXDPUV2_FETCHROT9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHROT9_SETMAXBURSTLENGTH_MASK);

        if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_DST_RGB)
        {
            pSurf=&pCtx->dst;
            pPlane=&pSurf->plane[0];
        }
        else if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_SRC_RGB)
        {
            if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_PRIM)
            {
                pSurf=&pCtx->src;
            }
            else
            {
                pSurf=&pCtx->sec;
            }

            pPlane=&pSurf->plane[0];
        }
        else if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_SRC_YUV)
        {
            pSurf=&pCtx->src;
            if (pCtx->src.validYUVPlane == 1)
            {
                pPlane=&pSurf->plane[0];
            }
            else
            {
                pPlane=&pSurf->plane[1];
            }
        }

        if (pCtx->state.flag & USE_COORD_BUF) {
            pWarpCoord = &pCtx->coord;
            pCoordMap = &pCtx->coord.map;
        }

        if(pPlane == NULL) {
            dbg(DBG_ERR, "invalid dpuPlanePtr\n");
            return -1;
        }

        uint32_t stride = pPlane->stride_bytes;
        uint32_t offset = pPlane->offset;
        uint32_t width = pPlane->width;
        uint32_t height = pPlane->height;

        /*set const color*/
        DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTRED0_SHIFT,
                   IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTRED0_SHIFT,
                   IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTRED0_MASK);
        DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTGREEN0_SHIFT,
                   IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTGREEN0_SHIFT,
                   IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTGREEN0_MASK);
        DpuSetReg(&fetch->const_color,pSurf->constColor>>IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTBLUE0_SHIFT,
                   IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTBLUE0_SHIFT,
                   IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTBLUE0_MASK);
        if (pCtx->hwState.fetchPersp.state & (DPU_HW_FETCH_CONST_COLOR | DPU_HW_FETCH_CONST_ALPHA | DPU_HW_FETCH_PREMUL_CONST_ALPHA))
            DpuSetReg(&fetch->const_color,pSurf->constColor,
                       IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTALPHA0_SHIFT,
                       IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTALPHA0_MASK);
        else
            DpuSetReg(&fetch->const_color,0xff,
                       IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTALPHA0_SHIFT,
                       IMXDPUV2_FETCHROT9_CONSTANTCOLOR0_PIXENG_FETCHROT9_CONSTANTALPHA0_MASK);
        /*set buf*/
        DpuSetReg(&fetch->buf_address,(pPlane->phyAddr+offset) & 0xFFFFFFFF,
                   IMXDPUV2_FETCHROT9_BASEADDRESS0_PIXENG_FETCHROT9_BASEADDRESS0_SHIFT,
                   IMXDPUV2_FETCHROT9_BASEADDRESS0_PIXENG_FETCHROT9_BASEADDRESS0_MASK);
        DpuSetReg(&fetch->buf_addressMSB, (pPlane->phyAddr+offset) >> 32,
                           IMXDPUV2_FETCHROT9_BASEADDRESSMSB0_PIXENG_FETCHROT9_BASEADDRESSMSB0_SHIFT,
                           IMXDPUV2_FETCHROT9_BASEADDRESSMSB0_PIXENG_FETCHROT9_BASEADDRESSMSB0_MASK);
#if defined(LINUX)
        if (pBlitCfg->imxdpuv2_use_dma_fd) {
            pBlitCfg->imxdpuv2_plane_info.src_plane_fd[1] = pPlane->fd;
            pBlitCfg->imxdpuv2_plane_info.src_plane_offset[1] = pPlane->fd_offset + pPlane->offset;
        }
#endif
        DpuSetReg(&fetch->buf_attributes,stride-1,
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHROT9_STRIDE0_SHIFT,
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHROT9_STRIDE0_MASK);
        DpuSetReg(&fetch->buf_attributes,pPlane->bpp,
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHROT9_BITSPERPIXEL0_SHIFT,
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHROT9_BITSPERPIXEL0_MASK);
        DpuSetReg(&fetch->buf_dimension,(width-1),
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHROT9_LINEWIDTH0_SHIFT,
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHROT9_LINEWIDTH0_MASK);
        DpuSetReg(&fetch->buf_dimension,(height-1),
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHROT9_LINECOUNT0_SHIFT,
                   IMXDPUV2_FETCHROT9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHROT9_LINECOUNT0_MASK);
        /*set clip region*/
        DpuSetReg(&fetch->clip_offset,pPlane->clipXOffset,
                   IMXDPUV2_FETCHROT9_CLIPWINDOWOFFSET0_PIXENG_FETCHROT9_CLIPWINDOWXOFFSET0_SHIFT,
                   IMXDPUV2_FETCHROT9_CLIPWINDOWOFFSET0_PIXENG_FETCHROT9_CLIPWINDOWXOFFSET0_MASK);
        DpuSetReg(&fetch->clip_offset,pPlane->clipYOffset,
                   IMXDPUV2_FETCHROT9_CLIPWINDOWOFFSET0_PIXENG_FETCHROT9_CLIPWINDOWYOFFSET0_SHIFT,
                   IMXDPUV2_FETCHROT9_CLIPWINDOWOFFSET0_PIXENG_FETCHROT9_CLIPWINDOWYOFFSET0_MASK);
        DpuSetReg(&fetch->clip_dimension,(pPlane->right-pPlane->left-1),
                   IMXDPUV2_FETCHROT9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHROT9_CLIPWINDOWWIDTH0_SHIFT,
                   IMXDPUV2_FETCHROT9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHROT9_CLIPWINDOWWIDTH0_MASK);
        DpuSetReg(&fetch->clip_dimension,(pPlane->bottom-pPlane->top-1),
                   IMXDPUV2_FETCHROT9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHROT9_CLIPWINDOWHEIGHT0_SHIFT,
                   IMXDPUV2_FETCHROT9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHROT9_CLIPWINDOWHEIGHT0_MASK);
        /*set layer offset*/
        DpuSetReg(&fetch->layer_offset,pPlane->layerXOffset,
                   IMXDPUV2_FETCHROT9_LAYEROFFSET0_PIXENG_FETCHROT9_LAYERXOFFSET0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYEROFFSET0_PIXENG_FETCHROT9_LAYERXOFFSET0_MASK);
        DpuSetReg(&fetch->layer_offset,pPlane->layerYOffset,
                   IMXDPUV2_FETCHROT9_LAYEROFFSET0_PIXENG_FETCHROT9_LAYERYOFFSET0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYEROFFSET0_PIXENG_FETCHROT9_LAYERYOFFSET0_MASK);
        /*set frame region and resample direction*/
        DpuSetReg(&fetch->frame_dimension,pPlane->frameWidth,
                   IMXDPUV2_FETCHROT9_FRAMEDIMENSIONS_PIXENG_FETCHROT9_FRAMEWIDTH_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMEDIMENSIONS_PIXENG_FETCHROT9_FRAMEWIDTH_MASK);
        DpuSetReg(&fetch->frame_dimension,pPlane->frameHeight,
                   IMXDPUV2_FETCHROT9_FRAMEDIMENSIONS_PIXENG_FETCHROT9_FRAMEHEIGHT_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMEDIMENSIONS_PIXENG_FETCHROT9_FRAMEHEIGHT_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->startX,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_STARTX_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_STARTX_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->startY,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_STARTY_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_STARTY_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->deltaX,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_DELTAX_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_DELTAX_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->deltaY,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_DELTAY_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_DELTAY_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->swapDirection,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_SWAPDIRECTION_SHIFT,
                   IMXDPUV2_FETCHROT9_FRAMERESAMPLING_PIXENG_FETCHROT9_SWAPDIRECTION_MASK);
        /*layer property*/
        DpuSetReg(&fetch->layer_property,IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_TILEMODE0__TILE_FILL_ZERO,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_TILEMODE0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_TILEMODE0_MASK);
        DpuSetReg(&fetch->layer_property,1,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_ALPHASRCENABLE0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_ALPHASRCENABLE0_MASK);
        if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_CONST_ALPHA) {
            DpuSetReg(&fetch->layer_property,1,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_ALPHACONSTENABLE0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_ALPHACONSTENABLE0_MASK);
        }
        DpuSetReg(&fetch->layer_property,1,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_CLIPWINDOWENABLE0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_CLIPWINDOWENABLE0_MASK);
        DpuSetReg(&fetch->layer_property,1,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_SOURCEBUFFERENABLE0_SHIFT,
                   IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_SOURCEBUFFERENABLE0_MASK);

        if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_PREMUL_SRC_ALPHA) {
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_RGBALPHASRCENABLE0_SHIFT,
                       IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_RGBALPHASRCENABLE0_MASK);
        }
        if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_PREMUL_CONST_ALPHA) {
            DpuSetReg(&fetch->layer_property,1,
                       IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_RGBALPHACONSTENABLE0_SHIFT,
                       IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_RGBALPHACONSTENABLE0_MASK);
        }
        if(pCtx->hwState.fetchPersp.state & DPU_HW_FETCH_SRC_YUV && pCtx->src.validYUVPlane == 1) {
            DpuSetReg(&fetch->layer_property, pSurf->colorSpace,
                        IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_YUVCONVERSIONMODE0_SHIFT,
                        IMXDPUV2_FETCHROT9_LAYERPROPERTY0_PIXENG_FETCHROT9_YUVCONVERSIONMODE0_MASK);
        }

        //color bits and shift
        DpuSetReg(&fetch->color_bits,pPlane->colorBits,
                   IMXDPUV2_FETCHROT9_COLORCOMPONENTBITS0_PIXENG_FETCHROT9_COMPONENTBITSALPHA0_SHIFT,0xffffffff);
        DpuSetReg(&fetch->color_shift,pPlane->colorShift,
                   IMXDPUV2_FETCHROT9_COLORCOMPONENTSHIFT0_PIXENG_FETCHROT9_COMPONENTSHIFTALPHA0_SHIFT,0xffffffff);
        //control setup
        DpuSetReg(&fetch->control,pPlane->control,
                   IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE_SHIFT,0xffffffff);

        //warp/dewarp stuff
        if (pWarpCoord) {
            DpuSetReg(&fetch->frame_dimension, pCtx->coord.map.frameWidth,
                      IMXDPUV2_FETCHROT9_FRAMEDIMENSIONS_PIXENG_FETCHROT9_FRAMEWIDTH_SHIFT,
                      IMXDPUV2_FETCHROT9_FRAMEDIMENSIONS_PIXENG_FETCHROT9_FRAMEWIDTH_MASK);
            DpuSetReg(&fetch->warp_control, 1,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WRPT_YRASTER_SHIFT,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WRPT_YRASTER_MASK);
            DpuSetReg(&fetch->warp_control, 1,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WRPT_XRASTER_SHIFT,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WRPT_XRASTER_MASK);
            DpuSetReg(&fetch->warp_control, pWarpCoord->format,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WARPCOORDINATEMODE_SHIFT,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WARPCOORDINATEMODE_MASK);
            DpuSetReg(&fetch->warp_control, pCoordMap->bpp,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WARPBITSPERPIXEL_SHIFT,
                      IMXDPUV2_FETCHROT9_WARPCONTROL_PIXENG_FETCHROT9_WARPBITSPERPIXEL_MASK);
            DpuSetReg(&fetch->arb_start_x, pWarpCoord->arb_start_x,
                      IMXDPUV2_FETCHROT9_ARBSTARTX_PIXENG_FETCHROT9_ARBSTARTX_SHIFT,
                      IMXDPUV2_FETCHROT9_ARBSTARTX_PIXENG_FETCHROT9_ARBSTARTX_MASK);
            DpuSetReg(&fetch->arb_start_y, pWarpCoord->arb_start_y,
                      IMXDPUV2_FETCHROT9_ARBSTARTY_PIXENG_FETCHROT9_ARBSTARTY_SHIFT,
                      IMXDPUV2_FETCHROT9_ARBSTARTY_PIXENG_FETCHROT9_ARBSTARTY_MASK);
            DpuSetReg(&fetch->arb_delta, pWarpCoord->arb_delta,
                      IMXDPUV2_FETCHROT9_ARBDELTA_PIXENG_FETCHROT9_ARBDELTAXX_SHIFT,
                      0xffffffff);
        }
    }
    else
    {
        fetch->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a fetcheco unit.
 * @param   pCtx    Blit context
 * @param   fetch   Pointer to a fetcheco unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuProgramFetchEco(dpuCtxPtr pCtx, struct fetch_unit *fetch)
{
    dpuSurfPtr pSurf=&pCtx->src;
    dpuWarpCoordPtr pWarpCoord = &pCtx->coord;
    dpuPlanePtr pPlane=NULL;
#if defined(LINUX)
    blitConfigPtr pBlitCfg = &pCtx->blitCfg;
#endif

    if(pCtx->hwState.fetchEco.state & DPU_HW_WORK)
    {
        fetch->in_pipeline = 1;
        if(pCtx->hwState.fetchEco.state & DPU_HW_FETCH_SRC_YUV)
        {
            pSurf=&pCtx->src;
            if(pCtx->hwState.fetchEco.state & DPU_HW_PLANE1) {
                pPlane=&pSurf->plane[1];
            } else if (pCtx->hwState.fetchEco.state & DPU_HW_PLANE2) {
                pPlane=&pSurf->plane[2];
            }
        } else if (pCtx->hwState.fetchEco.state & DPU_HW_COORD) {
            pPlane = &pWarpCoord->map;
        }

        if(pPlane == NULL) {
            dbg(DBG_ERR, "invalid dpuPlanePtr\n");
            return -1;
        }

        DpuSetReg(&fetch->burst_buf, pCtx->hwState.burst_length,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_SETBURSTLENGTH_SHIFT,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_SETBURSTLENGTH_MASK);
        DpuSetReg(&fetch->burst_buf, pCtx->hwState.burst_bufnum,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_SETNUMBUFFERS_SHIFT,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_SETNUMBUFFERS_MASK);
        DpuSetReg(&fetch->burst_buf, 1,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_COMBINERLINEFLUSH_ENABLE_SHIFT,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_COMBINERLINEFLUSH_ENABLE_MASK);
        DpuSetReg(&fetch->burst_buf, 1,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_COMBINERTIMEOUT_ENABLE_SHIFT,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_COMBINERTIMEOUT_ENABLE_MASK);
        DpuSetReg(&fetch->burst_buf, 255,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_COMBINERTIMEOUT_SHIFT,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_COMBINERTIMEOUT_MASK);
        DpuSetReg(&fetch->burst_buf, 63,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_SETMAXBURSTLENGTH_SHIFT,
                   IMXDPUV2_FETCHECO9_BURSTBUFFERMANAGEMENT_PIXENG_FETCHECO9_SETMAXBURSTLENGTH_MASK);

        /*set buf*/
        DpuSetReg(&fetch->buf_address,(pPlane->phyAddr+pPlane->offset) & 0xFFFFFFFF,
                   IMXDPUV2_FETCHECO9_BASEADDRESS0_PIXENG_FETCHECO9_BASEADDRESS0_SHIFT,
                   IMXDPUV2_FETCHECO9_BASEADDRESS0_PIXENG_FETCHECO9_BASEADDRESS0_MASK);
        DpuSetReg(&fetch->buf_addressMSB,(pPlane->phyAddr+pPlane->offset) >> 32,
                           IMXDPUV2_FETCHECO9_BASEADDRESSMSB0_PIXENG_FETCHECO9_BASEADDRESSMSB0_SHIFT,
                           IMXDPUV2_FETCHECO9_BASEADDRESSMSB0_PIXENG_FETCHECO9_BASEADDRESSMSB0_MASK);
#if defined(LINUX)
        if (pBlitCfg->imxdpuv2_use_dma_fd) {
            pBlitCfg->imxdpuv2_plane_info.src_plane_fd[2] = pPlane->fd;
            pBlitCfg->imxdpuv2_plane_info.src_plane_offset[2] = pPlane->fd_offset + pPlane->offset;
        }
#endif
        DpuSetReg(&fetch->buf_attributes,pPlane->stride_bytes-1,
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHECO9_STRIDE0_SHIFT,
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHECO9_STRIDE0_MASK);
        DpuSetReg(&fetch->buf_attributes,pPlane->bpp,
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHECO9_BITSPERPIXEL0_SHIFT,
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERATTRIBUTES0_PIXENG_FETCHECO9_BITSPERPIXEL0_MASK);
        DpuSetReg(&fetch->buf_dimension,(pPlane->width-1),
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHECO9_LINEWIDTH0_SHIFT,
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHECO9_LINEWIDTH0_MASK);
        DpuSetReg(&fetch->buf_dimension,(pPlane->height-1),
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHECO9_LINECOUNT0_SHIFT,
                   IMXDPUV2_FETCHECO9_SOURCEBUFFERDIMENSION0_PIXENG_FETCHECO9_LINECOUNT0_MASK);
        /*set clip region*/
        DpuSetReg(&fetch->clip_offset,pPlane->clipXOffset,
                   IMXDPUV2_FETCHECO9_CLIPWINDOWOFFSET0_PIXENG_FETCHECO9_CLIPWINDOWXOFFSET0_SHIFT,
                   IMXDPUV2_FETCHECO9_CLIPWINDOWOFFSET0_PIXENG_FETCHECO9_CLIPWINDOWXOFFSET0_MASK);
        DpuSetReg(&fetch->clip_offset,pPlane->clipYOffset,
                   IMXDPUV2_FETCHECO9_CLIPWINDOWOFFSET0_PIXENG_FETCHECO9_CLIPWINDOWYOFFSET0_SHIFT,
                   IMXDPUV2_FETCHECO9_CLIPWINDOWOFFSET0_PIXENG_FETCHECO9_CLIPWINDOWYOFFSET0_MASK);
        DpuSetReg(&fetch->clip_dimension,(pPlane->right-pPlane->left-1),
                   IMXDPUV2_FETCHECO9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHECO9_CLIPWINDOWWIDTH0_SHIFT,
                   IMXDPUV2_FETCHECO9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHECO9_CLIPWINDOWWIDTH0_MASK);
        DpuSetReg(&fetch->clip_dimension,(pPlane->bottom-pPlane->top-1),
                   IMXDPUV2_FETCHECO9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHECO9_CLIPWINDOWHEIGHT0_SHIFT,
                   IMXDPUV2_FETCHECO9_CLIPWINDOWDIMENSIONS0_PIXENG_FETCHECO9_CLIPWINDOWHEIGHT0_MASK);
        /*set layer offset*/
        DpuSetReg(&fetch->layer_offset,pPlane->layerXOffset,
                   IMXDPUV2_FETCHECO9_LAYEROFFSET0_PIXENG_FETCHECO9_LAYERXOFFSET0_SHIFT,
                   IMXDPUV2_FETCHECO9_LAYEROFFSET0_PIXENG_FETCHECO9_LAYERXOFFSET0_MASK);
        DpuSetReg(&fetch->layer_offset,pPlane->layerYOffset,
                   IMXDPUV2_FETCHECO9_LAYEROFFSET0_PIXENG_FETCHECO9_LAYERYOFFSET0_SHIFT,
                   IMXDPUV2_FETCHECO9_LAYEROFFSET0_PIXENG_FETCHECO9_LAYERYOFFSET0_MASK);
        /*set frame region and resample direction*/
        DpuSetReg(&fetch->frame_dimension,pPlane->frameWidth,
                   IMXDPUV2_FETCHECO9_FRAMEDIMENSIONS_PIXENG_FETCHECO9_FRAMEWIDTH_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMEDIMENSIONS_PIXENG_FETCHECO9_FRAMEWIDTH_MASK);
        DpuSetReg(&fetch->frame_dimension,pPlane->frameHeight,
                   IMXDPUV2_FETCHECO9_FRAMEDIMENSIONS_PIXENG_FETCHECO9_FRAMEHEIGHT_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMEDIMENSIONS_PIXENG_FETCHECO9_FRAMEHEIGHT_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->startX,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_STARTX_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_STARTX_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->startY,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_STARTY_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_STARTY_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->deltaX,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_DELTAX_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_DELTAX_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->deltaY,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_DELTAY_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_DELTAY_MASK);
        DpuSetReg(&fetch->frame_resample,pPlane->swapDirection,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_SWAPDIRECTION_SHIFT,
                   IMXDPUV2_FETCHECO9_FRAMERESAMPLING_PIXENG_FETCHECO9_SWAPDIRECTION_MASK);
        /*layer property*/
        DpuSetReg(&fetch->layer_property,IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_TILEMODE0__TILE_FILL_ZERO,
                   IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_TILEMODE0_SHIFT,
                   IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_TILEMODE0_MASK);
        DpuSetReg(&fetch->layer_property,1,
                   IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_CLIPWINDOWENABLE0_SHIFT,
                   IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_CLIPWINDOWENABLE0_MASK);
        DpuSetReg(&fetch->layer_property,1,
                   IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_SOURCEBUFFERENABLE0_SHIFT,
                   IMXDPUV2_FETCHECO9_LAYERPROPERTY0_PIXENG_FETCHECO9_SOURCEBUFFERENABLE0_MASK);

        //color bits and shift
        DpuSetReg(&fetch->color_bits,pPlane->colorBits,
                   IMXDPUV2_FETCHECO9_COLORCOMPONENTBITS0_PIXENG_FETCHECO9_COMPONENTBITSALPHA0_SHIFT,0xffffffff);
        DpuSetReg(&fetch->color_shift,pPlane->colorShift,
                   IMXDPUV2_FETCHECO9_COLORCOMPONENTSHIFT0_PIXENG_FETCHECO9_COMPONENTSHIFTALPHA0_SHIFT,0xffffffff);

        //control
        DpuSetReg(&fetch->control, pPlane->control, 0, 0xffffffff);
    }
    else
    {
        fetch->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a rop unit.
 * @param   pCtx    Blit context
 * @param   rop     Pointer to a rop unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuProgramRop(dpuCtxPtr pCtx, struct rop_unit *rop)
{
    if(pCtx->hwState.rop.state & (DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        rop->in_pipeline = 1;
        DpuSetReg(&rop->control,IMXDPUV2_ROP9_CONTROL_PIXENG_ROP9_MODE__NEUTRAL,
                   IMXDPUV2_ROP9_CONTROL_PIXENG_ROP9_MODE_SHIFT,
                   IMXDPUV2_ROP9_CONTROL_PIXENG_ROP9_MODE_MASK);
    }
    else
    {
        rop->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a color correction matrix unit.
 * @param   pCtx    Blit context
 * @param   matrix  Pointer to a matrix unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuProgramMatrix(dpuCtxPtr pCtx, struct matrix_unit *matrix)
{
    if(pCtx->hwState.matrix.state & DPU_HW_NEUTRAL)
    {
        matrix->in_pipeline = 1;
        DpuSetReg(&matrix->control,IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE__NEUTRAL,
                   IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE_SHIFT,
                   IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE_MASK);
    }
    else if((pCtx->hwState.matrix.state & DPU_HW_MATRIX_PREMUL)&&
            (pCtx->hwState.matrix.state & DPU_HW_WORK))
    {
        matrix->in_pipeline = 1;
        DpuSetReg(&matrix->control,IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE__PREMUL,
                   IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE_SHIFT,
                   IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE_MASK);
    }
    else if((pCtx->hwState.matrix.state & DPU_HW_MATRIX_MATRIX)&&
            (pCtx->hwState.matrix.state & DPU_HW_WORK))
    {

        matrix->in_pipeline = 1;
        DpuSetReg(&matrix->control,IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE__MATRIX,
                   IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE_SHIFT,
                   IMXDPUV2_MATRIX9_CONTROL_PIXENG_MATRIX9_MODE_MASK);
    }
    else
    {
        matrix->in_pipeline = 0;
    }
    return 0;
}

/**
 * Pass the color conversion matrix into register setting.
 * 3.5.8.5 Matrix Setup (pg178, SEERIS-MDR5_IP_Specification_rev1.01-1.1.pdf)
 *     Set Control.MODE field to MATRIX (@see DpuProgramMatrix)
 *     Set matrix elements A11..A44 and offset values C1..C4.
 *
 * 2.10.6 Color Matrix (pg65, SEERIS-MDR5_IP_Specification_rev1.01-1.1.pdf)
 *     Describes the layout of the matrix.
 * @param   pCtx    Dpu context handle.
 * @param   matrix  Pointer to an array with matrix values.
 *                  If NULL, color conversion matrix is disabled.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuSetMatrixElements(dpuCtxPtr pCtx,
                        const uint32_t *in_matrix)
{
    if (in_matrix == NULL)
    {
        DpuDisableCscMatrix(pCtx);
        return 0;
    }

    DpuEnableCscMatrix(pCtx);

    blitConfigPtr pBlitCfg = &pCtx->blitCfg;
    struct matrix_unit* matrix = &pBlitCfg->matrix;

    DpuSetReg(&matrix->red0, in_matrix[0], IMXDPUV2_MATRIX9_RED0_PIXENG_MATRIX9_A11_SHIFT, IMXDPUV2_MATRIX9_RED0_PIXENG_MATRIX9_A11_MASK);
    DpuSetReg(&matrix->red0, in_matrix[1], IMXDPUV2_MATRIX9_RED0_PIXENG_MATRIX9_A12_SHIFT, IMXDPUV2_MATRIX9_RED0_PIXENG_MATRIX9_A12_MASK);
    DpuSetReg(&matrix->red1, in_matrix[2], IMXDPUV2_MATRIX9_RED1_PIXENG_MATRIX9_A13_SHIFT, IMXDPUV2_MATRIX9_RED1_PIXENG_MATRIX9_A13_MASK);
    DpuSetReg(&matrix->red1, in_matrix[3], IMXDPUV2_MATRIX9_RED1_PIXENG_MATRIX9_A14_SHIFT, IMXDPUV2_MATRIX9_RED1_PIXENG_MATRIX9_A14_MASK);

    DpuSetReg(&matrix->green0, in_matrix[4], IMXDPUV2_MATRIX9_GREEN0_PIXENG_MATRIX9_A21_SHIFT, IMXDPUV2_MATRIX9_GREEN0_PIXENG_MATRIX9_A21_MASK);
    DpuSetReg(&matrix->green0, in_matrix[5], IMXDPUV2_MATRIX9_GREEN0_PIXENG_MATRIX9_A22_SHIFT, IMXDPUV2_MATRIX9_GREEN0_PIXENG_MATRIX9_A22_MASK);
    DpuSetReg(&matrix->green1, in_matrix[6], IMXDPUV2_MATRIX9_GREEN1_PIXENG_MATRIX9_A23_SHIFT, IMXDPUV2_MATRIX9_GREEN1_PIXENG_MATRIX9_A23_MASK);
    DpuSetReg(&matrix->green1, in_matrix[7], IMXDPUV2_MATRIX9_GREEN1_PIXENG_MATRIX9_A24_SHIFT, IMXDPUV2_MATRIX9_GREEN1_PIXENG_MATRIX9_A24_MASK);

    DpuSetReg(&matrix->blue0, in_matrix[8], IMXDPUV2_MATRIX9_BLUE0_PIXENG_MATRIX9_A31_SHIFT, IMXDPUV2_MATRIX9_BLUE0_PIXENG_MATRIX9_A31_MASK);
    DpuSetReg(&matrix->blue0, in_matrix[9], IMXDPUV2_MATRIX9_BLUE0_PIXENG_MATRIX9_A32_SHIFT, IMXDPUV2_MATRIX9_BLUE0_PIXENG_MATRIX9_A32_MASK);
    DpuSetReg(&matrix->blue1, in_matrix[10], IMXDPUV2_MATRIX9_BLUE1_PIXENG_MATRIX9_A33_SHIFT, IMXDPUV2_MATRIX9_BLUE1_PIXENG_MATRIX9_A33_MASK);
    DpuSetReg(&matrix->blue1, in_matrix[11], IMXDPUV2_MATRIX9_BLUE1_PIXENG_MATRIX9_A34_SHIFT, IMXDPUV2_MATRIX9_BLUE1_PIXENG_MATRIX9_A34_MASK);

    DpuSetReg(&matrix->alpha0, in_matrix[12], IMXDPUV2_MATRIX9_ALPHA0_PIXENG_MATRIX9_A41_SHIFT, IMXDPUV2_MATRIX9_ALPHA0_PIXENG_MATRIX9_A41_MASK);
    DpuSetReg(&matrix->alpha0, in_matrix[13], IMXDPUV2_MATRIX9_ALPHA0_PIXENG_MATRIX9_A42_SHIFT, IMXDPUV2_MATRIX9_ALPHA0_PIXENG_MATRIX9_A42_MASK);
    DpuSetReg(&matrix->alpha1, in_matrix[14], IMXDPUV2_MATRIX9_ALPHA1_PIXENG_MATRIX9_A43_SHIFT, IMXDPUV2_MATRIX9_ALPHA1_PIXENG_MATRIX9_A43_MASK);
    DpuSetReg(&matrix->alpha1, in_matrix[15], IMXDPUV2_MATRIX9_ALPHA1_PIXENG_MATRIX9_A44_SHIFT, IMXDPUV2_MATRIX9_ALPHA1_PIXENG_MATRIX9_A44_MASK);

    return 0;
}

/**
 * Prepare register configuration for a horizontal scaler unit.
 * @param   pCtx    Blit context
 * @param   hscaler Pointer to a horizontal scaler unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuProgramHscaler(dpuCtxPtr pCtx, struct hscaler_unit *hscaler)
{
    if(pCtx->hwState.hscaler.state & DPU_HW_NEUTRAL)
    {
        hscaler->in_pipeline = 1;
        DpuSetReg(&hscaler->control,IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_MODE__NEUTRAL,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_MODE_SHIFT,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_MODE_MASK);
    }
    else if(pCtx->hwState.hscaler.state & DPU_HW_WORK)
    {
        hscaler->in_pipeline = 1;
        DpuSetReg(&hscaler->control,IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_MODE__ACTIVE,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_MODE_SHIFT,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_MODE_MASK);
        if(pCtx->hwState.hscaler.state & DPU_HW_SCALER_UP)
            DpuSetReg(&hscaler->control,IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_SCALE_MODE__UPSCALE,
                       IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_SCALE_MODE_SHIFT,
                       IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_SCALE_MODE_MASK);
        else
            DpuSetReg(&hscaler->control,IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_SCALE_MODE__DOWNSCALE,
                       IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_SCALE_MODE_SHIFT,
                       IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_SCALE_MODE_MASK);
        DpuSetReg(&hscaler->control,IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_FILTER_MODE__LINEAR,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_FILTER_MODE_SHIFT,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_FILTER_MODE_MASK);
        DpuSetReg(&hscaler->control,pCtx->state.houtputSize-1,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_OUTPUT_SIZE_SHIFT,
                   IMXDPUV2_HSCALER9_CONTROL_PIXENG_HSCALER9_OUTPUT_SIZE_MASK);
        DpuSetReg(&hscaler->setup1,pCtx->state.hscalerFactor,
                   IMXDPUV2_HSCALER9_SETUP1_PIXENG_HSCALER9_SCALE_FACTOR_SHIFT,
                   IMXDPUV2_HSCALER9_SETUP1_PIXENG_HSCALER9_SCALE_FACTOR_MASK);
    }
    else
    {
        hscaler->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a verical scaler unit.
 * @param   pCtx    Blit context
 * @param   vscaler Pointer to a vertical scaler unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuProgramVscaler(dpuCtxPtr pCtx, struct vscaler_unit *vscaler)
{
    if(pCtx->hwState.vscaler.state & DPU_HW_NEUTRAL)
    {
        vscaler->in_pipeline = 1;
        DpuSetReg(&vscaler->control,IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_MODE__NEUTRAL,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_MODE_SHIFT,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_MODE_MASK);
    }
    else if(pCtx->hwState.vscaler.state & DPU_HW_WORK)
    {
        vscaler->in_pipeline = 1;
        DpuSetReg(&vscaler->control,IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_MODE__ACTIVE,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_MODE_SHIFT,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_MODE_MASK);
        if(pCtx->hwState.vscaler.state & DPU_HW_SCALER_UP)
        {
            DpuSetReg(&vscaler->control,IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_SCALE_MODE__UPSCALE,
                       IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_SCALE_MODE_SHIFT,
                       IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_SCALE_MODE_MASK);
        }
        else
        {
            DpuSetReg(&vscaler->control,IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_SCALE_MODE__DOWNSCALE,
                       IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_SCALE_MODE_SHIFT,
                       IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_SCALE_MODE_MASK);
        }
        DpuSetReg(&vscaler->control,IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_FILTER_MODE__LINEAR,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_FILTER_MODE_SHIFT,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_FILTER_MODE_MASK);
        DpuSetReg(&vscaler->control,pCtx->state.voutputSize-1,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_OUTPUT_SIZE_SHIFT,
                   IMXDPUV2_VSCALER9_CONTROL_PIXENG_VSCALER9_OUTPUT_SIZE_MASK);
        DpuSetReg(&vscaler->setup1,pCtx->state.vscalerFactor,
                   IMXDPUV2_VSCALER9_SETUP1_PIXENG_VSCALER9_SCALE_FACTOR_SHIFT,
                   IMXDPUV2_VSCALER9_SETUP1_PIXENG_VSCALER9_SCALE_FACTOR_MASK);
        if (pCtx->src.deinterlace)
            DpuSetReg(&vscaler->setup2,pCtx->state.vscalerPhaseOffset,
                       IMXDPUV2_VSCALER9_SETUP2_PIXENG_VSCALER9_PHASE_OFFSET_SHIFT,
                       IMXDPUV2_VSCALER9_SETUP2_PIXENG_VSCALER9_PHASE_OFFSET_MASK);
    }
    else
    {
        vscaler->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a blitblend unit.
 * @param   pCtx        Blit context
 * @param   blitblend   Pointer to a blitblend unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuProgramBlitBlend(dpuCtxPtr pCtx, struct blitblend_unit *blitblend)
{
    if(pCtx->hwState.blitblend.state & DPU_HW_NEUTRAL)
    {
        blitblend->in_pipeline = 1;
        DpuSetReg(&blitblend->control,IMXDPUV2_BLITBLEND9_CONTROL_PIXENG_BLITBLEND9_MODE__NEUTRAL,
                   IMXDPUV2_BLITBLEND9_CONTROL_PIXENG_BLITBLEND9_MODE_SHIFT,
                   IMXDPUV2_BLITBLEND9_CONTROL_PIXENG_BLITBLEND9_MODE_MASK);
    }
    else if(pCtx->hwState.blitblend.state & DPU_HW_WORK)
    {
        blitblend->in_pipeline = 1;
        DpuSetReg(&blitblend->control,IMXDPUV2_BLITBLEND9_CONTROL_PIXENG_BLITBLEND9_MODE__OPERATION,
                   IMXDPUV2_BLITBLEND9_CONTROL_PIXENG_BLITBLEND9_MODE_SHIFT,
                   IMXDPUV2_BLITBLEND9_CONTROL_PIXENG_BLITBLEND9_MODE_MASK);
        DpuSetReg(&blitblend->const_color,pCtx->state.blendConstColor,
                   IMXDPUV2_BLITBLEND9_CONSTANTCOLOR_PIXENG_BLITBLEND9_CONSTANTALPHA_SHIFT,0xffffffff);
        DpuSetReg(&blitblend->red_func,pCtx->state.srcColorBlendFunc,
                   IMXDPUV2_BLITBLEND9_COLORREDBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORREDSRC_SHIFT,
                   IMXDPUV2_BLITBLEND9_COLORREDBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORREDSRC_MASK);
        DpuSetReg(&blitblend->red_func,pCtx->state.dstColorBlendFunc,
                   IMXDPUV2_BLITBLEND9_COLORREDBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORREDDST_SHIFT,
                   IMXDPUV2_BLITBLEND9_COLORREDBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORREDDST_MASK);
        DpuSetReg(&blitblend->green_func,pCtx->state.srcColorBlendFunc,
                   IMXDPUV2_BLITBLEND9_COLORGREENBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORGREENSRC_SHIFT,
                   IMXDPUV2_BLITBLEND9_COLORGREENBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORGREENSRC_MASK);
        DpuSetReg(&blitblend->green_func,pCtx->state.dstColorBlendFunc,
                   IMXDPUV2_BLITBLEND9_COLORGREENBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORGREENDST_SHIFT,
                   IMXDPUV2_BLITBLEND9_COLORGREENBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORGREENDST_MASK);
        DpuSetReg(&blitblend->blue_func,pCtx->state.srcColorBlendFunc,
                   IMXDPUV2_BLITBLEND9_COLORBLUEBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORBLUESRC_SHIFT,
                   IMXDPUV2_BLITBLEND9_COLORBLUEBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORBLUESRC_MASK);
        DpuSetReg(&blitblend->blue_func,pCtx->state.dstColorBlendFunc,
                   IMXDPUV2_BLITBLEND9_COLORBLUEBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORBLUEDST_SHIFT,
                   IMXDPUV2_BLITBLEND9_COLORBLUEBLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCCOLORBLUEDST_MASK);
        DpuSetReg(&blitblend->alpha_func,pCtx->state.srcAlphaBlendFunc,
                   IMXDPUV2_BLITBLEND9_ALPHABLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCALPHASRC_SHIFT,
                   IMXDPUV2_BLITBLEND9_ALPHABLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCALPHASRC_MASK);
        DpuSetReg(&blitblend->alpha_func,pCtx->state.dstAlphaBlendFunc,
                   IMXDPUV2_BLITBLEND9_ALPHABLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCALPHADST_SHIFT,
                   IMXDPUV2_BLITBLEND9_ALPHABLENDFUNCTION_PIXENG_BLITBLEND9_BLENDFUNCALPHADST_MASK);
        DpuSetReg(&blitblend->blend_mode1,pCtx->state.colorBlendMode,
                   IMXDPUV2_BLITBLEND9_BLENDMODE1_PIXENG_BLITBLEND9_BLENDMODECOLORRED_SHIFT,
                   IMXDPUV2_BLITBLEND9_BLENDMODE1_PIXENG_BLITBLEND9_BLENDMODECOLORRED_MASK);
        DpuSetReg(&blitblend->blend_mode1,pCtx->state.colorBlendMode,
                   IMXDPUV2_BLITBLEND9_BLENDMODE1_PIXENG_BLITBLEND9_BLENDMODECOLORGREEN_SHIFT,
                   IMXDPUV2_BLITBLEND9_BLENDMODE1_PIXENG_BLITBLEND9_BLENDMODECOLORGREEN_MASK);
        DpuSetReg(&blitblend->blend_mode2,pCtx->state.colorBlendMode,
                   IMXDPUV2_BLITBLEND9_BLENDMODE2_PIXENG_BLITBLEND9_BLENDMODECOLORBLUE_SHIFT,
                   IMXDPUV2_BLITBLEND9_BLENDMODE2_PIXENG_BLITBLEND9_BLENDMODECOLORBLUE_MASK);
        DpuSetReg(&blitblend->blend_mode2,pCtx->state.alphaBlendMode,
                   IMXDPUV2_BLITBLEND9_BLENDMODE2_PIXENG_BLITBLEND9_BLENDMODEALPHA_SHIFT,
                   IMXDPUV2_BLITBLEND9_BLENDMODE2_PIXENG_BLITBLEND9_BLENDMODEALPHA_MASK);
    }
    else
    {
        blitblend->in_pipeline = 0;
    }
    return 0;
}

/**
 * Prepare register configuration for a store unit.
 * @param   pCtx    Blit context
 * @param   store   Pointer to a store unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuProgramStore(dpuCtxPtr pCtx, struct store_unit *store)
{
#define ISRSET(val) ((val & IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSRED0_MASK) ? 1 : 0)
#define ISGSET(val) ((val & IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSGREEN0_MASK) ? 1 : 0)
#define ISBSET(val) ((val & IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSBLUE0_MASK) ? 1 : 0)
#define ISASET(val) ((val & IMXDPUV2_FETCHDECODE9_COLORCOMPONENTBITS0_PIXENG_FETCHDECODE9_COMPONENTBITSALPHA0_MASK) ? 1 : 0)

    dpuSurfPtr pSurf=&pCtx->dst;
    dpuPlanePtr pPlane=&pSurf->plane[0];
#if defined(LINUX)
    blitConfigPtr pBlitCfg = &pCtx->blitCfg;
#endif

    store->in_pipeline = 1;
    DpuSetReg(&store->burst_buf,16,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_SETBURSTLENGTH_SHIFT,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_SETBURSTLENGTH_MASK);
    DpuSetReg(&store->burst_buf,255,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_BURSTTIMEOUT_SHIFT,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_BURSTTIMEOUT_MASK);
    DpuSetReg(&store->burst_buf,1,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_BURSTTIMEREN_SHIFT,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_BURSTTIMEREN_MASK);
    DpuSetReg(&store->burst_buf,255,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_FLEXIBLEBURSTLENGTHMAX_SHIFT,
               IMXDPUV2_STORE9_BURSTBUFFERMANAGEMENT_PIXENG_STORE9_FLEXIBLEBURSTLENGTHMAX_MASK);

    DpuSetReg(&store->buf_address0,(pPlane->phyAddr+pPlane->offset) & 0xFFFFFFFF,
               IMXDPUV2_STORE9_BASEADDRESS0_PIXENG_STORE9_BASEADDRESS0_SHIFT,
               IMXDPUV2_STORE9_BASEADDRESS0_PIXENG_STORE9_BASEADDRESS0_MASK);
    DpuSetReg(&store->buf_addressMSB0,(pPlane->phyAddr+pPlane->offset) >> 32,
                   IMXDPUV2_STORE9_BASEADDRESSMSB0_PIXENG_STORE9_BASEADDRESSMSB0_SHIFT,
                   IMXDPUV2_STORE9_BASEADDRESSMSB0_PIXENG_STORE9_BASEADDRESSMSB0_MASK);
#if defined(LINUX)
    if (pBlitCfg->imxdpuv2_use_dma_fd) {
        pBlitCfg->imxdpuv2_plane_info.dst_plane_fd[0] = pPlane->fd;
        pBlitCfg->imxdpuv2_plane_info.dst_plane_offset[0] = pPlane->fd_offset + pPlane->offset;
    }
#endif
    DpuSetReg(&store->buf_attributes0,pPlane->stride_bytes-1,
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_STRIDE0_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_STRIDE0_MASK);
    DpuSetReg(&store->buf_attributes0, ISASET(pPlane->colorBits),
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_ALPHAENABLE0_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_ALPHAENABLE0_MASK);
    DpuSetReg(&store->buf_attributes0, ISRSET(pPlane->colorBits),
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_REDENABLE0_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_REDENABLE0_MASK);
    DpuSetReg(&store->buf_attributes0, ISGSET(pPlane->colorBits),
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_GREENENABLE0_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_GREENENABLE0_MASK);
    DpuSetReg(&store->buf_attributes0, ISBSET(pPlane->colorBits),
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_BLUEENABLE0_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_BLUEENABLE0_MASK);

    if(pCtx->state.flag == USE_SRC_CONST_COLOR && DpuCheckFastFill(pPlane))
    {
        DpuSetReg(&store->buf_attributes0,pPlane->bpp*2,
                    IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_BITSPERPIXEL0_SHIFT,
                    IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_BITSPERPIXEL0_MASK);
    }
    else
    {
        DpuSetReg(&store->buf_attributes0,pPlane->bpp,
                            IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_BITSPERPIXEL0_SHIFT,
                            IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES0_PIXENG_STORE9_BITSPERPIXEL0_MASK);
    }

    DpuSetReg(&store->buf_dimension,(pPlane->width-1),
               IMXDPUV2_STORE9_DESTINATIONBUFFERDIMENSION_PIXENG_STORE9_LINEWIDTH_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERDIMENSION_PIXENG_STORE9_LINEWIDTH_MASK);
    DpuSetReg(&store->buf_dimension,(pPlane->height-1),
               IMXDPUV2_STORE9_DESTINATIONBUFFERDIMENSION_PIXENG_STORE9_LINECOUNT_SHIFT,
               IMXDPUV2_STORE9_DESTINATIONBUFFERDIMENSION_PIXENG_STORE9_LINECOUNT_MASK);
    store->color_bits =pPlane->colorBits;
    store->color_shift =pPlane->colorShift;

    store->control = pPlane->control; /**/

    /* planar yuv output support on imx9 seeris-mdr5 */
    if (pCtx->hwState.store.state & DPU_HW_STORE_YUV && pSurf->validYUVPlane > 1)
    {
        if(pSurf->plane[1].phyAddr != 0) {
            pPlane = &pSurf->plane[1];
            store->color_bits |= pPlane->colorBits;
            store->color_shift |= pPlane->colorShift;
            DpuSetReg(&store->buf_address1,(pPlane->phyAddr+pPlane->offset) & 0xFFFFFFFF,
                       IMXDPUV2_STORE9_BASEADDRESS1_PIXENG_STORE9_BASEADDRESS1_SHIFT,
                       IMXDPUV2_STORE9_BASEADDRESS1_PIXENG_STORE9_BASEADDRESS1_MASK);
            DpuSetReg(&store->buf_addressMSB1,(pPlane->phyAddr+pPlane->offset) >> 32,
                       IMXDPUV2_STORE9_BASEADDRESSMSB1_PIXENG_STORE9_BASEADDRESSMSB1_SHIFT,
                       IMXDPUV2_STORE9_BASEADDRESSMSB1_PIXENG_STORE9_BASEADDRESSMSB1_MASK);
#if defined(LINUX)
            if (pBlitCfg->imxdpuv2_use_dma_fd) {
                pBlitCfg->imxdpuv2_plane_info.dst_plane_fd[1] = pPlane->fd;
                pBlitCfg->imxdpuv2_plane_info.dst_plane_offset[1] = pPlane->fd_offset + pPlane->offset;
            }
#endif
            DpuSetReg(&store->buf_attributes1,pPlane->stride_bytes-1,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_STRIDE1_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_STRIDE1_MASK);
            DpuSetReg(&store->buf_attributes1,ISASET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_ALPHAENABLE1_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_ALPHAENABLE1_MASK);
            DpuSetReg(&store->buf_attributes1,ISRSET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_REDENABLE1_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_REDENABLE1_MASK);
            DpuSetReg(&store->buf_attributes1,ISGSET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_GREENENABLE1_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_GREENENABLE1_MASK);
            DpuSetReg(&store->buf_attributes1,ISBSET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_BLUEENABLE1_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_BLUEENABLE1_MASK);
            DpuSetReg(&store->buf_attributes1,IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_XDOWNSCALE1__HALF,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_XDOWNSCALE1_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_XDOWNSCALE1_MASK);
            if(pSurf->colorFormat != DPU_SURF_COLOR_FORMAT_YUV_2PLANE_422) {
                DpuSetReg(&store->buf_attributes1,IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_YDOWNSCALE1__HALF,
                           IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_YDOWNSCALE1_SHIFT,
                           IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_YDOWNSCALE1_MASK);
            }
            DpuSetReg(&store->buf_attributes1,pPlane->bpp,
                      IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_BITSPERPIXEL1_SHIFT,
                      IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_BITSPERPIXEL1_MASK);
        }

        if(pSurf->plane[2].phyAddr != 0) {
            pPlane = &pSurf->plane[2];
            store->color_bits |= pPlane->colorBits;
            store->color_shift |= pPlane->colorShift;
            DpuSetReg(&store->buf_address2,(pPlane->phyAddr+pPlane->offset) & 0xFFFFFFFF,
                       IMXDPUV2_STORE9_BASEADDRESS2_PIXENG_STORE9_BASEADDRESS2_SHIFT,
                       IMXDPUV2_STORE9_BASEADDRESS2_PIXENG_STORE9_BASEADDRESS2_MASK);
            DpuSetReg(&store->buf_addressMSB2,(pPlane->phyAddr+pPlane->offset) >> 32,
                       IMXDPUV2_STORE9_BASEADDRESSMSB2_PIXENG_STORE9_BASEADDRESSMSB2_SHIFT,
                       IMXDPUV2_STORE9_BASEADDRESSMSB2_PIXENG_STORE9_BASEADDRESSMSB2_MASK);
#if defined(LINUX)
            if (pBlitCfg->imxdpuv2_use_dma_fd) {
                pBlitCfg->imxdpuv2_plane_info.dst_plane_fd[2] = pPlane->fd;
                pBlitCfg->imxdpuv2_plane_info.dst_plane_offset[2] = pPlane->fd_offset + pPlane->offset;
            }
#endif
            DpuSetReg(&store->buf_attributes2,pPlane->stride_bytes-1,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_STRIDE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_STRIDE2_MASK);
            DpuSetReg(&store->buf_attributes2,ISASET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_ALPHAENABLE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_ALPHAENABLE2_MASK);
            DpuSetReg(&store->buf_attributes2,ISRSET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_REDENABLE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_REDENABLE2_MASK);
            DpuSetReg(&store->buf_attributes2,ISGSET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_GREENENABLE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_GREENENABLE2_MASK);
            DpuSetReg(&store->buf_attributes2,ISBSET(pPlane->colorBits),
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_BLUEENABLE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_BLUEENABLE2_MASK);
            DpuSetReg(&store->buf_attributes2,IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_XDOWNSCALE1__HALF,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_XDOWNSCALE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_XDOWNSCALE2_MASK);
            DpuSetReg(&store->buf_attributes2,IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES1_PIXENG_STORE9_YDOWNSCALE1__HALF,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_YDOWNSCALE2_SHIFT,
                       IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_YDOWNSCALE2_MASK);
            DpuSetReg(&store->buf_attributes2,pPlane->bpp,
                        IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_BITSPERPIXEL2_SHIFT,
                        IMXDPUV2_STORE9_DESTINATIONBUFFERATTRIBUTES2_PIXENG_STORE9_BITSPERPIXEL2_MASK);
        }
    }

    return 0;

#undef ISRSET
#undef ISGSET
#undef ISBSET
#undef ISASET
}

/**
 * Prepare register configuration for the blit engine to setup requested interconnections.
 * @param   pCtx    Blit context
 * @param   store   Pointer to a store unit to setup
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuProgramEngcfg(dpuCtxPtr pCtx, struct engcfg_unit *engcfg)
{
    if(pCtx->hwState.fetchDecode.state&DPU_HW_WORK)
    {
        DpuSetReg(&engcfg->fetchdecode9_dynamic,pCtx->hwState.fetchDecode.primSel,
                   IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL_SHIFT,
                   IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL_MASK);
    }

    if(pCtx->hwState.fetchPersp.state&DPU_HW_WORK)
    {
        DpuSetReg(&engcfg->fetchpersp9_dynamic,pCtx->hwState.fetchPersp.primSel,
                   IMXDPUV2_FETCHROT9_CFG_FETCHROT9_DYNAMIC_PIXENG_FETCHROT9CFG_FETCHROT9_SRC_SEL_SHIFT,
                   IMXDPUV2_FETCHROT9_CFG_FETCHROT9_DYNAMIC_PIXENG_FETCHROT9CFG_FETCHROT9_SRC_SEL_MASK);
    }

    if(pCtx->hwState.rop.state&(DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        DpuSetReg(&engcfg->rop9_dynamic,IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_CLKEN__AUTOMATIC,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_CLKEN_SHIFT,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_CLKEN_MASK);
        DpuSetReg(&engcfg->rop9_dynamic,pCtx->hwState.rop.primSel,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_PRIM_SEL_SHIFT,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_PRIM_SEL_MASK);
        DpuSetReg(&engcfg->rop9_dynamic,pCtx->hwState.rop.secSel,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_SEC_SEL_SHIFT,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_SEC_SEL_MASK);
        DpuSetReg(&engcfg->rop9_dynamic,pCtx->hwState.rop.tertSel,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_TERT_SEL_SHIFT,
                   IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_TERT_SEL_MASK);
    }

    if(pCtx->hwState.matrix.state&(DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        DpuSetReg(&engcfg->matrix9_dynamic,IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_CLKEN__AUTOMATIC,
                   IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_CLKEN_SHIFT,
                   IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_CLKEN_MASK);
        DpuSetReg(&engcfg->matrix9_dynamic,pCtx->hwState.matrix.primSel,
                   IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_SRC_SEL_SHIFT,
                   IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_SRC_SEL_MASK);
    }

    if(pCtx->hwState.hscaler.state&(DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        DpuSetReg(&engcfg->hscaler9_dynamic,IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_CLKEN__AUTOMATIC,
                   IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_CLKEN_SHIFT,
                   IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_CLKEN_MASK);
        DpuSetReg(&engcfg->hscaler9_dynamic,pCtx->hwState.hscaler.primSel,
                   IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_SRC_SEL_SHIFT,
                   IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_SRC_SEL_MASK);
    }

    if(pCtx->hwState.vscaler.state&(DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        DpuSetReg(&engcfg->vscaler9_dynamic,IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_CLKEN__AUTOMATIC,
                   IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_CLKEN_SHIFT,
                   IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_CLKEN_MASK);
        DpuSetReg(&engcfg->vscaler9_dynamic,pCtx->hwState.vscaler.primSel,
                   IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_SRC_SEL_SHIFT,
                   IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_SRC_SEL_MASK);
    }

    if(pCtx->hwState.blitblend.state&(DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        DpuSetReg(&engcfg->blitblend9_dynamic,IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN__AUTOMATIC,
                   IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN_SHIFT,
                   IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN_MASK);
        DpuSetReg(&engcfg->blitblend9_dynamic,pCtx->hwState.blitblend.primSel,
                   IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_PRIM_SEL_SHIFT,
                   IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_PRIM_SEL_MASK);
        DpuSetReg(&engcfg->blitblend9_dynamic,pCtx->hwState.blitblend.secSel,
                   IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_SEC_SEL_SHIFT,
                   IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_SEC_SEL_MASK);
    }

    if(pCtx->hwState.store.state&(DPU_HW_WORK|DPU_HW_NEUTRAL))
    {
        DpuSetReg(&engcfg->store9_dynamic,pCtx->hwState.store.primSel,
                   IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL_SHIFT,
                   IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL_MASK);
    }
    return 0;
}

/**
 * Prepare setup of the blit engine according to the requested blit configuration.
 * @param   pCtx    Blit context
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuConfigPath(dpuCtxPtr pCtx)
{
    int fetchpersp_prim = 0;
    /* YUV422 mode for fetchrot unit */
    unsigned int yuvrot_mode = 0;
    /* YUV422 raster mode */
    unsigned int yuv_raster_mode = 0;
    dpuBlockState *fetchPersp = &pCtx->hwState.fetchPersp;
    dpuBlockState *fetchDecode = &pCtx->hwState.fetchDecode;
    dpuBlockState *fetchEco = &pCtx->hwState.fetchEco;

    dbg(DBG_INFO, "-----------state.flag:0x%x----------\n",pCtx->state.flag);

    DpuSetSurfInfo(&pCtx->src);
    DpuSetSurfInfo(&pCtx->dst);

    /* DPU has no special hardware for gray color format support.
     * For G2D_GRAY8/G2D_GRAY10 src, we replicate the gray values for all R/G/B
     * color components.
     * For G2D_GRAY8/G2D_GRAY10 dst, we use the luminance value of YUV mode (BT601_FR)
     * as gray value since they are the same.
     */
    if (pCtx->dst.format == DPU_SURF_FORMAT_GRAY8)
    {
        pCtx->dst.plane[0].colorBits = (8 << 24);
        pCtx->dst.validYUVPlane = 1;
        pCtx->dst.colorSpace = DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_FULL;
    }
    if (pCtx->dst.format == DPU_SURF_FORMAT_GRAY10)
    {
        pCtx->dst.plane[0].colorBits = (10 << 24);
        pCtx->dst.validYUVPlane = 1;
        pCtx->dst.colorSpace = DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_FULL;
    }

    if (pCtx->src.colorSpace != DPU_SURF_COLOR_SPACE_RGB)
    {
        pCtx->src.colorSpace = pCtx->colorSpace;
    }

    if (pCtx->dst.colorSpace != DPU_SURF_COLOR_SPACE_RGB)
    {
        pCtx->dst.colorSpace = pCtx->colorSpace;
    }

    if (pCtx->state.flag & USE_COORD_BUF)
    {
        fetchpersp_prim = 1;
    }

    if((pCtx->src.rot == DPU_90_DEGREE || pCtx->src.rot == DPU_270_DEGREE) && !IS_YUV(pCtx->src.format))
    {
        if(!(pCtx->state.flag & USE_SCALER) && (!pCtx->src.validYUVPlane) && (!(pCtx->state.flag & USE_SEC_SOURCE)))
        {
            fetchpersp_prim = 1;

            pCtx->hwState.burst_length = 8;
            pCtx->hwState.burst_bufnum = 32;
        }
        else
        {
            pCtx->hwState.burst_length = 4;
            pCtx->hwState.burst_bufnum = 64;
            /* setting burst_bufnum as 64 can't work on 8qm, the cause is unknown. */
            if( (pCtx->state.flag & USE_SCALER) && (pCtx->state.flag & USE_BLEND) ) {
                pCtx->hwState.burst_bufnum = 32;
            }
        }
    }
    else if(pCtx->src.rot != DPU_0_DEGREE && IS_PACKED_YUV(pCtx->src.format))
    {
        fetchpersp_prim = 1;
        if((pCtx->src.rot == DPU_90_DEGREE || pCtx->src.rot == DPU_270_DEGREE))
        {
            pCtx->hwState.burst_length = 4;
            pCtx->hwState.burst_bufnum = 64;
        }
        else
        {
            pCtx->hwState.burst_length = 16;
            pCtx->hwState.burst_bufnum = 64;
        }
    }
    else if(pCtx->state.flag & USE_COORD_BUF)
    {
        pCtx->hwState.burst_length = 4;
        pCtx->hwState.burst_bufnum = 64;
    }
    else
    {
        pCtx->hwState.burst_length = 16;
        pCtx->hwState.burst_bufnum = 16;
    }

    if(pCtx->state.flag&USE_SRC_CONST_COLOR) {
        pCtx->hwState.fetchDecode.state=DPU_HW_WORK|DPU_HW_FETCH_CONST_COLOR;
        pCtx->src.plane[0].control=(IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE__NORMAL<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE_SHIFT)|
                                   (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT__INACTIVE<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT_SHIFT)|
                                   (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE__REPLICATE<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE_SHIFT);
    }
    else if(pCtx->src.validYUVPlane==3)
    {
        pCtx->hwState.fetchDecode.state=DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE0;
        pCtx->hwState.fetchPersp.state=DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE1;
        pCtx->hwState.fetchEco.state=DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE2;
        pCtx->hwState.fetchDecode.primSel=IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__FETCHROT9;
        pCtx->hwState.fetchPersp.primSel=IMXDPUV2_FETCHROT9_CFG_FETCHROT9_DYNAMIC_PIXENG_FETCHROT9CFG_FETCHROT9_SRC_SEL__FETCHECO9;
        pCtx->src.plane[0].control=(IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE__NORMAL<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE_SHIFT)|
                                   (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT__COMPPACK<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT_SHIFT)|
                                   (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE__INTERPOLATE<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE_SHIFT);
        pCtx->src.plane[1].control=(IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT__COMPPACK<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT_SHIFT);
    }
    else if(pCtx->src.validYUVPlane==2)
    {
        pCtx->hwState.fetchDecode.state=DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE0;

        pCtx->hwState.fetchEco.state=DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE1;
        pCtx->hwState.fetchDecode.primSel=
            IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__FETCHECO9;

        pCtx->src.plane[0].control=(IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE__NORMAL<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE_SHIFT)|
                                   (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT__COMPPACK<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT_SHIFT)|
                                   (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE__INTERPOLATE<<
                                    IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE_SHIFT);
    }
    else if(pCtx->src.validYUVPlane==1)
    {
        switch(pCtx->src.format)
        {
            case DPU_SURF_FORMAT_YUYV422:
                yuvrot_mode = 0;
                yuv_raster_mode = 4;
                break;
            case DPU_SURF_FORMAT_UYVY422:
                yuvrot_mode = 1;
                yuv_raster_mode = 4;
                break;
            case DPU_SURF_FORMAT_YVYU422:
                yuvrot_mode = 2;
                yuv_raster_mode = 6;
                break;
            case DPU_SURF_FORMAT_VYUY422:
                yuvrot_mode = 3;
                yuv_raster_mode = 6;
                break;
            default:
                break;
        }
        if(pCtx->state.flag & USE_COORD_BUF)
        {
            fetchDecode->state = 0;
            fetchDecode->primSel = IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__DISABLE;
            fetchPersp->state = DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE0;
            fetchPersp->primSel = IMXDPUV2_FETCHROT9_CFG_FETCHROT9_DYNAMIC_PIXENG_FETCHROT9CFG_FETCHROT9_SRC_SEL__FETCHECO9;
            pCtx->src.plane[0].control = (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE__ARBITRARY <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_INPUTSELECT__COORDINATE <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_INPUTSELECT_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUV422UPSAMPLINGMODE__INTERPOLATE <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUV422UPSAMPLINGMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_FILTERMODE__BILINEAR <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_FILTERMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUVROT_EN__ENABLE <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUVROT_EN_SHIFT) |
                                         (yuvrot_mode <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUVROT_MODE_SHIFT);
            fetchEco->state = DPU_HW_WORK|DPU_HW_COORD;
            pCtx->coord.map.control = 1 << IMXDPUV2_FETCHECO9_CONTROL_PIXENG_FETCHECO9_RAWPIXEL_SHIFT;
        }
        else if(pCtx->src.rot != DPU_0_DEGREE)
        {
            fetchDecode->state = 0;
            fetchDecode->primSel = IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__DISABLE;
            fetchPersp->state = DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE0;
            pCtx->src.plane[0].control = (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE__NORMAL <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUV422UPSAMPLINGMODE__INTERPOLATE <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUV422UPSAMPLINGMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_FILTERMODE__BILINEAR <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_FILTERMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUVROT_EN__ENABLE <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUVROT_EN_SHIFT) |
                                         (yuvrot_mode <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_YUVROT_MODE_SHIFT);
        }
        else
        {
            pCtx->hwState.fetchDecode.state=DPU_HW_WORK|DPU_HW_FETCH_SRC_YUV|DPU_HW_PLANE0;
            pCtx->src.plane[0].control=(yuv_raster_mode <<
                                        IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE_SHIFT)|
                                       (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT__INACTIVE<<
                                        IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT_SHIFT)|
                                       (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE__INTERPOLATE<<
                                        IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE_SHIFT);
        }
    }
    else
    {
        /*
         * For 1-plane, use decode to fetch the RGB, and it's the default way.
         * For 2-plane, use decode to fetch Y and persp to fetch UV.
         */

        if (fetchpersp_prim)
        {
            fetchPersp->state = DPU_HW_WORK|DPU_HW_FETCH_SRC_RGB|DPU_HW_PLANE0|DPU_HW_FETCH_PRIM;
        }
        else
        {
            fetchDecode->state = DPU_HW_WORK|DPU_HW_FETCH_SRC_RGB|DPU_HW_PLANE0;
            fetchDecode->primSel = IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__DISABLE;
        }

        if (pCtx->state.flag & USE_COORD_BUF) {
            fetchDecode->state = 0;
            fetchDecode->primSel = IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__DISABLE;
            fetchEco->state = DPU_HW_WORK|DPU_HW_COORD;
            fetchPersp->primSel = IMXDPUV2_FETCHROT9_CFG_FETCHROT9_DYNAMIC_PIXENG_FETCHROT9CFG_FETCHROT9_SRC_SEL__FETCHECO9;
            pCtx->src.plane[0].control = (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE__ARBITRARY <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_RASTERMODE_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_INPUTSELECT__COORDINATE <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_INPUTSELECT_SHIFT) |
                                         (IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_FILTERMODE__BILINEAR <<
                                          IMXDPUV2_FETCHROT9_CONTROL_PIXENG_FETCHROT9_FILTERMODE_SHIFT);
            pCtx->coord.map.control = 1 << IMXDPUV2_FETCHECO9_CONTROL_PIXENG_FETCHECO9_RAWPIXEL_SHIFT;
        } else {
            pCtx->src.plane[0].control=(IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE__NORMAL<<
                                        IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_RASTERMODE_SHIFT)|
                                       (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT__INACTIVE<<
                                        IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_INPUTSELECT_SHIFT)|
                                       (IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE__REPLICATE<<
                                        IMXDPUV2_FETCHDECODE9_CONTROL_PIXENG_FETCHDECODE9_YUV422UPSAMPLINGMODE_SHIFT);
        }
    }

    if(pCtx->state.flag&USE_SRC_PREMUL_SRC_ALPHA) {
        if (fetchpersp_prim) {
            pCtx->hwState.fetchPersp.state |= DPU_HW_FETCH_PREMUL_SRC_ALPHA;
        } else {
            pCtx->hwState.fetchDecode.state |= DPU_HW_FETCH_PREMUL_SRC_ALPHA;
        }
    }
    if(pCtx->state.flag&USE_SRC_PREMUL_CONST_ALPHA) {
        if (fetchpersp_prim) {
            pCtx->hwState.fetchPersp.state |= DPU_HW_FETCH_PREMUL_CONST_ALPHA;
        } else {
            pCtx->hwState.fetchDecode.state |= DPU_HW_FETCH_PREMUL_CONST_ALPHA;
        }
    }
    if(pCtx->state.flag&USE_SRC_CONST_ALPHA) {
        if (fetchpersp_prim) {
            pCtx->hwState.fetchPersp.state |= DPU_HW_FETCH_CONST_ALPHA;
        } else {
            pCtx->hwState.fetchDecode.state |= DPU_HW_FETCH_CONST_ALPHA;
        }
    }

    if(pCtx->dst.validYUVPlane==1)
    {
        switch(pCtx->dst.format)
        {
            case DPU_SURF_FORMAT_YUYV422:
            case DPU_SURF_FORMAT_UYVY422:
                yuv_raster_mode = 1;
                break;
            case DPU_SURF_FORMAT_YVYU422:
            case DPU_SURF_FORMAT_VYUY422:
                yuv_raster_mode = 3;
                break;
            default:
                break;
        }
        pCtx->hwState.store.state=DPU_HW_WORK|DPU_HW_STORE_YUV|DPU_HW_PLANE0;
        pCtx->dst.plane[0].control=(yuv_raster_mode <<
                                    IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_RASTERMODE_SHIFT)|
                                    (pCtx->dst.colorSpace <<
                                    IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUVCONVERSIONMODE_SHIFT) |
                                    (IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUV422DOWNSAMPLINGMODE__COALIGNED<<
                                    IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUV422DOWNSAMPLINGMODE_SHIFT);
    } else if(pCtx->dst.validYUVPlane > 1)
    {
        pCtx->hwState.store.state = DPU_HW_WORK|DPU_HW_STORE_YUV|DPU_HW_PLANE0;
        pCtx->dst.plane[0].control = (IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_RASTERMODE__NORMAL<< 
                                     IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_RASTERMODE_SHIFT) |
                                     (pCtx->colorSpace <<
                                     IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUVCONVERSIONMODE_SHIFT) |
                                    (IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUV422DOWNSAMPLINGMODE__COALIGNED<<
                                    IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUV422DOWNSAMPLINGMODE_SHIFT) |
                                    (IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUV420DOWNSAMPLINGMODE__INTERSPERSED<<
                                    IMXDPUV2_STORE9_CONTROL_PIXENG_STORE9_YUV420DOWNSAMPLINGMODE_SHIFT);
        pCtx->dst.plane[2].control = pCtx->dst.plane[1].control = pCtx->dst.plane[0].control;
    }
    else
    {
        pCtx->hwState.store.state=DPU_HW_WORK|DPU_HW_STORE_RGB|DPU_HW_PLANE0;
    }

    /*set scaler sequence*/
    if(pCtx->state.flag&USE_HSCALER_UP)
    {
        pCtx->hwState.vscaler.primSel=IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_SRC_SEL__MATRIX9;
        pCtx->hwState.hscaler.primSel=IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_SRC_SEL__VSCALER9;
        /*can be override*/
        pCtx->hwState.blitblend.primSel=IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_PRIM_SEL__HSCALER9;
        pCtx->hwState.store.primSel=IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL__HSCALER9;
    }
    else
    {
        pCtx->hwState.hscaler.primSel=IMXDPUV2_HSCALER9_CFG_HSCALER9_DYNAMIC_PIXENG_HSCALER9CFG_HSCALER9_SRC_SEL__MATRIX9;
        pCtx->hwState.vscaler.primSel=IMXDPUV2_VSCALER9_CFG_VSCALER9_DYNAMIC_PIXENG_VSCALER9CFG_VSCALER9_SRC_SEL__HSCALER9;
        /*can be override*/
        pCtx->hwState.blitblend.primSel=IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_PRIM_SEL__VSCALER9;
        pCtx->hwState.store.primSel=IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL__VSCALER9;
    }

    if(pCtx->state.flag&USE_HSCALER_UP)
    {
        pCtx->hwState.hscaler.state |= DPU_HW_SCALER_UP;
    }
    if(pCtx->state.flag&USE_VSCALER_UP)
    {
        pCtx->hwState.vscaler.state |= DPU_HW_SCALER_UP;
    }

    if((pCtx->state.flag&USE_BLEND)&&(pCtx->src.validYUVPlane<3))
    {
        if(fetchpersp_prim)
        {
            pCtx->hwState.fetchDecode.state=DPU_HW_WORK|DPU_HW_PLANE0;
            pCtx->hwState.fetchDecode.primSel=IMXDPUV2_FETCHDECODE9_CFG_FETCHDECODE9_DYNAMIC_PIXENG_FETCHDECODE9CFG_FETCHDECODE9_SRC_SEL__DISABLE;
            if(pCtx->state.flag&USE_SEC_PREMUL_SRC_ALPHA) {
                pCtx->hwState.fetchDecode.state|=DPU_HW_FETCH_PREMUL_SRC_ALPHA;
            }
            if(pCtx->state.flag&USE_SEC_PREMUL_CONST_ALPHA) {
                pCtx->hwState.fetchDecode.state|=DPU_HW_FETCH_PREMUL_CONST_ALPHA;
            }
            if(pCtx->state.flag&USE_SEC_CONST_ALPHA) {
                pCtx->hwState.fetchDecode.state|=DPU_HW_FETCH_CONST_ALPHA;
            }

            if(pCtx->state.flag&USE_SEC_SOURCE)
            {
                pCtx->hwState.fetchDecode.state|=DPU_HW_FETCH_SRC_RGB;
                DpuSetSurfInfo(&pCtx->sec);
            }
            else
                pCtx->hwState.fetchDecode.state|=DPU_HW_FETCH_DST_RGB;
        }
        else
        {
            pCtx->hwState.fetchPersp.state=DPU_HW_WORK|DPU_HW_PLANE0;
            pCtx->hwState.fetchPersp.primSel=IMXDPUV2_FETCHROT9_CFG_FETCHROT9_DYNAMIC_PIXENG_FETCHROT9CFG_FETCHROT9_SRC_SEL__DISABLE;
            if(pCtx->state.flag&USE_SEC_PREMUL_SRC_ALPHA) {
                pCtx->hwState.fetchPersp.state|=DPU_HW_FETCH_PREMUL_SRC_ALPHA;
            }
            if(pCtx->state.flag&USE_SEC_PREMUL_CONST_ALPHA) {
                pCtx->hwState.fetchPersp.state|=DPU_HW_FETCH_PREMUL_CONST_ALPHA;
            }
            if(pCtx->state.flag&USE_SEC_CONST_ALPHA) {
                pCtx->hwState.fetchPersp.state|=DPU_HW_FETCH_CONST_ALPHA;
            }

            if(pCtx->state.flag&USE_SEC_SOURCE) {
                pCtx->hwState.fetchPersp.state|=DPU_HW_FETCH_SRC_RGB;
                DpuSetSurfInfo(&pCtx->sec);
            } else {
                pCtx->hwState.fetchPersp.state|=DPU_HW_FETCH_DST_RGB;
            }
        }

        pCtx->hwState.store.state=DPU_HW_WORK|DPU_HW_STORE_RGB|DPU_HW_PLANE0;
        pCtx->hwState.store.primSel=IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL__BLITBLEND9;

        pCtx->hwState.rop.state=DPU_HW_NEUTRAL;
        if (fetchpersp_prim)
        {
            pCtx->hwState.rop.primSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_PRIM_SEL__FETCHROT9;
        }
        else
        {
            pCtx->hwState.rop.primSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_PRIM_SEL__FETCHDECODE9;
        }

        pCtx->hwState.rop.secSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_SEC_SEL__DISABLE;
        pCtx->hwState.rop.tertSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_TERT_SEL__DISABLE;

        pCtx->hwState.matrix.state=DPU_HW_NEUTRAL;
        pCtx->hwState.matrix.primSel=IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_SRC_SEL__ROP9;

        pCtx->hwState.blitblend.state=DPU_HW_WORK;
        if(fetchpersp_prim)
        {
            pCtx->hwState.blitblend.secSel=IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_SEC_SEL__FETCHDECODE9;
        }
        else
        {
            pCtx->hwState.blitblend.secSel=IMXDPUV2_BLITBLEND9_CFG_BLITBLEND9_DYNAMIC_PIXENG_BLITBLEND9CFG_BLITBLEND9_SEC_SEL__FETCHROT9;
        }

        if(pCtx->state.flag&USE_SCALER)
        {
            pCtx->hwState.hscaler.state |= DPU_HW_WORK;
            pCtx->hwState.vscaler.state |= DPU_HW_WORK;
        }
        else
        {
            pCtx->hwState.hscaler.state=DPU_HW_NEUTRAL;
            pCtx->hwState.vscaler.state=DPU_HW_NEUTRAL;
        }
    }
    else if((pCtx->state.flag&USE_SRC_BUF)||
            (pCtx->state.flag&USE_SRC_CONST_COLOR))
    {
        if(!(pCtx->hwState.store.state & DPU_HW_STORE_YUV)){
            pCtx->hwState.store.state=DPU_HW_WORK|DPU_HW_STORE_RGB|DPU_HW_PLANE0;
        }

        if(pCtx->state.flag&USE_SCALER)
        {
            pCtx->hwState.rop.state=DPU_HW_NEUTRAL;
            if (fetchpersp_prim)
                pCtx->hwState.rop.primSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_PRIM_SEL__FETCHROT9;
            else
                pCtx->hwState.rop.primSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_PRIM_SEL__FETCHDECODE9;

            pCtx->hwState.rop.secSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_SEC_SEL__DISABLE;
            pCtx->hwState.rop.tertSel=IMXDPUV2_ROP9_CFG_ROP9_DYNAMIC_PIXENG_ROP9CFG_ROP9_TERT_SEL__DISABLE;
            if(pCtx->state.flag&USE_CSC_MATRIX)
            {
                pCtx->hwState.matrix.state=DPU_HW_MATRIX_MATRIX|DPU_HW_WORK;
            }
            else
            {
                pCtx->hwState.matrix.state=DPU_HW_NEUTRAL;
            }
            pCtx->hwState.matrix.primSel=IMXDPUV2_MATRIX9_CFG_MATRIX9_DYNAMIC_PIXENG_MATRIX9CFG_MATRIX9_SRC_SEL__ROP9;

            pCtx->hwState.hscaler.state |= DPU_HW_WORK;
            pCtx->hwState.vscaler.state |= DPU_HW_WORK;
        }
        else if (fetchpersp_prim)
        {
            pCtx->hwState.store.primSel=IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL__FETCHROT9;
        }
        else
        {
            pCtx->hwState.store.primSel=IMXDPUV2_STORE9_CFG_STORE9_DYNAMIC_PIXENG_STORE9CFG_STORE9_SRC_SEL__FETCHDECODE9;
        }
    }
    else
    {
        dbg(DBG_INFO, "unsupported path!!!!!!!!\n");
        return -1;
    }
    return 0;
}

/**
 * Calculate the number of strips needed for the 90/270 rotation workaround.
 * @param   handle  Dpu context handle.
 * @return  Number of strips, 16 pixels high.
 */
int DpuGetRotStripNumber(dpuCtxPtr pCtx)
{
    int retval = (pCtx->src.bottom - pCtx->src.top) / 16;

    if (((pCtx->src.bottom - pCtx->src.top) % 16) != 0) {
        retval += 1;
    }

    return retval;
}

/**
 * Setup src and dst surface of the strip for the 90/270 rotation workaround.
 * Since only source and destination rectangle is changing, only Fetch and Decode units are needed to setup.
 * @param   handle  Dpu context handle.
 * @param   stripIdx  Index of the strip to prepare.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
static int DpuSurfaceInfoStrip(dpuCtxPtr pCtx, int stripIdx) {
    /* Will setup the operation for a sub-tile, 16pixels high
     * The original source/destination rectangle will be kept in context */
	uint32_t top, backupTop  = pCtx->src.top;
	uint32_t bottom, backupBottom = pCtx->src.bottom;
    uint32_t right, backupRight = pCtx->dst.right;
    uint32_t left, backupLeft = pCtx->dst.left;

    top = backupTop + stripIdx * 16;
    bottom = top + 16;
    if (top + 16 > backupBottom)
    {
        bottom = backupBottom;
    }

    if(pCtx->src.rot == DPU_270_DEGREE)
    {
        left = backupLeft + stripIdx * 16;
        right = left + 16;
        if (right > backupRight)
        {
            right = backupRight;
        }
    }
    else
    {
        right = backupRight - stripIdx * 16;
        if ((stripIdx  * 16 + backupLeft + 16) > (backupRight)) {
            left = backupLeft;
        } else {
            left = right - 16;
        }
    }
    pCtx->src.top = top;
    pCtx->src.bottom = bottom;
    pCtx->dst.left =left;
    pCtx->dst.right = right;

    DpuSetSurfInfo(&pCtx->src);
    DpuSetSurfInfo(&pCtx->dst);

    pCtx->src.top = backupTop;
    pCtx->src.bottom = backupBottom;
    pCtx->dst.right = backupRight;
    pCtx->dst.left = backupLeft;
    return 0;
}

/**
 * Setup blit of the strip for the 90/270 rotation workaround.
 * Since only source and destination rectangle is changing, only Fetch and Decode units are needed to setup.
 * @param   handle  Dpu context handle.
 * @param   stripIdx  Index of the strip to prepare.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuRotStripBlit(dpuCtxPtr pCtx, int stripIdx)
{
    blitConfigPtr pBlitCfg=&pCtx->blitCfg;

    if (stripIdx >= DpuGetRotStripNumber(pCtx))
    {
        return -1;
    }

    DpuSurfaceInfoStrip(pCtx, stripIdx);

    DpuProgramFetchDecode(pCtx,&pBlitCfg->fetch_decode);
    DpuProgramFetchPersp(pCtx,&pBlitCfg->fetch_persp);
    DpuProgramStore(pCtx,&pBlitCfg->store);
    return 0;
}
/**
 * Perform clear /fill color operation using blit engine.
 * @param   handle  Dpu context handle.
 * @param   rgba8888    Color to fill the destination rectangle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuClearColor(dpuCtxPtr pCtx, uint32_t rgba8888)
{
    uint32_t flag=0;
    blitConfigPtr pBlitCfg=&pCtx->blitCfg;
    flag=pCtx->state.flag;
    pCtx->src.width=pCtx->dst.width;
    pCtx->src.height=pCtx->dst.height;
    pCtx->src.left=pCtx->dst.left;
    pCtx->src.top=pCtx->dst.top;
    pCtx->src.right=pCtx->dst.right;
    pCtx->src.bottom=pCtx->dst.bottom;
    pCtx->src.constColor=rgba8888;
    pCtx->src.rot = DPU_0_DEGREE;
    pCtx->src.format = DPU_SURF_FORMAT_RGBA8888LE;
    pCtx->state.flag = USE_SRC_CONST_COLOR;
    pCtx->src.plane[0].stride_bytes = pCtx->dst.plane[0].stride_bytes;
    pCtx->src.tiling = G2D_LINEAR;

    DpuConfigPath(pCtx);
    DpuProgramFetchDecode(pCtx,&pBlitCfg->fetch_decode);
    DpuProgramStore(pCtx,&pBlitCfg->store);
    DpuProgramEngcfg(pCtx,&pBlitCfg->engcfg);
    pCtx->state.flag = flag;
    return 0;
}

/**
 * Perform blit operation using blit engine.
 * @param   handle  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuBlit(dpuCtxPtr pCtx)
{
    blitConfigPtr pBlitCfg=&pCtx->blitCfg;

    DpuConfigPath(pCtx);
    if(pCtx->state.flag & USE_90_270_ROT_WORKAROUND) {
        /* For the 90/270 rotation, change the
         * surface setup to the first strip */
        DpuSurfaceInfoStrip(pCtx, 0);
    }
#if defined(LINUX)
    if(pCtx->state.flag & USE_DMA_FD) {
        pBlitCfg->imxdpuv2_use_dma_fd = 1;
        pBlitCfg->imxdpuv2_plane_info.src_plane_fd[0] =
        pBlitCfg->imxdpuv2_plane_info.src_plane_fd[1] =
        pBlitCfg->imxdpuv2_plane_info.src_plane_fd[2] = -1;

        pBlitCfg->imxdpuv2_plane_info.dst_plane_fd[0] =
        pBlitCfg->imxdpuv2_plane_info.dst_plane_fd[1] =
        pBlitCfg->imxdpuv2_plane_info.dst_plane_fd[2] = -1;
    }
#endif
    DpuProgramFetchDecode(pCtx,&pBlitCfg->fetch_decode);
    DpuProgramFetchPersp(pCtx,&pBlitCfg->fetch_persp);
    DpuProgramFetchEco(pCtx,&pBlitCfg->fetch_eco);
    DpuProgramRop(pCtx, &pBlitCfg->rop);
    DpuProgramMatrix(pCtx, &pBlitCfg->matrix);
    DpuProgramHscaler(pCtx, &pBlitCfg->hscaler);
    DpuProgramVscaler(pCtx, &pBlitCfg->vscaler);
    DpuProgramBlitBlend(pCtx, &pBlitCfg->blitblend);
    DpuProgramStore(pCtx,&pBlitCfg->store);
    DpuProgramEngcfg(pCtx,&pBlitCfg->engcfg);
    return 0;
}

/**
 * Assign a hardware unit (DPU) to the blit setup.
 * @param   handle      Dpu context handle.
 * @param   imxdpu_id   Index of the dpu unit to assign
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuDispatch(dpuCtxPtr pCtx, int imxdpu_id)
{
    int ret = 0;
    blitConfigPtr pBlitCfg=&pCtx->blitCfg;
    pBlitCfg->imxdpuv2_id = imxdpu_id;
    return ret;
}

/**
 * Push the blit setting to the hardware.
 * @param   handle  Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuFlush(dpuCtxPtr pCtx)
{
    int ret = 0;

    ret = dpuIoctlBlit(pCtx->fd, pCtx);

    dbg(DBG_DEBUG, "fd:%d ret:%d\n",pCtx->fd,ret);
    memset(&pCtx->blitCfg,0x0,sizeof(blitConfig));
    memset(&pCtx->hwState,0x0,sizeof(dpuHwState));
    return ret;
}

/**
 * Wait until a lit/fill operation is completed.
 * @param   handle      Dpu context handle.
 * @param   imxdpu_id   Index of the dpu unit to wait for
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuWaitCompletion(dpuCtxPtr pCtx, int imxdpu_id)
{
    int ret = 0;

    ret = dpuIoctlWait(pCtx->fd, imxdpu_id);

    dbg(DBG_DEBUG, "fd:%d ret:%d\n",pCtx->fd,ret);

    return ret;
}

/**
 * Return number of dpu units/devices available for blit operation.
 * @param   handle      Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int DpuGetDeviceNum(dpuCtxPtr pCtx)
{
    int ret = 0;

    ret = dpuIoctlGetDeviceNum(pCtx->fd);

    if (ret == 0) {
    	dbg(DBG_ERR, "ERROR: invalid number of dpu devices returned\n");
    	return -1;
    }

    dbg(DBG_DEBUG, "fd:%d ret:%d\n",pCtx->fd,ret);

    return ret;
}

/**
 * Return version of dpu units/devices available for blit operation.
 * @param   handle      Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  >0 Success.
 */
int DpuGetDeviceVersion(dpuCtxPtr pCtx)
{
    int ret = 0;

    ret = dpuIoctlGetDeviceVersion(pCtx->fd);

    if (ret != 1 && ret != 2) {
        dbg(DBG_ERR, "ERROR: invalid version of dpu devices returned\n");
        return -1;
    }

    dbg(DBG_DEBUG, "fd:%d ret:%d\n", pCtx->fd, ret);

    return ret;
}

/**
 * Return one fence FD to sync all blit devices.
 * @param   handle      Dpu context handle.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  >=0 Success.
 */
int DpuGetFenceFD(dpuCtxPtr pCtx)
{
    int ret = 0;

    ret = dpuIoctlGetFenceFD(pCtx->fd);

    dbg(DBG_DEBUG, "fd:%d ret:%d\n",pCtx->fd,ret);

    return ret;
}

/**
 * Handles cache coherency for a dmabuf.
 * @param   handle     Dpu context handle.
 * @param   buf_fd     Buffer file descriptor.
 * @param   direction  Cache sync operation
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  >=0 Success.
 */
int DpuSyncBuf(dpuCtxPtr pCtx, int buf_fd, int direction)
{
    int ret;

    ret = dpuIoctlSyncBuf(pCtx->fd, buf_fd, direction);

    dbg(DBG_DEBUG, "fd:%d ret:%d\n",pCtx->fd,ret);

    return ret;
}

/**
 * Return DPU device file descriptor.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  >=0 Success.
 */
int DpuGetDeviceFD(void)
{
    int ret;
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_lock(&lock);
#endif
    ret = fd;
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_unlock(&lock);
#endif
    return ret;
}
