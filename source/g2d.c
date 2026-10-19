/*
 * Copyright (C) 2013-2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * g2d.c
 * gpu 2d file implements all related g2d api exposed to application
 */

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <inttypes.h>
#include <limits.h>
#include <errno.h>
#if defined(LINUX) || defined(__QNX__) || defined(INTEGRITY)
#include <pthread.h>
#endif

#include "g2dExt.h"
#include "dpu_lib.h"
#include "g2d_macros.h"
#include "g2d_allocator_int.h"

#define _g2dTXT2STR(t) #t
#define g2dTXT2STR(t) _g2dTXT2STR(t)

#define IS_YUV(fmt) (\
    ((fmt) == G2D_NV12)|| \
    ((fmt) == G2D_I420)|| \
    ((fmt) == G2D_YV12)|| \
    ((fmt) == G2D_NV21)|| \
    ((fmt) == G2D_YUYV)|| \
    ((fmt) == G2D_YVYU)|| \
    ((fmt) == G2D_UYVY)|| \
    ((fmt) == G2D_VYUY)|| \
    ((fmt) == G2D_NV16)|| \
    ((fmt) == G2D_NV61)|| \
    ((fmt) == G2D_NV12_P010))

#define IS_PACKED_YUV(fmt) (\
    ((fmt) == G2D_YUYV) || \
    ((fmt) == G2D_YVYU) || \
    ((fmt) == G2D_UYVY) || \
    ((fmt) == G2D_VYUY))

#define IS_YUV_2PLANE(fmt) (\
    ((fmt) == G2D_NV12)|| \
    ((fmt) == G2D_NV21)|| \
    ((fmt) == G2D_NV16)|| \
    ((fmt) == G2D_NV61)|| \
    ((fmt) == G2D_NV12_P010))

#define IS_YUV_3PLANE(fmt) (\
    ((fmt) == G2D_I420)|| \
    ((fmt) == G2D_YV12))

#define IS_PLANAR_YUV(fmt) (IS_YUV_2PLANE(fmt) || IS_YUV_3PLANE(fmt))

#define IS_YUV_422(fmt) (\
    ((fmt) == G2D_YUYV)|| \
    ((fmt) == G2D_YVYU)|| \
    ((fmt) == G2D_UYVY)|| \
    ((fmt) == G2D_VYUY)|| \
    ((fmt) == G2D_NV16)|| \
    ((fmt) == G2D_NV61))

#define IS_YUV_420(fmt) (\
    ((fmt) == G2D_NV12)|| \
    ((fmt) == G2D_I420)|| \
    ((fmt) == G2D_YV12)|| \
    ((fmt) == G2D_NV21)|| \
    ((fmt) == G2D_NV12_P010))

#define HAS_ALPHA(fmt) (\
    ((fmt) == G2D_RGBA8888)|| \
    ((fmt) == G2D_BGRA8888)|| \
    ((fmt) == G2D_ARGB8888)|| \
    ((fmt) == G2D_ABGR8888)|| \
    ((fmt) == G2D_RGBA5551)|| \
    ((fmt) == G2D_BGRA5551)|| \
    ((fmt) == G2D_RGBA1010102))

const char * _G2D_VERSION = "\n\0$VERSION"
                        g2dTXT2STR(G2D_VERSION_MAJOR) "."
                        g2dTXT2STR(G2D_VERSION_MINOR) "."
                        g2dTXT2STR(G2D_VERSION_PATCH)
#ifdef GIT_STRING
                        ":"g2dTXT2STR(GIT_STRING)
#endif
                        "$\n";


#define g2dFALSE                0
#define g2dTRUE                 1

typedef int                     g2dBOOL;
typedef signed int              g2dINT32;
typedef unsigned int            g2dUINT32;
typedef unsigned long long      g2dUINT64;
typedef char                    g2dCHAR;

typedef size_t                  g2dSIZE_T;

typedef void *                  g2dPOINTER;

#ifdef __cplusplus
#   define g2dNULL              0
#else
#   define g2dNULL              ((void *) 0)
#endif

#if !defined(ENABLE_DUAL_BLIT_ENGINE)
    #define ENABLE_DUAL_BLIT_ENGINE 0
#endif

#if !defined(ENABLE_OPENCL_CONVERSION)
    #define ENABLE_OPENCL_CONVERSION 0
#endif

#if !defined(PLANAR_YUV_DST_SUPPORT)
    #define PLANAR_YUV_DST_SUPPORT 0
#endif

#if !defined(PACKED_YUV_SRC_DST_SUPPORT)
    #define PACKED_YUV_SRC_DST_SUPPORT 0
#endif

#if !defined(PACKED_YUV_ROT_EN)
    #define PACKED_YUV_ROT_EN 0
#endif

#if !defined(WARP_DEWARP_STRIPE_MODE_SUPPORT)
    #define WARP_DEWARP_STRIPE_MODE_SUPPORT 0
#endif

#if !defined(PLANE_DMABUF_FD_SUPPORT)
    #define PLANE_DMABUF_FD_SUPPORT 0
#endif

#if !defined(VERSION_QUERY_SUPPORT)
    #define VERSION_QUERY_SUPPORT 0
#endif

#define THRESHOLD_TO_USE_DUAL_BLIT_ENGINE    64
#define THRESHOLD_TO_SPLIT_ROTATE_SCALE      128
#define IMXDPU_0    0
#define IMXDPU_1    1

#define RTRAM_LINE_LIMIT_VPUTILE             3648
#define RTRAM_LINE_LIMIT_GPUTILE             2048

#ifndef G2D_DEFAULT_CACHE_SIZE
#define G2D_DEFAULT_CACHE_SIZE (32 * 1024 * 1024)
#endif

static int g2d_blitEx_dispatch(void *handle, struct g2d_surfaceEx *srcEx,
                               struct g2d_surfaceEx *dstEx,
                               int imxdpu_id);
static void CachePutPoolBuf(struct g2d_buf *const buf);
static struct g2d_buf * CacheGetPoolBuf(size_t const size);

#if defined(INTEGRITY)
void g2d_allocator_init(void);
void g2d_allocator_close(void);
#endif

typedef enum _g2dSTATUS
{
    g2dSTATUS_OK                    =   0,
    g2dSTATUS_TRUE                  =   1,
}g2dSTATUS;

typedef struct _g2dRECT
{
    g2dINT32                    left;
    g2dINT32                    top;
    g2dINT32                    right;
    g2dINT32                    bottom;
}g2dRECT;

struct g2dBuffersPoolBuf
{
    struct g2d_surfaceEx tmpSurf;
    struct g2d_buf *tmpBuf;
};

#if defined(ANDROID)
    #define G2D_MAX_BUFFERPOOL_CNT 6
#else
    #define G2D_MAX_BUFFERPOOL_CNT 16
#endif

struct g2dBuffersPool
{
    struct g2dBuffersPoolBuf buffer[G2D_MAX_BUFFERPOOL_CNT];
    int cnt;
};

struct g2dContext
{
    dpuCtxPtr dpu_handle;

    /* Stretch */
    g2dBOOL             stretch;

    /* Alpha blending */
    g2dBOOL             blending;

    /* Global alpha enablement */
    g2dBOOL             global_alpha_enable;

    /* Dim effect */
    g2dBOOL             blend_dim;

    /* Clipping 2D flag */
    g2dBOOL             clipping2D;

    /* YUV mode */
    enum g2d_cap_mode   yuv_mode;

    /* Clipping rectangle */
    g2dRECT             clipRect2D;
    struct g2dBuffersPool bufsPool;

#if ENABLE_DUAL_BLIT_ENGINE
    int                 num_devices;
#endif

    g2dBOOL             sync_dpu;

#if ENABLE_OPENCL_CONVERSION
    void                *ocl_context;
    g2dBOOL             sync_cl;
#endif

    /* Coordinates plane for warp/dewarp operations */
    struct g2d_warp_coordinates *coord;
    g2dBOOL             warp_dewarp;

#if PLANE_DMABUF_FD_SUPPORT
    /* fd and physical address offset */
    g2dBOOL use_dma_fd;
    int *src_plane_fd;
    int *dst_plane_fd;
    unsigned int *src_plane_offset;
    unsigned int *dst_plane_offset;
#endif

    int reserverd[8];
};

struct g2d_buf_context
{
    void *handle;
    int  cacheable;
    int  physical;
};

/**
 * This function calculate anticlockwise rotation degree from src rot and dst rot.
 * @param   src_rot src rotation degree, src_rot is for anticlockwise rotation as default.
 * @param   dst_rot dst rotation degree, dst_rot is for clockwise rotation as default.
 * @return  anticlockwise rotation degree
 */
static enum g2d_rotation get_anticlockwise_rot(enum g2d_rotation src_rot, enum g2d_rotation dst_rot)
{
    enum g2d_rotation tmpRot;

    tmpRot = src_rot;

    if(dst_rot != G2D_ROTATION_0 && src_rot == G2D_ROTATION_0)
    {
        switch(dst_rot)
        {
            case G2D_ROTATION_90:
                tmpRot = G2D_ROTATION_270;
                break;
            case G2D_ROTATION_270:
                tmpRot = G2D_ROTATION_90;
                break;
            default:
                tmpRot = dst_rot;
                break;
        }
    }

    return tmpRot;
}

/**
 * This function checks if a blit operation with rotation and scaling shall be split into two steps.
 * @param   src Pointer to the source surface
 * @param   dst Pointer to the destination surface
 * @return  g2dTRUE if the blit shall be split, g2dFALSE if not
 */
static inline g2dBOOL is_split_rotate_resize(struct g2dContext * context, struct g2d_surface *src, struct g2d_surface *dst)
{
    DPU_SURF_ROT srcRot;
    int srcWidth, srcHeight;
    int splitThreshold = THRESHOLD_TO_SPLIT_ROTATE_SCALE;

#if !ENABLE_DUAL_BLIT_ENGINE
    (void) context; /* To avoid warning when build in single DPU configuration */
#endif

    switch(src->rot)
    {
        case G2D_ROTATION_0:
        default:
            srcRot = DPU_0_DEGREE;
            break;
        case G2D_ROTATION_90:
            srcRot = DPU_270_DEGREE;
            break;
        case G2D_ROTATION_180:
            srcRot = DPU_180_DEGREE;
            break;
        case G2D_ROTATION_270:
            srcRot = DPU_90_DEGREE;
            break;
    }

    /* DPU doesn't support dst rotation */
    if(dst->rot != G2D_ROTATION_0 && src->rot == G2D_ROTATION_0)
    {
        switch(dst->rot)
        {
        case G2D_ROTATION_90:
            srcRot = DPU_90_DEGREE;
            break;
        case G2D_ROTATION_180:
            srcRot = DPU_180_DEGREE;
            break;
        case G2D_ROTATION_270:
            srcRot = DPU_270_DEGREE;
        case G2D_ROTATION_0:
        default:
            break;
        }
    }

    if((srcRot == DPU_0_DEGREE || srcRot == DPU_180_DEGREE))
    {
        return g2dFALSE;
    }

    srcWidth = src->right - src->left;
    srcHeight = src->bottom - src->top;

#if ENABLE_DUAL_BLIT_ENGINE
    splitThreshold *= context->num_devices;
#endif

    if ((srcWidth <  splitThreshold) || (srcHeight < splitThreshold))
        {
        return g2dFALSE;
        }

    if( (srcWidth != (dst->bottom - dst->top)) || (srcHeight != (dst->right - dst->left)) )
    {
            return g2dTRUE;
    }
	return g2dFALSE;
}

#if ENABLE_OPENCL_CONVERSION
static inline g2dBOOL no_scaling_rotation(struct g2d_surface *src, struct g2d_surface *dst)
{
	return ((src->left == dst->left) && (src->right == dst->right) && (src->top == dst->top) && (src->bottom == dst->bottom) &&
			(src->rot == dst->rot) && (src->rot == G2D_ROTATION_0));
}

static inline g2dBOOL use_opencl_for_2planeYUV(struct g2d_surfaceEx *srcEx, struct g2d_surfaceEx *dstEx)
{
    struct g2d_surface *src = &srcEx->base;
    struct g2d_surface *dst = &dstEx->base;

    if ( !(srcEx->tiling & G2D_AMPHION_INTERLACED) &&
        (srcEx->tiling & (G2D_AMPHION_TILED | G2D_AMPHION_TILED_10BIT)) && dstEx->tiling == G2D_LINEAR)
    {
        if (src->format == G2D_NV12 && dst->format == G2D_NV12 && no_scaling_rotation(src, dst))
        {
            /* Simple YUYV to NV12/21 with not resize and rotation will be handled by OpenCL. */
            return g2dTRUE;
        }
    }
   if (srcEx->tiling == G2D_LINEAR && dstEx->tiling == G2D_LINEAR)
   {
       if (src->format == G2D_YUYV && (dst->format == G2D_NV12 || dst->format == G2D_NV21) &&
           no_scaling_rotation(src, dst))
       {
            /* Simple YUYV to NV12/21 with not resize and rotation will be handled by OpenCL. */
            return g2dTRUE;
       }
   }
   return g2dFALSE;
}

#define USE_OPENCL_FOR_2PLANEYUV(srcExt, dstExt) use_opencl_for_2planeYUV((srcExt), (dstExt))

#else
#define USE_OPENCL_FOR_2PLANEYUV(srcExt, dstExt) (g2dFALSE)
#endif

static inline int GetTmpBufSize(int width, int height, int bpp)
{
    uint64_t size;

    if (width <= 0 || height <= 0 || bpp <= 0)
        return -1;

    size = (uint64_t)width * height * bpp;
    return size > INT_MAX ? -1 : (int)size;
}

/**
 * This function allocates a temporary surface and buffer.
 * The temporary buffer is used in some blit operation as a storage for a intermediate step (e.g. rotation of packed yuv buffers.
 * It will allocate a buffer to store the image data. The pointer to the buffer will be stored in a list of temporary buffers.
 * It will assign a structure describing the surface from the buffer pool.
 * The buffer will be released when during g2d_finish() call.
 * @param   context g2d context
 * @param   outSurf Output to store pointer to the temporary surface structure
 * @param   outBuf Output to store pointer to the temporary buffer structure
 * @param   size Input, size of the temporary buffer.
 * @return  Execution status.
 */
static inline int GetTemporarySurface(struct g2dContext * context, struct g2d_surfaceEx **outSurf, struct g2d_buf **outBuf, int size)
{
    struct g2d_buf *tmpBuf;

    if((outSurf == NULL) || (outBuf == NULL) || (size <= 0)) {
        g2d_printf("%s: invalid tmp buffer!\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    /* Keeping just a limited number of temporary buffers to avoid memory overrun in case
     * of a large number of blits with a temporary buffer is issued.
     */
    if (context->bufsPool.cnt == G2D_MAX_BUFFERPOOL_CNT) {
        /* Finish all the pending blits and release all the temporary buffers */
        g2d_finish(context);
    }

    tmpBuf = CacheGetPoolBuf(size);
    if(!tmpBuf){
        if(context->bufsPool.cnt > 0){
            g2d_finish(context);
            tmpBuf = CacheGetPoolBuf(size);
        }
        if(!tmpBuf){
            g2d_printf("Fail to allocate physical memory for tmp buffer!\n");
            return G2D_STATUS_FAIL;
        }
    }

    context->bufsPool.buffer[context->bufsPool.cnt].tmpBuf = tmpBuf;
    *outSurf = &context->bufsPool.buffer[context->bufsPool.cnt].tmpSurf;
    *outBuf = tmpBuf;
    context->bufsPool.cnt++;

    return G2D_STATUS_OK;
}

/**
 * This function will release all temporary buffers allocated.
 * @param   context g2d context
 * @return  Execution status.
 */
static inline void ReleaseTemporaryBuffs(struct g2dContext * context)
{
    int i;

    for (i = 0; i < context->bufsPool.cnt; i++) {
        CachePutPoolBuf(context->bufsPool.buffer[i].tmpBuf);
        context->bufsPool.buffer[i].tmpBuf = NULL;
    }
    context->bufsPool.cnt = 0;

}
static int checkSurfaceRect(struct g2d_surface *surface)
{
    int rectWidth, rectHeight;

    if(!surface)
    {
        g2d_printf("%s: Invalid g2d_surface parameters!\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    rectWidth = surface->right - surface->left;
    rectHeight = surface->bottom - surface->top;

    if(rectWidth <=0 || rectHeight <= 0 || rectWidth > surface->width || rectHeight > surface->height || surface->width > surface->stride)
    {
        g2d_printf("%s: Invalid src rect, left %d, top %d, right %d, bottom %d, width %d, height %d, stride %d!\n",
                        __FUNCTION__, surface->left, surface->top, surface->right, surface->bottom, surface->width, surface->height, surface->stride);
        return G2D_STATUS_FAIL;
    }

    return G2D_STATUS_OK;
}

static void updateSurfaceRect(struct g2d_surface *src, struct g2d_surface *dst, g2dRECT clipRect2D)
{
    enum g2d_rotation tmpRot;
    int sr;        /* Source rectangle resize in pixels due to clipping */
    double sx, sy; /* Scaling factor in x and y */

    tmpRot = get_anticlockwise_rot(src->rot, dst->rot);
    switch(tmpRot)
    {
    case G2D_ROTATION_0:
    default:
        sx = (double)(src->right - src->left) / (double)(dst->right - dst->left);
        sy = (double)(src->bottom - src->top) / (double)(dst->bottom - dst->top);

        sr = floor((double)(clipRect2D.left - dst->left) * sx);
        if (sr > 0)
            src->left = src->left + sr;

        sr = floor((double)(clipRect2D.top - dst->top) * sy);
        if (sr > 0)
            src->top = src->top + sr;

        sr = floor((double)(dst->right - clipRect2D.right) * sx);
        if (sr > 0)
            src->right = src->right - sr;

        sr = floor((double)(dst->bottom - clipRect2D.bottom) * sy);
        if (sr > 0)
            src->bottom = src->bottom - sr;

        break;
    case G2D_ROTATION_90:
        sx = (double)(src->right - src->left) / (double)(dst->bottom - dst->top);
        sy = (double)(src->bottom - src->top) / (double)(dst->right - dst->left);

        sr = floor((double)(clipRect2D.top - dst->top) * sx);
        if (sr > 0)
            src->right = src->right - sr;

        sr = floor((double)(clipRect2D.left - dst->left) * sy);
        if (sr > 0)
            src->top = src->top + sr;

        sr = floor((double)(dst->right - clipRect2D.right) * sx);
        if (sr > 0)
            src->bottom = src->bottom - sr;

        sr = floor((double)(dst->bottom - clipRect2D.bottom) * sy);
        if (sr > 0)
            src->left = src->left + sr;

        break;
    case G2D_ROTATION_180:
        sx = (double)(src->right - src->left) / (double)(dst->right - dst->left);
        sy = (double)(src->bottom - src->top) / (double)(dst->bottom - dst->top);

        sr = floor((double)(clipRect2D.left - dst->left) * sx);
        if (sr > 0)
            src->right = src->right - sr;

        sr = floor((double)(clipRect2D.top - dst->top) * sy);
        if (sr > 0)
            src->bottom = src->bottom - sr;

        sr = floor((double)(dst->right - clipRect2D.right) * sx);
        if (sr > 0)
            src->left = src->left + sr;

        sr = floor((double)(dst->bottom - clipRect2D.bottom) * sy);
        if (sr > 0)
            src->top = src->top + sr;

        break;
    case G2D_ROTATION_270:
        sx = (double)(src->right - src->left) / (double)(dst->bottom - dst->top);
        sy = (double)(src->bottom - src->top) / (double)(dst->right - dst->left);

        sr = floor((double)(clipRect2D.top - dst->top) * sx);
        if (sr > 0)
            src->left = src->left + sr;

        sr = floor((double)(clipRect2D.left - dst->left) * sy);
        if (sr > 0)
            src->bottom = src->bottom - sr;

        sr = floor((double)(dst->right - clipRect2D.right) * sx);
        if (sr > 0)
            src->top = src->top + sr;

        sr = floor((double)(dst->bottom - clipRect2D.bottom) * sy);
        if (sr > 0)
            src->right = src->right - sr;

        break;
    }

    if(src->width != 0 && src->height != 0)
    {
        src->right = (src->right < src->width) ? src->right : src->width;
        src->bottom = (src->bottom < src->height) ? src->bottom : src->height;
    }

    if (dst->left < clipRect2D.left)
    {
        dst->left   = clipRect2D.left;
    }
    if (dst->top < clipRect2D.top)
    {
        dst->top    = clipRect2D.top;
    }
    if (dst->right > clipRect2D.right)
    {
        dst->right  = clipRect2D.right;
    }
    if (dst->bottom > clipRect2D.bottom)
    {
        dst->bottom = clipRect2D.bottom;
    }
}

static int copySurface(struct g2d_surface *src, struct g2d_surface *dst)
{
    dst->planes[0] = src->planes[0];
    dst->planes[1] = src->planes[1];
    dst->planes[2] = src->planes[2];
    dst->left =     src->left;
    dst->top =      src->top;
    dst->right =    src->right;
    dst->bottom =   src->bottom;
    dst->width =    src->width;
    dst->height =   src->height;
    dst->stride =   src->stride;
    dst->format =   src->format;

    return G2D_STATUS_OK;
}

static DPU_SURF_FORMAT
__g2d_format_to_dpu_format(enum g2d_format format)
{
    DPU_SURF_FORMAT dpuSurfFormat = DPU_SURF_FORMAT_INVALID;

    switch(format)
    {
    case G2D_RGB565:
        dpuSurfFormat = DPU_SURF_FORMAT_RGB565LE;
        break;
    case G2D_BGR565:
        dpuSurfFormat = DPU_SURF_FORMAT_BGR565LE;
        break;
    case G2D_RGBA8888:
        dpuSurfFormat = DPU_SURF_FORMAT_RGBA8888BE;
        break;
    case G2D_BGRA8888:
        dpuSurfFormat = DPU_SURF_FORMAT_BGRA8888BE;
        break;
    case G2D_ARGB8888:
        dpuSurfFormat = DPU_SURF_FORMAT_ARGB8888BE;
        break;
    case G2D_ABGR8888:
        dpuSurfFormat = DPU_SURF_FORMAT_ABGR8888BE;
        break;
    case G2D_RGBX8888:
        dpuSurfFormat = DPU_SURF_FORMAT_RGBX8888BE;
        break;
    case G2D_BGRX8888:
        dpuSurfFormat = DPU_SURF_FORMAT_BGRX8888BE;
        break;
    case G2D_XRGB8888:
        dpuSurfFormat = DPU_SURF_FORMAT_XRGB8888BE;
        break;
    case G2D_XBGR8888:
        dpuSurfFormat = DPU_SURF_FORMAT_XBGR8888BE;
        break;
    case G2D_RGB888:
        dpuSurfFormat = DPU_SURF_FORMAT_RGB888BE;
        break;
    case G2D_BGR888:
        dpuSurfFormat = DPU_SURF_FORMAT_BGR888BE;
        break;
    case G2D_RGBA5551:
        dpuSurfFormat = DPU_SURF_FORMAT_RGBA5551BE;
        break;
    case G2D_RGBX5551:
        dpuSurfFormat = DPU_SURF_FORMAT_RGBX5551BE;
        break;
    case G2D_BGRA5551:
        dpuSurfFormat = DPU_SURF_FORMAT_BGRA5551BE;
        break;
    case G2D_BGRX5551:
        dpuSurfFormat = DPU_SURF_FORMAT_BGRX5551BE;
        break;
    case G2D_RGBA1010102:
        dpuSurfFormat = DPU_SURF_FORMAT_RGBA1010102BE;
        break;
    case G2D_GRAY8:
        dpuSurfFormat = DPU_SURF_FORMAT_GRAY8;
        break;
    case G2D_GRAY10:
        dpuSurfFormat = DPU_SURF_FORMAT_GRAY10;
        break;
    case G2D_YUYV:
        dpuSurfFormat = DPU_SURF_FORMAT_YUYV422;
        break;
    case G2D_UYVY:
        dpuSurfFormat = DPU_SURF_FORMAT_UYVY422;
        break;
    case G2D_YVYU:
#if PACKED_YUV_SRC_DST_SUPPORT
        dpuSurfFormat = DPU_SURF_FORMAT_YVYU422;
#else
        g2d_printf("ERROR: G2D_YVYU color format is not supported\n");
        dpuSurfFormat = DPU_SURF_FORMAT_INVALID;
#endif
        break;
    case G2D_VYUY:
#if PACKED_YUV_SRC_DST_SUPPORT
        dpuSurfFormat = DPU_SURF_FORMAT_VYUY422;
#else
        g2d_printf("ERROR: G2D_VYUY color format is not supported\n");
        dpuSurfFormat = DPU_SURF_FORMAT_INVALID;
#endif
        break;
    case G2D_NV12:
        dpuSurfFormat = DPU_SURF_FORMAT_NV12;
        break;
    case G2D_NV21:
        dpuSurfFormat = DPU_SURF_FORMAT_NV21;
        break;
    case G2D_I420:
        dpuSurfFormat = DPU_SURF_FORMAT_I420;
        break;
    case G2D_YV12:
        dpuSurfFormat = DPU_SURF_FORMAT_I420;
        break;
    case G2D_NV16:
        dpuSurfFormat = DPU_SURF_FORMAT_NV16;
        break;
    case G2D_NV61:
        dpuSurfFormat = DPU_SURF_FORMAT_NV61;
        break;
#if BUILD_DPU_VERSION == 2
    case G2D_NV12_P010:
        dpuSurfFormat = DPU_SURF_FORMAT_NV12_P010;
        break;
#endif
    default:
        g2d_printf("ERROR: unknown G2D color format: 0x%x\n", format);
        break;
    }

    return dpuSurfFormat;
}

#if ENABLE_OPENCL_CONVERSION
int g2d_init_opencl(void **context);
int g2d_sync_opencl(void *context);
int g2d_close_opencl(void *context);
int g2d_opencl_conversion(void *context, struct g2d_surfaceEx *srcEx, struct g2d_surfaceEx *dstEx);
#endif

int g2d_open(void **handle)
{
    struct g2dContext * context = NULL;
    int ret = G2D_STATUS_OK;

    if(!handle)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }
    *handle = (void *)0x0;

    context = (struct g2dContext *)calloc(1, sizeof(struct g2dContext));
    if(context == NULL)
    {
        g2d_printf("%s: Init Dpu context fail !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

#if defined (INTEGRITY)
    g2d_allocator_init();
#endif

    ret = DpuInit(&(context->dpu_handle));
    if(ret != G2D_STATUS_OK)
    {
        g2d_printf("%s: Init Dpu Handle fail !\n", __FUNCTION__);
        free(context);
        return G2D_STATUS_FAIL;
    }

#if ENABLE_DUAL_BLIT_ENGINE
    context->num_devices = DpuGetDeviceNum(context->dpu_handle);
    if (context->num_devices == 0) {
        g2d_printf("%s: Invalid number of dpu devices received !\n", __FUNCTION__);
        free(context);
        return G2D_STATUS_FAIL;
    }
#endif

#if VERSION_QUERY_SUPPORT
    context->dpu_handle->dpu_version = DpuGetDeviceVersion(context->dpu_handle);
    if (context->dpu_handle->dpu_version <= 0) {
        g2d_printf("%s: Invalid version of dpu devices received !\n", __FUNCTION__);
        free(context);
        return G2D_STATUS_FAIL;
    }
#elif defined(__QNX__) && BUILD_DPU_VERSION == 2
    context->dpu_handle->dpu_version = DPU_VERSION;
#endif

    context->yuv_mode = G2D_YUV_BT_601FR;

    *handle = (void *)context;

    context->sync_dpu = 0;

#if ENABLE_OPENCL_CONVERSION
    if (isOCLEnabled()) {
        context->sync_cl = 0;
        g2d_init_opencl(&context->ocl_context);
    }
#endif

    return G2D_STATUS_OK;
}

int g2d_close(void *handle)
{
    struct g2dContext * context = g2dNULL;
    int ret = G2D_STATUS_OK;
    context = (struct g2dContext *)handle;

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    ret = DpuUninit(context->dpu_handle);
    if(ret != G2D_STATUS_OK)
    {
        g2d_printf("%s: Uninit Dpu Handle fail !\n", __FUNCTION__);
    }

#if ENABLE_OPENCL_CONVERSION
    if (isOCLEnabled()) {
        g2d_close_opencl(context->ocl_context);
    }
#endif

#if defined(INTEGRITY)
    g2d_allocator_close();
#endif

    free(context);

    if(ret != G2D_STATUS_OK)
    {
        return G2D_STATUS_FAIL;
    }

    return G2D_STATUS_OK;
}

int g2d_query_hardware(void *handle, enum g2d_hardware_type type, int *available)
{
    if(!handle)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if(!available)
        return G2D_STATUS_FAIL;

#if BUILD_DPU_VERSION == 1
    if(G2D_HARDWARE_DPU_V1 == type) {
#elif BUILD_DPU_VERSION == 2
    if(G2D_HARDWARE_DPU_V2 == type) {
#endif
        *available = 1;
    } else {
        *available = 0;
    }

    return G2D_STATUS_OK;
}

int g2d_make_current(void *handle, enum g2d_hardware_type type)
{
    if(!handle)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

#if BUILD_DPU_VERSION == 1
    if(G2D_HARDWARE_DPU_V1 != type) {
#elif BUILD_DPU_VERSION == 2
    if(G2D_HARDWARE_DPU_V2 != type) {
#endif
        g2d_printf("%s: unsupported hardware type %d\n", __FUNCTION__, type);
        return G2D_STATUS_FAIL;
    }

    return G2D_STATUS_OK;
}

int g2d_clear(void *handle, struct g2d_surface *area)
{
    struct g2dContext * context = (struct g2dContext *)handle;
    dpuCtxPtr dpuHandle = NULL;
    DPU_SURF_FORMAT dpuSurfFormat;
    int clrColor;
    int ret;
#if ENABLE_DUAL_BLIT_ENGINE
    int tmpSrcBottom;
#endif

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    ret = checkSurfaceRect(area);
    if(ret != G2D_STATUS_OK)
    {
        g2d_printf("%s: Invalid surface !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    //ABGR to RGBA
    clrColor = area->clrcolor;
    clrColor = ((clrColor >> 24) & 0xff) |
                 ((clrColor >> 8) & 0xff00) |
                 ((clrColor << 8) & 0xff0000) |
                 ((clrColor & 0xff) << 24);

    dpuSurfFormat = __g2d_format_to_dpu_format(area->format);
    if (dpuSurfFormat == DPU_SURF_FORMAT_INVALID) {
        return G2D_STATUS_FAIL;
    }

    context->sync_dpu = 1;

    //Call Dpu
    dpuHandle = context->dpu_handle;
#if ENABLE_DUAL_BLIT_ENGINE
    /* Workaround, Don't split task if it's too small */
    if( context->num_devices == 1
        || (area->right - area->left) < THRESHOLD_TO_USE_DUAL_BLIT_ENGINE
        || (area->bottom - area->top) < THRESHOLD_TO_USE_DUAL_BLIT_ENGINE)

    {
        DpuSetDst(dpuHandle,
                 area->stride,       /* Width of the destination surface */
                 area->height,
                 DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
                 area->planes[0],
                 dpuSurfFormat,
                 DPU_0_DEGREE
                 );
        DpuSetDstRec(dpuHandle, area->left, area->top, area->right, area->bottom);
        DpuClearColor(dpuHandle, clrColor);

        DpuDispatch(dpuHandle, IMXDPU_0);
        DpuFlush(dpuHandle);
        return G2D_STATUS_OK;
    }

    tmpSrcBottom = area->top + (area->bottom - area->top)/2;

    DpuSetDst(dpuHandle,
             area->stride,       /* Width of the destination surface */
             area->height,
             DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
             area->planes[0],
             dpuSurfFormat,
             DPU_0_DEGREE);
    DpuSetDstRec(dpuHandle, area->left, area->top, area->right, tmpSrcBottom);
    DpuClearColor(dpuHandle, clrColor);

    DpuDispatch(dpuHandle, IMXDPU_1);
    DpuFlush(dpuHandle);

    DpuSetDst(dpuHandle,
             area->stride,       /* Width of the destination surface */
             area->height,
             DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
             area->planes[0],
             dpuSurfFormat,
             DPU_0_DEGREE);
    DpuSetDstRec(dpuHandle, area->left, tmpSrcBottom, area->right, area->bottom);
    DpuClearColor(dpuHandle, clrColor);
    DpuDispatch(dpuHandle, IMXDPU_0);
    DpuFlush(dpuHandle);

#else
    DpuSetDst(dpuHandle,
             area->stride,       /* Width of the destination surface */
             area->height,
             DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
             area->planes[0],
             dpuSurfFormat,
             DPU_0_DEGREE);
    DpuSetDstRec(dpuHandle, area->left, area->top, area->right, area->bottom);
    DpuClearColor(dpuHandle, clrColor);

    DpuDispatch(dpuHandle, IMXDPU_0);
	DpuFlush(dpuHandle);
#endif

    return G2D_STATUS_OK;
}

int g2d_query_feature(void *handle, enum g2d_feature feature, int *available)
{
    struct g2dContext * context = (struct g2dContext *)handle;

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if(!available) {
        return G2D_STATUS_FAIL;
    }

    switch(feature)
    {
    case G2D_SCALING:
    case G2D_SRC_YUV:
        *available = 1;
        break;
    case G2D_ROTATION:
    case G2D_DST_YUV:
        *available = 1;
        break;
    case G2D_MULTI_SOURCE_BLT:
        *available = 0;
        break;
    case G2D_FAST_CLEAR:
        *available = 0;
        break;
    case G2D_WARP_DEWARP:
        *available = DpuGetDeviceNum(context->dpu_handle) > 0 ? 1 : 0;
        break;
    default:
        *available = 0;
        break;
    }

    return G2D_STATUS_OK;
}

int g2d_query_cap(void *handle, enum g2d_cap_mode cap, int *enable)
{
    struct g2dContext * context = (struct g2dContext *)handle;

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if(!enable) {
        return G2D_STATUS_OK;
    }

    *enable = g2dFALSE; /* Set the enable flag to g2dFALSE by default to cover unsupported capabilities */

    switch(cap)
    {
    case G2D_BLEND:
        *enable = (int)(context->blending == g2dTRUE);
        break;
    case G2D_GLOBAL_ALPHA:
        *enable = (int)(context->global_alpha_enable == g2dTRUE);
        break;
    case G2D_BLEND_DIM:
        *enable = (int)(context->blend_dim == g2dTRUE);
        break;
    case G2D_YUV_BT_601:
    case G2D_YUV_BT_601FR:
    case G2D_YUV_BT_709:
        *enable = (int)(context->yuv_mode == cap);
        break;
    case G2D_YUV_BT_709FR:
        return G2D_STATUS_NOT_SUPPORTED;
    case G2D_WARPING:
        *enable = (int)(context->warp_dewarp == g2dTRUE);
        break;
    default:
        break;
    }

    return G2D_STATUS_OK;
}

int g2d_enable(void *handle, enum g2d_cap_mode cap)
{
    struct g2dContext * context = (struct g2dContext *)handle;

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    switch(cap)
    {
    case G2D_BLEND:
        context->blending = g2dTRUE;
        break;
    case G2D_GLOBAL_ALPHA:
        context->global_alpha_enable = g2dTRUE;
        break;
    case G2D_BLEND_DIM:
        context->blend_dim = g2dTRUE;
        context->blending = g2dTRUE;
        break;
    case G2D_YUV_BT_601:
    case G2D_YUV_BT_601FR:
    case G2D_YUV_BT_709:
        context->yuv_mode = cap;
        break;
    case G2D_YUV_BT_709FR:
        return G2D_STATUS_NOT_SUPPORTED;
    case G2D_WARPING:
        context->warp_dewarp = g2dTRUE;
        break;
    default:
        break;
    }

    return G2D_STATUS_OK;
}

int g2d_disable(void *handle, enum g2d_cap_mode cap)
{
    struct g2dContext * context = (struct g2dContext *)handle;

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    switch(cap)
    {
    case G2D_BLEND:
        context->blending = g2dFALSE;
        break;
    case G2D_GLOBAL_ALPHA:
        context->global_alpha_enable = g2dFALSE;
        break;
    case G2D_BLEND_DIM:
        context->blend_dim = g2dFALSE;
        context->blending = g2dFALSE;
        break;
    case G2D_WARPING:
        context->warp_dewarp = g2dFALSE;
        break;
    default:
        break;
    }

    return G2D_STATUS_OK;
}

int g2d_set_clipping(void *handle, int left, int top, int right, int bottom)
{
    struct g2dContext * context = g2dNULL;

    context = (struct g2dContext *)handle;
    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    context->clipRect2D.left = left;
    context->clipRect2D.top = top;
    context->clipRect2D.right = right;
    context->clipRect2D.bottom = bottom;

    context->clipping2D = g2dTRUE;

    return G2D_STATUS_OK;
}


int g2d_set_csc_matrix(void *handle, const unsigned *matrix)
{
    struct g2dContext * context = (struct g2dContext*)handle;
    return DpuSetMatrixElements(context->dpu_handle, matrix);
}

int g2d_two_blit(void *handle, struct g2d_surface *src, struct g2d_surface *secSrc, struct g2d_surface *dst)
{
    struct g2dContext * context = g2dNULL;
    void *dpuHandle = NULL;
    DPU_SURF_FORMAT dpuSrcSurfFormat, dpuSecSrcSurfFormat, dpuDstSurfFormat;
    DPU_SURF_ROT srcRot, secSrcRot;
    DPU_BF srcColorBF, secSrcColorBF, srcAlphaBF, secSrcAlphaBF;
    DPU_BM colorBM, alphaBM;
    int clrColor;

    context = (struct g2dContext *)handle;
    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if( checkSurfaceRect(src) != G2D_STATUS_OK || checkSurfaceRect(secSrc) != G2D_STATUS_OK || checkSurfaceRect(dst) != G2D_STATUS_OK )
    {
        g2d_printf("%s: Invalid surface !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if(src->planes[0] == 0)
    {
        g2d_printf("%s: Invalid src planes[0] address=0x%" PRIx64 " !", __FUNCTION__, (uint64_t) src->planes[0]);
        return G2D_STATUS_FAIL;
    }
    if(secSrc->planes[0] == 0)
    {
        g2d_printf("%s: Invalid secSrc planes[0] address=0x%" PRIx64 " !", __FUNCTION__, (uint64_t) secSrc->planes[0]);
        return G2D_STATUS_FAIL;
    }

    if(dst->planes[0] == 0)
    {
        g2d_printf("%s: Invalid dst planes[0] address=0x%" PRIx64 " !", __FUNCTION__, (uint64_t) dst->planes[0]);
        return G2D_STATUS_FAIL;
    }

    srcRot = DPU_0_DEGREE;
    secSrcRot = DPU_0_DEGREE;

    dpuSrcSurfFormat = DPU_SURF_FORMAT_ABGR8888LE;
    dpuSecSrcSurfFormat = DPU_SURF_FORMAT_ABGR8888LE;
    dpuDstSurfFormat = DPU_SURF_FORMAT_ABGR8888LE;


    //Call Dpu
    dpuHandle = context->dpu_handle;

    //blit blend
    if(context->blending)
    {
        switch(src->blendfunc & 0xf)
        {
        case G2D_ZERO:
        default:
            srcAlphaBF = srcColorBF = DPU_BF_GL_ZERO;
            break;
        case G2D_ONE:
            srcAlphaBF = srcColorBF = DPU_BF_GL_ONE;
            break;
        case G2D_ONE_MINUS_SRC_ALPHA:
            srcColorBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            srcAlphaBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            break;
        case G2D_ONE_MINUS_DST_ALPHA:
            srcColorBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            srcAlphaBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            break;
        case G2D_DST_ALPHA:
            srcColorBF = DPU_BF_GL_DST_ALPHA;
            srcAlphaBF = DPU_BF_GL_DST_ALPHA;
            break;
        }

        switch(secSrc->blendfunc & 0xf)
        {
        case G2D_ZERO:
        default:
            secSrcColorBF = secSrcAlphaBF = DPU_BF_GL_ZERO;
            break;
        case G2D_ONE:
            secSrcColorBF = secSrcAlphaBF = DPU_BF_GL_ONE;
            break;
        case G2D_ONE_MINUS_SRC_ALPHA:
            secSrcColorBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            secSrcAlphaBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            break;
        case G2D_ONE_MINUS_DST_ALPHA:
            secSrcColorBF = secSrcAlphaBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            break;
        case G2D_SRC_ALPHA:
            secSrcColorBF = secSrcAlphaBF = DPU_BF_GL_SRC_ALPHA;
            break;
        }

        colorBM = DPU_BM_GL_FUNC_ADD;
        alphaBM = DPU_BM_GL_FUNC_ADD;

        g2d_printf("srcColorBF = 0x%x, secSrcColorBF = 0x%x, srcAlphaBF = 0x%x, secSrcAlphaBF = 0x%x\n", srcColorBF, secSrcColorBF, srcAlphaBF, secSrcAlphaBF);

        DpuEnableAlphaBlend(dpuHandle, srcColorBF, secSrcColorBF, srcAlphaBF, secSrcAlphaBF, colorBM, alphaBM, 0x80);

        //premultiplied alpha
        if(src->blendfunc & 0xf0)
        {
            g2d_printf("Dpu Enable Src premultiplied alpha\n");
            DpuEnableSourcePremul(dpuHandle, 0, DPU_PREMUL_SRC_ALPHA);
        }
        if(secSrc->blendfunc & 0xf0)
        {
            g2d_printf("Dpu Enable secSrc premultiplied alpha\n");
            DpuEnableSecPremul(dpuHandle, 0, DPU_PREMUL_SRC_ALPHA);
        }
    }

    DpuEnableMultiblit(dpuHandle);

    DpuSetSource(dpuHandle,
                G2D_LINEAR,
                src->stride,        /* Width of the source surface */
                src->height,
                DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
                src->planes[0],
                dpuSrcSurfFormat,
                srcRot);
    DpuSetSourceRec(dpuHandle, src->left, src->top, src->right, src->bottom);

    DpuSetSecSource(dpuHandle,
                   secSrc->stride,   /* Width of the source surface */
                   secSrc->height,
                   DPU_AUTO_STRIDE,  /* Stride will be calculated by driver */
                   secSrc->planes[0],
                   dpuSecSrcSurfFormat,
                   secSrcRot);
    DpuSetSecSourceRec(dpuHandle, secSrc->left, secSrc->top, secSrc->right, secSrc->bottom);

    DpuSetDst(dpuHandle,
             dst->stride,            /* Width of the destination surface */
             dst->height,
             DPU_AUTO_STRIDE,        /* Stride will be calculated by driver */
             dst->planes[0],
             dpuDstSurfFormat,
             DPU_0_DEGREE);
    DpuSetDstRec(dpuHandle, dst->left, dst->top, dst->right, dst->bottom);

    if(context->blend_dim == g2dTRUE)
    {
        g2d_printf("Dpu Enable Blend Dim\n");

        //ABGR to RGBA
        clrColor = src->clrcolor;
        clrColor = ((clrColor >> 24) & 0xff) |
                    ((clrColor >> 8) & 0xff00) |
                    ((clrColor << 8) & 0xff0000) |
                    ((clrColor & 0xff) << 24);

        DpuEnableSourceConstColor(dpuHandle, clrColor);
    }

    DpuBlit(dpuHandle);
    DpuFlush(dpuHandle);


    if(context->blending)
    {
        DpuDisableAlphaBlend(dpuHandle);

        if(context->blend_dim)
        {
            DpuDisableSourceConstColor(dpuHandle);
        }
        if(src->blendfunc & 0xf0)
        {
            DpuDisableSourcePremul(dpuHandle);
        }
        if(dst->blendfunc & 0xf0)
        {
            DpuDisableSecPremul(dpuHandle);
        }
    }

    return G2D_STATUS_OK;
}

static int g2d_blitEx_internal(void *handle,
                               struct g2d_surfaceEx *srcEx,
                               struct g2d_surfaceEx *dstEx)
{
    struct g2dContext * context = g2dNULL;
#if ENABLE_DUAL_BLIT_ENGINE
    int tmpSrcLeft, tmpSrcTop, tmpSrcRight, tmpSrcBottom;
    int tmpDstLeft, tmpDstTop, tmpDstRight, tmpDstBottom;
#endif
    enum g2d_rotation tmpRot;

    g2dRECT srcRect = {0,0,0,0}, dstRect = {0,0,0,0};
    int ret;

    struct g2d_surface *src = (struct g2d_surface *)srcEx;
    struct g2d_surface *dst = (struct g2d_surface *)dstEx;

    context = (struct g2dContext *)handle;
    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if(checkSurfaceRect(dst) != G2D_STATUS_OK)
    {
        g2d_printf("%s: Invalid surface !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if(!context->blend_dim)
    {
        if(checkSurfaceRect(src) != G2D_STATUS_OK)
        {
            g2d_printf("%s: Invalid surface !\n", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }

        if(src->planes[0] == 0)
        {
            g2d_printf("%s: Invalid src planes[0] address=0x%" PRIx64 " !\n", __FUNCTION__, (uint64_t)src->planes[0]);
            return G2D_STATUS_FAIL;
        }
    }

    if(dst->planes[0] == 0)
    {
        if (!IS_YUV_3PLANE(dst->format) && !IS_YUV_2PLANE(dst->format))
        {
            g2d_printf("%s: Invalid dst planes[0] address=0x%" PRIx64 " !\n", __FUNCTION__, (uint64_t)dst->planes[0]);
            return G2D_STATUS_FAIL;
        }
    }

    if ((srcEx->tiling & G2D_AMPHION_TILED) && (src->format != G2D_NV12))
    {
        g2d_printf("%s: amphion tile is wrong with format=%d !\n", __FUNCTION__, src->format);
        return G2D_STATUS_FAIL;
    }

    if (context->warp_dewarp && context->coord)
    {
        /* imx8qxp/8qm dpu only supports RGB src dewarping.
         * imx95 dpu supports RGB/PACKED YUV422 src dewarping.
         */
#if PACKED_YUV_ROT_EN
        if (IS_PLANAR_YUV(src->format))
#else
        if (IS_YUV(src->format))
#endif
        {
            g2d_printf("%s: unsupported src format for warp_dewarp !\n", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
        /* warp src should have the same size with warp map */
        if ((src->right - src->left) != context->coord->width || (src->bottom - src->top) != context->coord->height)
        {
            g2d_printf("%s: warp_dewarp coordinates size:%d*%d donesn't match src size:%d*%d !\n", __FUNCTION__,
                context->coord->width, context->coord->height, src->right - src->left, src->bottom - src->top);
            return G2D_STATUS_FAIL;
        }
        /* G2D_WARP_MAP_DPNT requires arb_start_x and arb_start_y as start values */
        if (context->coord->format == G2D_WARP_MAP_DPNT
            && context->coord->arb_start_x == 0 && context->coord->arb_start_y == 0) {
            g2d_printf("%s: missing start values for warp G2D_WARP_MAP_DPNT map format !\n", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
        /* G2D_WARP_MAP_DDPNT requires arb_start_x, arb_start_y, arb_delta_xx, arb_delta_xy,
           arb_delta_yx, arb_delta_yy as start values */
        if (context->coord->format == G2D_WARP_MAP_DDPNT
            && context->coord->arb_start_x == 0 && context->coord->arb_start_y == 0
            && context->coord->arb_delta_xx == 0 && context->coord->arb_delta_xy == 0
            && context->coord->arb_delta_yx == 0 && context->coord->arb_delta_yy == 0) {
            g2d_printf("%s: missing start values for warp G2D_WARP_MAP_DDPNT map format !\n", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
    }

#if ENABLE_OPENCL_CONVERSION
    if (isOCLEnabled()) {
        if((srcEx->tiling & G2D_AMPHION_TILED_10BIT) || USE_OPENCL_FOR_2PLANEYUV(srcEx, dstEx))
        {
           if (context->sync_dpu)
           {
               g2d_finish(handle);
           }

           context->sync_cl = 1;
           return g2d_opencl_conversion(context->ocl_context, srcEx, dstEx);
        }

        if (context->sync_cl)
        {
            g2d_finish(handle);
        }
    }
#endif

    context->sync_dpu = 1;

    /* Workaround for even-alignment of YUV src */
    if (IS_YUV_422(src->format) || IS_YUV_420(src->format)) {
        if (src->left % 2 != 0) {
            src->left++;
        }
        if (src->right % 2 != 0) {
            src->right--;
        }
    }
    if (IS_YUV_420(src->format)) {
        if (src->top % 2 != 0) {
            src->top++;
        }
        if (src->bottom % 2 != 0) {
            src->bottom--;
        }
    }

#if ENABLE_OPENCL_CONVERSION
    if (src->format == G2D_NV12 && dst->format == G2D_NV12 &&
        (srcEx->tiling == (G2D_AMPHION_TILED | G2D_AMPHION_INTERLACED)) &&
        dstEx->tiling == G2D_LINEAR)
    {
        /** Since OpenCL can't do deinterlace and DPU 2D can't support NV12 output,
          * we need do two step blit for such case:
          * NV12 TILE (interlace) -> YUYV linear (CSC + deinterlace by DPU2D)
          * -> NV12 linear (CSC by OpenCL)
          */
        struct g2d_surfaceEx *tmpSurf = NULL;
        struct g2d_buf *tmpBuf = NULL;

        if (GetTemporarySurface(context, &tmpSurf, &tmpBuf, GetTmpBufSize(src->width, src->height, 4)) != G2D_STATUS_OK) {
            /* The error message is already issued in the GetTemporarySurface() call */
            return G2D_STATUS_FAIL;
        }

        tmpSurf->base.planes[0] = tmpBuf->buf_paddr;
        tmpSurf->base.left = dst->left;
        tmpSurf->base.top = dst->top;
        tmpSurf->base.right = dst->right;
        tmpSurf->base.bottom = dst->bottom;
        tmpSurf->base.width = dst->width;
        tmpSurf->base.height = dst->height;
        tmpSurf->base.stride = dst->stride;
        tmpSurf->tiling = G2D_LINEAR;
        tmpSurf->base.format = G2D_YUYV;

        /* First step, do NV12 TILE (interlace) -> YUYV linear.*/
        ret = g2d_blitEx_internal(handle, srcEx, tmpSurf);
        if(ret != G2D_STATUS_OK)
        {
            return ret;
        }

        /* Second step, do YUYV linear -> NV12 linear.*/
        ret = g2d_blitEx_internal(handle, tmpSurf, dstEx);
        return ret;
    }
#endif

    /* The offset of Amphion tiles is not working correctly.
     * Need to ensure the following requirements for source rectangle coordinates:
     *    - left side value is multiple of 8
     *    - top side is multiple of 16
     * Not fulfilling these restrictions will lead to PRG getting stuck
     * As a workaround, source rectangle will be modified to nearest suitable value.
     * TODO: Remove this limitation after crop using PRG is fixed.
     */
    if (srcEx->tiling & G2D_AMPHION_TILED) {
        if (src->left & 0x7) {
            int offset_x = 8 - (src->left & 0x7);

            /* The left side is not aligned to multiple of 8.
             * Need to update the left side of the destination rectangle to keep scale */
            dst->left = dst->left + (offset_x * (dst->right - dst->left) / (src->right - src->left));
            src->left += offset_x;
#ifdef __QNXNTO__
            g2d_printf("WARNING: The left side of the source buffer rectangle is not aligned to 8 pixels.");
#endif
        }

        if (src->top & 0xf) {
            int offset_y = 16 - (src->top & 0xf);

            /* The top side is not aligned to multiple of 16.
             * Need to update the top side of the destination rectangle to keep scale */
            dst->top = dst->top + (offset_y * (dst->bottom - dst->top) / (src->bottom - src->top));
            src->top += offset_y;
#ifdef __QNXNTO__
            g2d_printf("WARNING: The top side of the source rectangle is not aligned to 16 pixels.");
#endif
        }

        /* Early exit if no dirty region in the active area */
        if ((src->left >= src->right) || (src->top >= src->bottom)) {
            ret = G2D_STATUS_OK;
            goto done;
        }
    }

    /* For planar formats, the right side and optionally bottom side must be even.
     * The coordinates are aligned to even number in dpu_lib.
     * Early exit if it would lead to empty rectangle.
     */
    switch(src->format) {
    case G2D_NV12:
    case G2D_NV21:
    case G2D_I420:
    case G2D_YV12:
    case G2D_NV12_P010:
        /* YUV420 formats */
        if(EVEN_ALIGN(src->bottom) == src->top) {
            ret = G2D_STATUS_OK;
            goto done;
        }
        if (EVEN_ALIGN(src->right) == src->left) {
            ret = G2D_STATUS_OK;
            goto done;
        }
        break;
    case G2D_NV16:
    case G2D_NV61:
        /* YUV422 */
        if (EVEN_ALIGN(src->right) == src->left) {
            ret = G2D_STATUS_OK;
            goto done;
        }
        break;
    default:
        break;
    }

#if !PLANAR_YUV_DST_SUPPORT
    /* Check if we are doing the three plane YUV format */
    if (IS_YUV_3PLANE(dst->format) &&
        /* Check if this is the first time before issuing three separate blits. Subsequent passes will have only one valid plane. */
        (dst->planes[0] != 0 && dst->planes[1] != 0 && dst->planes[2] != 0))
    {
        struct g2d_surfaceEx tmpSurf;

        /* The DPU store unit supports only one plane, so in case of the multi-plane destination,
         * we need to do multiple blits. */
        tmpSurf = *dstEx;
        /* First step, do the Y plane */
        tmpSurf.base.planes[1] = 0;
        tmpSurf.base.planes[2] = 0;

        ret = g2d_blitEx_internal(handle, srcEx, &tmpSurf);
        if(ret != G2D_STATUS_OK)
        {
            return ret;
        }
        /* Second step, do the first chroma plane. Need to set scaling. */
        tmpSurf.base.planes[0] = 0;
        tmpSurf.base.planes[1] = dstEx->base.planes[1];
        tmpSurf.base.planes[2] = 0;
        tmpSurf.base.left >>= 1;
        tmpSurf.base.right >>= 1;
        tmpSurf.base.top >>= 1;
        tmpSurf.base.bottom >>= 1;
        tmpSurf.base.stride >>= 1;
        tmpSurf.base.width = tmpSurf.base.right - tmpSurf.base.left;
        tmpSurf.base.height = tmpSurf.base.bottom - tmpSurf.base.top;


        ret = g2d_blitEx_internal(handle, srcEx, &tmpSurf);
        if(ret != G2D_STATUS_OK)
        {
            return ret;
        }

        /* Third step, do the second chroma plane. Scaling already set. */
        tmpSurf.base.planes[0] = 0;
        tmpSurf.base.planes[1] = 0;
        tmpSurf.base.planes[2] = dstEx->base.planes[2];

        ret = g2d_blitEx_internal(handle, srcEx, &tmpSurf);
        return ret;
    }

    /* Check if we are doing the two plane YUV format */
    if (IS_YUV_2PLANE(dst->format) && !USE_OPENCL_FOR_2PLANEYUV(srcEx, dstEx) &&
        /* Check if this is the first time before issuing two separate blits. Subsequent passes will have only one valid plane. */
        (dst->planes[0] != 0 && dst->planes[1] != 0))
    {
        struct g2d_surfaceEx tmpSurf;

        /* The DPU store unit supports only one plane, so in case of the multi-plane destination,
         * we need to do multiple blits. */
        tmpSurf = *dstEx;
        /* First step, do the Y plane */
        tmpSurf.base.planes[1] = 0;

        ret = g2d_blitEx_internal(handle, srcEx, &tmpSurf);
        if(ret != G2D_STATUS_OK)
        {
            return ret;
        }
        /* Second step, do the combined chroma plane. Need to set scaling. */
        tmpSurf.base.planes[0] = 0;
        tmpSurf.base.planes[1] = dstEx->base.planes[1];
        tmpSurf.base.planes[2] = 0;
        tmpSurf.base.left >>= 1;
        tmpSurf.base.right >>= 1;
        tmpSurf.base.stride >>= 1;
        if ((dst->format == G2D_NV12) || (dst->format == G2D_NV21)) {
            /* For 420 formats, the height also needs to be scaled */
            tmpSurf.base.top >>= 1;
            tmpSurf.base.bottom >>= 1;
        }
        tmpSurf.base.width = tmpSurf.base.right - tmpSurf.base.left;
        tmpSurf.base.height = tmpSurf.base.bottom - tmpSurf.base.top;

        ret = g2d_blitEx_internal(handle, srcEx, &tmpSurf);
        return ret;
    }
#endif

    /* MA-25355: linear src needing both a src flip and a dst rotation.
     * split_both_rot applies the src flip into the temporary buffer, then the
     * dst rotation from the temporary buffer to the destination.
     * Guard is restricted to a src flip (FLIP_H/FLIP_V) plus a non-zero dst
     * rotation: a flip preserves dimensions, so pass-1 output matches the temp
     * buffer geometry, and pass-2 becomes a rotate (plus optional scale) that
     * cannot re-enter this path (temp src rot is 0, not a flip). */
    g2dBOOL split_both_rot = (srcEx->tiling == G2D_LINEAR)
                             && ((src->rot == G2D_FLIP_H) || (src->rot == G2D_FLIP_V))
                             && (dst->rot != G2D_ROTATION_0);

    if(((srcEx->tiling & G2D_AMPHION_TILED) && (context->blending || context->global_alpha_enable))
       /* TODO remove below line when enable DPR rotation feature later */
       || ((srcEx->tiling != G2D_LINEAR) && (src->rot != G2D_ROTATION_0 || dst->rot != G2D_ROTATION_0))
       || split_both_rot
      )
    {
        struct g2d_surfaceEx *tmpSurf;
        struct g2d_buf *tmpBuf;
        int tmp_buffer_width = src->right - src->left;
        int tmp_buffer_height = src->bottom - src->top;
        int blending = context->blending;
        int global_alpha_enable = context->global_alpha_enable;
        enum g2d_rotation rot = srcEx->base.rot;
        g2dBOOL clipping2D = context->clipping2D;

        if (GetTemporarySurface(context, &tmpSurf, &tmpBuf, GetTmpBufSize(tmp_buffer_width, tmp_buffer_height, 4)) != G2D_STATUS_OK) {
            /* The error message is already issued in the GetTemporarySurface() call */
            return G2D_STATUS_FAIL;
        }

        tmpSurf->base.planes[0] = tmpBuf->buf_paddr;
        tmpSurf->base.left = 0;
        tmpSurf->base.top = 0;
        tmpSurf->base.right = tmp_buffer_width;
        tmpSurf->base.bottom = tmp_buffer_height;
        tmpSurf->base.width = tmp_buffer_width;
        tmpSurf->base.height = tmp_buffer_height;
        tmpSurf->base.stride = tmp_buffer_width;
        tmpSurf->base.rot = G2D_ROTATION_0;
        tmpSurf->tiling = G2D_LINEAR;
        tmpSurf->base.format = src->format;

        if (srcEx->tiling & G2D_AMPHION_TILED) {
            /* G2D_AMPHION_TILED implies NV12, no alpha channel needed */
            tmpSurf->base.format = G2D_RGBX8888;
        }
        else if (split_both_rot) {
            /* RGBA temp is single-plane; a YUV src gets converted to RGB during this blit. */
            tmpSurf->base.planes[1] = 0;
            tmpSurf->base.planes[2] = 0;
            tmpSurf->base.format = G2D_RGBA8888;
        }

        /* For the non-split_both_rot path: force no rotation for the first blit into
         * temporary buffer; rotation is performed in the second blit.
         * For split_both_rot: keep src->rot (the flip) so pass 1 applies it. */
        if (!split_both_rot) {
            srcEx->base.rot = G2D_ROTATION_0;
        }

        context->clipping2D = g2dFALSE;

        g2d_disable(handle,G2D_BLEND);
        g2d_disable(handle,G2D_GLOBAL_ALPHA);
        ret = g2d_blitEx_internal(handle,srcEx,tmpSurf);

        if(ret != G2D_STATUS_OK)
        {
            return ret;
        }

        /* split_both_rot: pass 2 reads dst rotation from dstEx->base.rot directly;
         * non-split path: carry the saved src rotation into the tmp->dst blit. */
        tmpSurf->base.rot = split_both_rot ? G2D_ROTATION_0 : rot;
        tmpSurf->base.blendfunc = src->blendfunc;
        tmpSurf->base.global_alpha = src->global_alpha;
        if(blending) {
            g2d_enable(handle,G2D_BLEND);
        }
        if(global_alpha_enable) {
            g2d_enable(handle,G2D_GLOBAL_ALPHA);
        }
        /* Restore clipping2D in the context after calling g2d_blitEx */
        context->clipping2D = clipping2D;

        ret = g2d_blitEx_internal(handle,tmpSurf,dstEx);

        /* Restore src rotation after calling g2d_blitEx */
        srcEx->base.rot = rot;

        return ret;
    }

    /* Workaround for slow rotation and scale blit. Will perform rotation into a temporary buffer and a second blit will perform the scaling.
     * Limited to just RGB formats and blits of images over certain size. */
    if(!IS_YUV(src->format) && (srcEx->tiling == G2D_LINEAR) && is_split_rotate_resize(context, &srcEx->base, &dstEx->base))
    {
        struct g2d_surfaceEx *tmpSurf;
        struct g2d_buf *tmpBuf;
        int upscale = (dst->right - dst->left) * (dst->bottom - dst->top) > (src->right - src->left) * (src->bottom - src->top);
        int tmp_buffer_width = upscale ? (src->bottom - src->top) : (dst->bottom - dst->top);
        int tmp_buffer_height = upscale ? (src->right - src->left) : (dst->right - dst->left);
        int blending = context->blending;
        int global_alpha_enable = context->global_alpha_enable;
        int bpp;   /* Bytes per pixel */
        g2dBOOL clipping2D = context->clipping2D;
#if PLANE_DMABUF_FD_SUPPORT
        int use_dma_fd = context->use_dma_fd;
        int dst_plane_fd[3];
        unsigned int dst_plane_offset[3];
        int i;
#endif

        tmpRot = dst->rot;

        switch (upscale ? src->format : dst->format)
        {
            case G2D_GRAY8:
                bpp = 1;
                break;
            case G2D_GRAY10:
                bpp = 2;
                break;
            case G2D_RGB565:
            case G2D_BGR565:
            case G2D_RGBA5551:
            case G2D_RGBX5551:
            case G2D_BGRA5551:
            case G2D_BGRX5551:
                bpp = 2;
                break;
            case G2D_RGBA8888:
            case G2D_RGBX8888:
            case G2D_BGRA8888:
            case G2D_BGRX8888:
            case G2D_ARGB8888:
            case G2D_ABGR8888:
            case G2D_XRGB8888:
            case G2D_XBGR8888:
            case G2D_RGBA1010102:
            default:
                bpp = 4;
                break;
            case G2D_RGB888:
            case G2D_BGR888:
                bpp = 3;
                break;
        }
        if (GetTemporarySurface(context, &tmpSurf, &tmpBuf, GetTmpBufSize(tmp_buffer_width, tmp_buffer_height, bpp)) != G2D_STATUS_OK)
        {
            /* The error message is already issued in the GetTemporarySurface() call */
            return G2D_STATUS_FAIL;
        }
#if PLANE_DMABUF_FD_SUPPORT
        if (use_dma_fd) {
            for (i=0; i < 3; i++) {
                dst_plane_fd[i] = context->dst_plane_fd[i];
                dst_plane_offset[i] = context->dst_plane_offset[i];
            }

            context->dst_plane_fd[0] = g2d_buf_export_fd(tmpBuf);
            context->dst_plane_offset[0] = 0;
        }
#endif
        tmpSurf->base.planes[0] = tmpBuf->buf_paddr;
        tmpSurf->base.left = 0;
        tmpSurf->base.top = 0;
        tmpSurf->base.right = tmp_buffer_width;
        tmpSurf->base.bottom = tmp_buffer_height;
        tmpSurf->base.width = tmp_buffer_width;
        tmpSurf->base.height = tmp_buffer_height;
        tmpSurf->base.stride = tmp_buffer_width;
        tmpSurf->base.rot = upscale ? tmpRot : G2D_ROTATION_0;
        tmpSurf->tiling = G2D_LINEAR;
        tmpSurf->base.format = upscale ? src->format : dst->format;

        g2d_disable(handle,G2D_BLEND);
        g2d_disable(handle,G2D_GLOBAL_ALPHA);
        context->clipping2D = g2dFALSE;

        if (!upscale)
        {
             tmpRot = src->rot;
             src->rot = G2D_ROTATION_0;
        }
        ret = g2d_blitEx_internal(handle,srcEx,tmpSurf);

        if(ret != G2D_STATUS_OK)
        {
            return ret;
        }
#if ENABLE_DUAL_BLIT_ENGINE
        g2d_finish(handle);                   /* Wait for the finish of blit to temporary buffer. This is to synchronize multiple DPUs,
                                                 so one DPU will not try to use data the second DPU is still processing. */
#endif
#if PLANE_DMABUF_FD_SUPPORT
        if (use_dma_fd) {
            context->use_dma_fd = use_dma_fd;

            context->src_plane_fd[0] = g2d_buf_export_fd(tmpBuf);
            context->src_plane_offset[0] = 0;
            for (i=0; i < 3; i++) {
                context->dst_plane_fd[i] = dst_plane_fd[i];
                context->dst_plane_offset[i] = dst_plane_offset[i];
            }
        }
#endif
        tmpSurf->base.blendfunc = src->blendfunc;
        tmpSurf->base.global_alpha = src->global_alpha;
        if(blending)
        {
            g2d_enable(handle,G2D_BLEND);
        }
        if(global_alpha_enable)
        {
            g2d_enable(handle,G2D_GLOBAL_ALPHA);
        }
        context->clipping2D = clipping2D;

        if (upscale)
        {
            tmpSurf->base.rot = dst->rot = G2D_ROTATION_0;
        }
        else
        {
            src->rot = tmpRot;
            tmpSurf->base.rot = tmpRot;
        }

        ret = g2d_blitEx_internal(handle,tmpSurf,dstEx);

        if (upscale)
        {
            dst->rot = tmpRot;
        }
        else
        {
            context->clipping2D = clipping2D;
        }

        return ret;
    }

    if(context->clipping2D)
    {
        srcRect.left = src->left; srcRect.top = src->top;
        srcRect.right = src->right; srcRect.bottom = src->bottom;
        dstRect.left = dst->left; dstRect.top = dst->top;
        dstRect.right = dst->right; dstRect.bottom = dst->bottom;
        updateSurfaceRect(src, dst, context->clipRect2D);

        /* Workaround for even-alignment of YUV src clipping */
        if (IS_YUV_422(src->format) || IS_YUV_420(src->format)) {
            if ((srcRect.left - src->left) % 2 != 0) {
                src->left++;
                if ((src->right - src->left) % 2 != 0) {
                    src->right--;
                }
            }
            if ((src->right - srcRect.right) % 2 != 0) {
                src->right--;
                if ((src->right - src->left) % 2 != 0) {
                    src->left++;
                }
            }
        }

        if (IS_YUV_420(src->format)) {
            if ((srcRect.top - src->top) % 2 != 0) {
                src->top++;
                if ((src->bottom - src->top) % 2 != 0) {
                    src->bottom--;
                }
            }
            if ((src->bottom - srcRect.bottom) % 2 != 0) {
                src->bottom--;
                if ((src->bottom - src->top) % 2 != 0) {
                    src->top++;
                }
            }
        }

        /* early exit if no dirty region in clipping area */
        if (src->left >= src->right || src->top >= src->bottom)
        {
            ret = G2D_STATUS_OK;
            goto done;
        }

        /* early exit if no dirty region in clipping area */
        if (dst->left >= dst->right || dst->top >= dst->bottom)
        {
            ret = G2D_STATUS_OK;
            goto done;
        }

        if (srcEx->tiling & G2D_AMPHION_TILED)
        {
           if (src->left & 0x7)
           {
               dst->left = dst->left - ((src->left & 0x7) * (dst->right - dst->left) / (src->right - src->left));
               src->left &= ~0x7;
           }

           if (src->top & 0xf)
           {
               dst->top = dst->top - ((src->top & 0xf) * (dst->bottom - dst->top) / (src->bottom - src->top));
               src->top &= ~0xf;
           }
        }

        ret = checkSurfaceRect(src);
        if(ret != G2D_STATUS_OK)
        {
            g2d_printf("%s: Invalid src clipping surface !\n", __FUNCTION__);
            ret = G2D_STATUS_FAIL;
            goto done;
        }

        ret = checkSurfaceRect(dst);
        if(ret != G2D_STATUS_OK)
        {
            g2d_printf("%s: Invalid dst clipping surface !\n", __FUNCTION__);
            ret = G2D_STATUS_FAIL;
            goto done;
        }
    }

    /*workaround for 4k blit, as the rtram limitation*/
    if(((src->right - src->left > RTRAM_LINE_LIMIT_VPUTILE && (srcEx->tiling & G2D_AMPHION_TILED))
       ||(src->right - src->left > RTRAM_LINE_LIMIT_GPUTILE && (srcEx->tiling & G2D_SUPERTILED)))
#if ENABLE_DUAL_BLIT_ENGINE
       && (context->num_devices < 2 || (src->bottom - src->top) < THRESHOLD_TO_USE_DUAL_BLIT_ENGINE)
#endif
      )
    {
    	/* Split the source buffer into two buffers with approx half width. Align the width of the new buffer to 8 (multiple of
    	   the Amphion tile width). */
        int src_roc_width = ((((src->right - src->left) / 2) + 7) / 8) * 8;
        int dst_roc_width = (dst->right - dst->left) * src_roc_width / (src->right - src->left);
        struct g2d_surfaceEx src1,dst1;
        g2dBOOL clipping2D = context->clipping2D;

        src1 = *srcEx;
        dst1 = *dstEx;

        src1.base.right = src1.base.left + src_roc_width;
        dst1.base.right = dst1.base.left + dst_roc_width;

        ret = g2d_blitEx_internal(handle, &src1, &dst1);
        if(ret != G2D_STATUS_OK) {
            goto done;
        }

        /* Restore clipping2D in the context after calling g2d_blitEx */
        context->clipping2D = clipping2D;
        src1.base.left = src1.base.right;
        src1.base.right = src->right;
        dst1.base.left = dst1.base.right;
        dst1.base.right = dst->right;
        ret = g2d_blitEx_internal(handle, &src1, &dst1);
        goto done;
    }

#if ENABLE_DUAL_BLIT_ENGINE
    /* Workaround, Don't split task if it's too small */
    if( context->num_devices == 1
        || (dst->right - dst->left) <= 2 || (dst->bottom - dst->top) <= 2
        || (src->right - src->left) < THRESHOLD_TO_USE_DUAL_BLIT_ENGINE
        || (src->bottom - src->top) < THRESHOLD_TO_USE_DUAL_BLIT_ENGINE
        || context->warp_dewarp)
    {
        ret = g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_0);
        goto done;
    }

    /* Split one task to dual blit engines */
    /* IMXDPU_0 and IMXDPU_1 */
    tmpSrcLeft = src->left; tmpSrcRight = src->right;
    tmpSrcTop = src->top; tmpSrcBottom = src->bottom;
    tmpDstLeft = dst->left; tmpDstRight = dst->right;
    tmpDstTop = dst->top; tmpDstBottom = dst->bottom;

    /* Use src rot for anticlockwise rotation. */
    switch(src->rot)
    {
        case G2D_ROTATION_90:
            tmpRot = G2D_ROTATION_270;
            break;
        case G2D_ROTATION_270:
            tmpRot = G2D_ROTATION_90;
            break;
        default:
            tmpRot = src->rot;
            break;
    }

    /* Use dst rot for clockwise rotation. */
    if(dst->rot != G2D_ROTATION_0 && src->rot == G2D_ROTATION_0)
    {
        tmpRot = dst->rot;
    }

    src->right = src->left + (tmpSrcRight - tmpSrcLeft) / 2;
    if (srcEx->tiling & G2D_AMPHION_TILED) {
        src->right = ALIGN_TO(src->right, 8);
    } else if (IS_YUV(src->format)) {
        src->right = ALIGN_TO(src->right, 2);
    }

    switch(tmpRot)
    {
    case G2D_ROTATION_0:
    case G2D_FLIP_V:
        dst->right = dst->left + (tmpDstRight - tmpDstLeft) * (src->right - src->left) / (tmpSrcRight - tmpSrcLeft);
        ret = g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_0);
        src->left = src->right; dst->left = dst->right;
        src->right = tmpSrcRight; dst->right = tmpDstRight;
        ret |= g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_1);
        break;
    case G2D_ROTATION_180:
    case G2D_FLIP_H:
        dst->left = dst->right - (tmpDstRight - tmpDstLeft) * (src->right - src->left) / (tmpSrcRight - tmpSrcLeft);
        ret = g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_0);
        src->left = src->right; src->right = tmpSrcRight;
        dst->right = dst->left; dst->left= tmpDstLeft;
        ret |= g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_1);
        break;
    case G2D_ROTATION_90:
        dst->bottom = dst->top + (tmpDstBottom - tmpDstTop) * (src->right - src->left) / (tmpSrcRight - tmpSrcLeft);
        ret = g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_0);
        src->left = src->right; src->right = tmpSrcRight;
        dst->top = dst->bottom; dst->bottom = tmpDstBottom;;
        ret |= g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_1);
        break;
    case G2D_ROTATION_270:
        dst->top = dst->bottom - (tmpDstBottom - tmpDstTop) * (src->right - src->left) / (tmpSrcRight - tmpSrcLeft);
        ret = g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_0);
        src->left = src->right; src->right = tmpSrcRight;
        dst->bottom = dst->top; dst->top = tmpDstTop;
        ret |= g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_1);
        break;
    }

    src->left = tmpSrcLeft; src->right = tmpSrcRight;
    src->top = tmpSrcTop; src->bottom = tmpSrcBottom;
    dst->left = tmpDstLeft; dst->right = tmpDstRight;
    dst->top = tmpDstTop; dst->bottom = tmpDstBottom;

#else
    ret = g2d_blitEx_dispatch(handle, srcEx, dstEx, IMXDPU_0);
#endif

done:
    if(context->clipping2D)
    {
        src->left = srcRect.left; src->top = srcRect.top;
        src->right = srcRect.right; src->bottom = srcRect.bottom;
        dst->left = dstRect.left; dst->top = dstRect.top;
        dst->right = dstRect.right; dst->bottom = dstRect.bottom;
        context->clipping2D = g2dFALSE;
    }

    return ret;
}

static int g2d_dst_check(struct g2d_surface *dst)
{
    /* In case the destination format is a multiplane format, add check all
       the destination buffers are valid. Since the g2d_blitEx_internal()
       will be called recursivelly for this case, the check needs to be here. */
    if (IS_YUV_3PLANE(dst->format))
    {
        if(dst->planes[0] == 0 || dst->planes[1] == 0 || dst->planes[2] == 0)
        {
            g2d_printf("%s: Invalid dst planes address!", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
    } else if (IS_YUV_2PLANE(dst->format))
    {
        if(dst->planes[0] == 0 || dst->planes[1] == 0)
        {
            g2d_printf("%s: Invalid dst planes address!", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
    }

    return G2D_STATUS_OK;
}

#if PLANE_DMABUF_FD_SUPPORT
static int g2d_dmabuf_check(struct g2d_surface_dmabuf *surface_dmabuf)
{
    if (IS_YUV_3PLANE(surface_dmabuf->base.format)) {
        if(surface_dmabuf->plane_fd[0] < 0 || surface_dmabuf->plane_fd[1] < 0 ||
            surface_dmabuf->plane_fd[2] < 0) {
            return G2D_STATUS_FAIL;
        }
    } else if (IS_YUV_2PLANE(surface_dmabuf->base.format)) {
        if(surface_dmabuf->plane_fd[0] < 0 || surface_dmabuf->plane_fd[1] < 0) {
            return G2D_STATUS_FAIL;
        }
    } else {
        if(surface_dmabuf->plane_fd[0] < 0) {
            return G2D_STATUS_FAIL;
        }
    }

    return G2D_STATUS_OK;
}

static void g2d_surface_set_fake_addr(struct g2d_surface *surface)
{
    if (IS_YUV_3PLANE(surface->format)) {
        surface->planes[0] = surface->planes[1] = surface->planes[2] = 0xFFFFFFFF;
    } else if (IS_YUV_2PLANE(surface->format)) {
        surface->planes[0] = surface->planes[1] = 0xFFFFFFFF;
        surface->planes[2] = 0;
    } else {
        surface->planes[0] = 0xFFFFFFFF;
        surface->planes[1] = surface->planes[2] = 0;
    }
}
#endif

int g2d_blit(void *handle, struct g2d_surface *src, struct g2d_surface *dst)
{
    struct g2d_surfaceEx srcEx, dstEx;
    srcEx.base = *src;
    dstEx.base = *dst;

    srcEx.tiling = G2D_LINEAR;
    dstEx.tiling = G2D_LINEAR;

    if (g2d_dst_check(dst) == G2D_STATUS_FAIL)
        return G2D_STATUS_FAIL;

    return g2d_blitEx_internal(handle, &srcEx, &dstEx);
}

int g2d_blitEx(void *handle, struct g2d_surfaceEx *srcEx, struct g2d_surfaceEx *dstEx)
{
    struct g2d_surfaceEx tempSrcEx,tempDstEx;
    tempSrcEx = *srcEx;
    tempDstEx = *dstEx;

    if (g2d_dst_check(&dstEx->base) == G2D_STATUS_FAIL)
        return G2D_STATUS_FAIL;

    if(tempSrcEx.tiling & G2D_AMPHION_INTERLACED || tempSrcEx.tiling & G2D_INTERLACED)
    {
        tempSrcEx.base.top /= 2;
        tempSrcEx.base.bottom /= 2;
        tempSrcEx.base.height /= 2;
    }

    return g2d_blitEx_internal(handle, &tempSrcEx, &tempDstEx);
}

int g2d_blit_dmabuf(void *handle, struct g2d_surface_dmabuf *src_dma, struct g2d_surface_dmabuf *dst_dma)
{
#if PLANE_DMABUF_FD_SUPPORT
    struct g2dContext *context;
    struct g2d_surfaceEx srcEx, dstEx;

    context = (struct g2dContext *)handle;
    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    srcEx.base = src_dma->base;
    dstEx.base = dst_dma->base;
    srcEx.tiling = G2D_LINEAR;
    dstEx.tiling = G2D_LINEAR;

    if (g2d_dmabuf_check(src_dma) == G2D_STATUS_FAIL) {
        g2d_printf("%s: Invalid src planes fd!", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }
    if (g2d_dmabuf_check(dst_dma) == G2D_STATUS_FAIL) {
        g2d_printf("%s: Invalid dst planes fd!", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    /* set physical address for valid plane to pass address check. */
    g2d_surface_set_fake_addr(&srcEx.base);
    g2d_surface_set_fake_addr(&dstEx.base);

    context->use_dma_fd = g2dTRUE;
    context->src_plane_fd = src_dma->plane_fd;
    context->dst_plane_fd = dst_dma->plane_fd;
    context->src_plane_offset = src_dma->plane_offset;
    context->dst_plane_offset = dst_dma->plane_offset;

    return g2d_blitEx_internal(handle, &srcEx, &dstEx);
#else
    (void)handle;
    (void)src_dma;
    (void)dst_dma;
    g2d_printf("%s: g2d_blit_dmabuf is not supported on this hardware !\n", __FUNCTION__);

    return G2D_STATUS_NOT_SUPPORTED;
#endif
}

int g2d_blitEx_dispatch(void *handle, struct g2d_surfaceEx *srcEx,
                        struct g2d_surfaceEx *dstEx,
                        int imxdpu_id)
{
    struct g2dContext * context = g2dNULL;
    struct g2d_surfaceEx *tmpSurf = NULL;
    struct g2d_surface *srcBackupSurf = NULL;
    struct g2d_buf *tmpBuf = NULL;
    void *dpuHandle = NULL;
    DPU_SURF_FORMAT dpuSrcSurfFormat, dpuDstSurfFormat;
    DPU_SURF_ROT srcRot;
    DPU_BF srcColorBF, dstColorBF, srcAlphaBF, dstAlphaBF;
    DPU_BM colorBM, alphaBM;
    int clrColor = 0;
    int i, loop, left,top, right;
#if WARP_DEWARP_STRIPE_MODE_SUPPORT
    int tmpSrcLeft, tmpSrcRight, tmpDstLeft, tmpDstRight;
#endif
#if PLANE_DMABUF_FD_SUPPORT
    int dst_plane_fd[3], tmp_fd[3];
    unsigned int dst_plane_offset[3], tmp_offset[3];
#endif
    DPU_SURF_COLOR_SPACE yuvMode = DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_FULL;

    struct g2d_surface *src = (struct g2d_surface *)srcEx;
    struct g2d_surface *dst = (struct g2d_surface *)dstEx;

    context = (struct g2dContext *)handle;

    dpuSrcSurfFormat = __g2d_format_to_dpu_format(src->format);
    if (dpuSrcSurfFormat == DPU_SURF_FORMAT_INVALID) {
        return G2D_STATUS_FAIL;
    }

    dpuDstSurfFormat = __g2d_format_to_dpu_format(dst->format);
    if (dpuDstSurfFormat == DPU_SURF_FORMAT_INVALID) {
        return G2D_STATUS_FAIL;
    }

    switch(src->rot)
    {
        case G2D_ROTATION_0:
        default:
            srcRot = DPU_0_DEGREE;
            break;
        case G2D_ROTATION_90:
            srcRot = DPU_270_DEGREE;
            break;
        case G2D_ROTATION_180:
            srcRot = DPU_180_DEGREE;
            break;
        case G2D_ROTATION_270:
            srcRot = DPU_90_DEGREE;
            break;
        case G2D_FLIP_H:
            srcRot = DPU_FLIP_X;
            break;
        case G2D_FLIP_V:
            srcRot = DPU_FLIP_Y;
            break;
    }

    //DPU doesn't support dst rotation
    if(dst->rot != G2D_ROTATION_0 && src->rot == G2D_ROTATION_0)
    {
        switch(dst->rot)
        {
        case G2D_ROTATION_90:
            srcRot = DPU_90_DEGREE;
            break;
        case G2D_ROTATION_180:
            srcRot = DPU_180_DEGREE;
            break;
        case G2D_ROTATION_270:
            srcRot = DPU_270_DEGREE;
            break;
        case G2D_FLIP_H:
            srcRot = DPU_FLIP_X;
            break;
        case G2D_FLIP_V:
            srcRot = DPU_FLIP_Y;
            break;
        case G2D_ROTATION_0:
        default:
            break;
        }
    }

    switch (context->yuv_mode)
    {
    case G2D_YUV_BT_709:
        yuvMode = DPU_SURF_COLOR_SPACE_YUV_BT709_SWING_STUDIO;
        break;
    case G2D_YUV_BT_601:
        yuvMode = DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_STUDIO;
        break;
    case G2D_YUV_BT_601FR:
        /* Fallthrough */
    default:
        yuvMode = DPU_SURF_COLOR_SPACE_YUV_BT601_SWING_FULL;
        break;
    }

    //Call Dpu
    dpuHandle = context->dpu_handle;

    DpuSetYUVConversionMode(dpuHandle, yuvMode);

    if (context->warp_dewarp && context->coord) {
        DpuSetWarpCoord(dpuHandle,
                        context->coord->addr,
                        context->coord->format,
                        context->coord->width,
                        context->coord->height,
                        context->coord->bpp);

        /* for D_PNT and DD_PNT */
        if (context->warp_dewarp && context->coord && context->coord->format)
            DpuSetWarpCoordExtraParams(dpuHandle,
                                       context->coord->arb_start_x,
                                       context->coord->arb_start_y,
                                       context->coord->arb_delta_xx << 0  |
                                       context->coord->arb_delta_xy << 8  |
                                       context->coord->arb_delta_yx << 16 |
                                       context->coord->arb_delta_yy << 24);
    }

    //set deinterlace
    if(srcEx->tiling & G2D_AMPHION_INTERLACED || srcEx->tiling & G2D_INTERLACED)
    {
        DpuSetSourceDeinterlace(dpuHandle,1);
    }

    /* workaround for YUV format, because it can't do rotation*/
#if PACKED_YUV_ROT_EN
    if(IS_PLANAR_YUV(src->format) && (srcRot != DPU_0_DEGREE))
#else
    if(IS_YUV(src->format) && (srcRot != DPU_0_DEGREE))
#endif
    {
        srcBackupSurf = (struct g2d_surface *)calloc(1, sizeof(struct g2d_surface));
        if(!srcBackupSurf)
        {
            g2d_printf("Fail to allocate temp surface!\n");
            return G2D_STATUS_FAIL;
        }
        /* Back up src surface */
        copySurface(src, srcBackupSurf);

        if (GetTemporarySurface(context, &tmpSurf, &tmpBuf, GetTmpBufSize(src->width, src->height, 4)) != G2D_STATUS_OK) {
            /* The error message is already issued in the GetTemporarySurface() call */
            return G2D_STATUS_FAIL;
        }

        /* For planar formats, the horizontal pixel count and position parameters must be multiples of 2 for all 4:2:2 and
         * 4:2:0 formats. For 4:2:0 this also applies to vertical parameters.
         * The coordinates are aligned to even number in dpu_lib.
         * Since we are doing two step blit, we can use it to properly align the source.
         */
        switch(src->format) {
        case G2D_NV12:
        case G2D_NV21:
        case G2D_I420:
        case G2D_YV12:
        case G2D_NV12_P010:
            /* YUV420 formats */
            src->left   = EVEN_ALIGN(src->left);
            src->top    = EVEN_ALIGN(src->top);
            if (src->right < src->width) {
                src->right  = EVEN_ALIGN(src->right + 1);
            }
            if (src->bottom < src->height) {
                src->bottom = EVEN_ALIGN(src->bottom + 1);
            }
            break;
        case G2D_NV16:
        case G2D_NV61:
            /* YUV422 */
            src->left   = EVEN_ALIGN(src->left);
            if (src->right < src->width) {
                src->right  = EVEN_ALIGN(src->right + 1);
            }
            break;
        default:
            break;
        }
#if PLANE_DMABUF_FD_SUPPORT
        if (context->use_dma_fd) {
            for (i=0; i < 3; i++) {
                dst_plane_fd[i] = context->dst_plane_fd[i];
                dst_plane_offset[i] = context->dst_plane_offset[i];
            }

            context->dst_plane_fd[0] = g2d_buf_export_fd(tmpBuf);
            context->dst_plane_offset[0] = 0;
        }
#endif
        tmpSurf->base.planes[0] = tmpBuf->buf_paddr;
        tmpSurf->base.left = srcBackupSurf->left - src->left;
        tmpSurf->base.top = srcBackupSurf->top - src->top;
        tmpSurf->base.right = tmpSurf->base.left + srcBackupSurf->right - srcBackupSurf->left;
        tmpSurf->base.bottom = tmpSurf->base.top + srcBackupSurf->bottom - srcBackupSurf->top;
        tmpSurf->base.width = src->right - src->left;
        tmpSurf->base.height = src->bottom - src->top;
        tmpSurf->base.stride = tmpSurf->base.width;

        DpuSetSource(dpuHandle,
                    srcEx->tiling,
                    src->stride,        /* Width of the source surface */
                    src->height,
                    DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
                    src->planes[0],
                    dpuSrcSurfFormat,
                    DPU_0_DEGREE);
        DpuSetSourcePlane(dpuHandle, 0, src->planes[1], src->format == G2D_YV12 ? 2 : 1);
        DpuSetSourcePlane(dpuHandle, 0, src->planes[2], src->format == G2D_YV12 ? 1 : 2);
        DpuSetSourceRec(dpuHandle, src->left, src->top, src->right, src->bottom);

        dpuSrcSurfFormat = __g2d_format_to_dpu_format(G2D_RGBA8888); /* blit to temporary RGBA8888 buffer */
        DpuSetDst(dpuHandle,
                 tmpSurf->base.stride,       /* Width of the destination surface */
                 tmpSurf->base.height,
                 DPU_AUTO_STRIDE,       /* Stride will be calculated by driver */
                 tmpSurf->base.planes[0],
                 dpuSrcSurfFormat, /* blit to intermediate RGBA8888 buffer */
                 DPU_0_DEGREE);
        DpuSetDstPlane(dpuHandle, 0, dst->planes[1], dst->format == G2D_YV12 ? 2 : 1);
        DpuSetDstPlane(dpuHandle, 0, dst->planes[2], dst->format == G2D_YV12 ? 1 : 2);
        DpuSetDstRec(dpuHandle, tmpSurf->base.left, tmpSurf->base.top, tmpSurf->base.right, tmpSurf->base.bottom);
#if PLANE_DMABUF_FD_SUPPORT
    if (context->use_dma_fd) {
        DpuEnableDmaFd(dpuHandle);
        /* Workaround: YV12 stores Cr in plane[1] and Cb in plane[2],
         * swap them to match the I420 layout expected by the DPU. */
        if (src->format == G2D_YV12) {
            tmp_fd[0] = context->src_plane_fd[0]; tmp_fd[1] = context->src_plane_fd[2]; tmp_fd[2] = context->src_plane_fd[1];
            tmp_offset[0] = context->src_plane_offset[0]; tmp_offset[1] = context->src_plane_offset[2]; tmp_offset[2] = context->src_plane_offset[1];
            DpuSetSrcPlaneFd(dpuHandle, tmp_fd, tmp_offset);
        } else {
            DpuSetSrcPlaneFd(dpuHandle, context->src_plane_fd, context->src_plane_offset);
        }
        DpuSetDstPlaneFd(dpuHandle, context->dst_plane_fd, context->dst_plane_offset);
    }
#endif
        DpuBlit(dpuHandle);
        DpuDispatch(dpuHandle, imxdpu_id);
        DpuFlush(dpuHandle);

        copySurface(&tmpSurf->base, src);
        src->format = G2D_RGBA8888;
#if PLANE_DMABUF_FD_SUPPORT
        if (context->use_dma_fd) {
            context->src_plane_fd[0] = g2d_buf_export_fd(tmpBuf);
            context->src_plane_offset[0] = 0;
            for (i=0; i < 3; i++) {
                context->dst_plane_fd[i] = dst_plane_fd[i];
                context->dst_plane_offset[i] = dst_plane_offset[i];
            }
        }
#endif
    }

    context->stretch = g2dFALSE;
    //Stretch blit

#if PACKED_YUV_ROT_EN
    if((srcRot == DPU_90_DEGREE || srcRot == DPU_270_DEGREE) && !IS_PLANAR_YUV(src->format))
#else
    if((srcRot == DPU_90_DEGREE || srcRot == DPU_270_DEGREE) && !IS_YUV(src->format))
#endif
    {
        if( ((src->right - src->left) != (dst->bottom - dst->top)) || ((src->bottom - src->top) != (dst->right - dst->left)) )
        {
            context->stretch = g2dTRUE;
        }
    }
    else
    {
        if( ((src->right - src->left) != (dst->right - dst->left)) || ((src->bottom - src->top) != (dst->bottom - dst->top)) )
        {
            context->stretch = g2dTRUE;
        }
    }
    if(g2dTRUE == context->stretch)
    {
        DpuEnableStretch(dpuHandle, src->right - src->left, dst->right - dst->left, src->bottom - src->top, dst->bottom - dst->top, srcRot);
    }

    DpuSetSource(dpuHandle,
                srcEx->tiling,
                src->stride,        /* Width of the source surface */
                src->height,
                DPU_AUTO_STRIDE,    /* Stride will be calculated by driver */
                src->planes[0],
                dpuSrcSurfFormat,
                srcRot
                );
    //DpuSetSourceRec(dpuHandle, src->left, src->top, src->right, src->bottom);
    DpuSetSourcePlane(dpuHandle, 0, src->planes[1], src->format == G2D_YV12 ? 2 : 1);
    DpuSetSourcePlane(dpuHandle, 0, src->planes[2], src->format == G2D_YV12 ? 1 : 2);

    DpuSetDst(dpuHandle,
             dst->stride,           /* Width of the destination surface */
             dst->height,
             DPU_AUTO_STRIDE,       /* Stride will be calculated by driver */
             dst->planes[0],
             dpuDstSurfFormat,
             DPU_0_DEGREE
             );
    DpuSetDstPlane(dpuHandle, 0, dst->planes[1], dst->format == G2D_YV12 ? 2 : 1);
    DpuSetDstPlane(dpuHandle, 0, dst->planes[2], dst->format == G2D_YV12 ? 1 : 2);

#if PLANE_DMABUF_FD_SUPPORT
    if (context->use_dma_fd) {
        DpuEnableDmaFd(dpuHandle);
        /* Workaround: YV12 stores Cr in plane[1] and Cb in plane[2],
         * swap them to match the I420 layout expected by the DPU. */
        if (src->format == G2D_YV12) {
            tmp_fd[0] = context->src_plane_fd[0]; tmp_fd[1] = context->src_plane_fd[2]; tmp_fd[2] = context->src_plane_fd[1];
            tmp_offset[0] = context->src_plane_offset[0]; tmp_offset[1] = context->src_plane_offset[2]; tmp_offset[2] = context->src_plane_offset[1];
            DpuSetSrcPlaneFd(dpuHandle, tmp_fd, tmp_offset);
        } else {
            DpuSetSrcPlaneFd(dpuHandle, context->src_plane_fd, context->src_plane_offset);
        }
        if (dst->format == G2D_YV12) {
            tmp_fd[0] = context->dst_plane_fd[0]; tmp_fd[1] = context->dst_plane_fd[2]; tmp_fd[2] = context->dst_plane_fd[1];
            tmp_offset[0] = context->dst_plane_offset[0]; tmp_offset[1] = context->dst_plane_offset[2]; tmp_offset[2] = context->dst_plane_offset[1];
            DpuSetDstPlaneFd(dpuHandle, tmp_fd, tmp_offset);
        } else {
            DpuSetDstPlaneFd(dpuHandle, context->dst_plane_fd, context->dst_plane_offset);
        }
    }
#endif

    //blit blend
    if(context->blending)
    {
        /* global_alpha is noneffective in most cases on g2d-dpu */
        if(src->global_alpha == 0xff) {
            context->global_alpha_enable = g2dFALSE;
        }

        //premultiplied alpha
        if(src->blendfunc & 0xf0)
        {
            DpuEnableSourcePremul(dpuHandle, 0, DPU_PREMUL_SRC_ALPHA);
        }
        if(dst->blendfunc & 0xf0)
        {
            DpuEnableSecPremul(dpuHandle, 0, DPU_PREMUL_SRC_ALPHA);
        }

        switch(src->blendfunc & 0xf)
        {
        case G2D_ZERO:
        default:
            srcAlphaBF = srcColorBF = DPU_BF_GL_ZERO;
            if(context->global_alpha_enable && HAS_ALPHA(src->format))
            {
                DpuEnableSourceGlobalAlpha(dpuHandle, src->global_alpha);
                DpuEnableSourcePremul(dpuHandle, src->global_alpha, DPU_PREMUL_CONST_ALPHA);
            }
            break;
        case G2D_SRC_ALPHA:
            srcColorBF = context->global_alpha_enable ? DPU_BF_GL_CONSTANT_ALPHA : DPU_BF_GL_SRC_ALPHA;
            srcAlphaBF = context->global_alpha_enable ? DPU_BF_GL_CONSTANT_ALPHA : DPU_BF_GL_SRC_ALPHA;
            break;
        case G2D_ONE:
            srcColorBF = (context->global_alpha_enable && context->blend_dim != g2dTRUE)? DPU_BF_GL_CONSTANT_ALPHA : DPU_BF_GL_ONE;
            srcAlphaBF = context->global_alpha_enable ? DPU_BF_GL_CONSTANT_ALPHA : DPU_BF_GL_ONE;
            if(context->global_alpha_enable && HAS_ALPHA(src->format) && context->blend_dim != g2dTRUE)
            {
                DpuEnableSourceGlobalAlpha(dpuHandle, src->global_alpha);
                DpuEnableSourcePremul(dpuHandle, src->global_alpha, DPU_PREMUL_CONST_ALPHA);
                srcColorBF = DPU_BF_GL_ONE;
                srcAlphaBF = DPU_BF_GL_ONE;
            }
            break;
        case G2D_ONE_MINUS_SRC_ALPHA:
            srcColorBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            srcAlphaBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            break;
        case G2D_ONE_MINUS_DST_ALPHA:
            srcColorBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            srcAlphaBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            break;
        case G2D_DST_ALPHA:
            srcColorBF = DPU_BF_GL_DST_ALPHA;
            srcAlphaBF = DPU_BF_GL_DST_ALPHA;
            break;
        }

        switch(dst->blendfunc & 0xf)
        {
        case G2D_ZERO:
        default:
            dstColorBF = dstAlphaBF = DPU_BF_GL_ZERO;
            break;
        case G2D_ONE:
            dstColorBF = dstAlphaBF = DPU_BF_GL_ONE;
            break;
        case G2D_ONE_MINUS_SRC_ALPHA:
            dstColorBF = context->global_alpha_enable ? DPU_BF_GL_ONE_MINUS_CONSTANT_ALPHA : DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            dstAlphaBF = context->global_alpha_enable ? DPU_BF_GL_ONE_MINUS_CONSTANT_ALPHA : DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            if(context->global_alpha_enable && HAS_ALPHA(src->format) && context->blend_dim != g2dTRUE)
            {
                dstColorBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
                dstAlphaBF = DPU_BF_GL_ONE_MINUS_SRC_ALPHA;
            }
            break;
        case G2D_ONE_MINUS_DST_ALPHA:
            dstColorBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            dstAlphaBF = DPU_BF_GL_ONE_MINUS_DST_ALPHA;
            break;
        case G2D_SRC_ALPHA:
            dstColorBF = context->global_alpha_enable ? DPU_BF_GL_CONSTANT_ALPHA : DPU_BF_GL_SRC_ALPHA;
            dstAlphaBF = context->global_alpha_enable ? DPU_BF_GL_CONSTANT_ALPHA : DPU_BF_GL_SRC_ALPHA;
            if(context->global_alpha_enable && HAS_ALPHA(src->format) && context->blend_dim != g2dTRUE)
            {
                dstColorBF = DPU_BF_GL_SRC_ALPHA;
                dstAlphaBF = DPU_BF_GL_SRC_ALPHA;
            }
            break;
        }

        colorBM = DPU_BM_GL_FUNC_ADD;
        alphaBM = DPU_BM_GL_FUNC_ADD;

        DpuEnableAlphaBlend(dpuHandle, srcColorBF, dstColorBF, srcAlphaBF, dstAlphaBF, colorBM, alphaBM, src->global_alpha);
    }

    if(context->blend_dim == g2dTRUE)
    {
        //ABGR to RGBA
        clrColor = src->clrcolor;
        clrColor = ((clrColor >> 24) & 0xff) |
                    ((clrColor >> 8) & 0xff00) |
                    ((clrColor << 8) & 0xff0000) |
                    ((clrColor & 0xff) << 24);
        DpuEnableSourceConstColor(dpuHandle, clrColor);
    }

    //workaround for 90/270 rotation
#if PACKED_YUV_ROT_EN
    if((context->stretch != g2dTRUE) && (srcRot == DPU_90_DEGREE || srcRot == DPU_270_DEGREE) && !IS_PLANAR_YUV(src->format)
        && ((src->bottom - src->top) > 16))
#else
    if((context->stretch != g2dTRUE) && (srcRot == DPU_90_DEGREE || srcRot == DPU_270_DEGREE) && !IS_YUV(src->format)
        && ((src->bottom - src->top) > 16))
#endif
#if USE_COMMAND_SEQUENCER
    {
        int splitHeight;

        DpuEnableRotationWorkaround(dpuHandle);

        splitHeight = 16 * DPU_MAX_STRIPS_FOR_ROTATION(context->blending);
        top = src->top;
        left = dst->left;
        right = dst->right;
        loop = (src->bottom - src->top) / splitHeight;
        for(i = 0; i < loop; i++)
        {
            DpuSetSourceRec(dpuHandle, src->left, top, src->right, top + splitHeight);
            if(srcRot == DPU_270_DEGREE)
            {
                DpuSetDstRec(dpuHandle, left, dst->top, left + splitHeight, dst->bottom);
                left += splitHeight;
            }
            else
            {
                DpuSetDstRec(dpuHandle, right - splitHeight, dst->top, right, dst->bottom);
                right -= splitHeight;
            }

            top += splitHeight;

            DpuBlit(dpuHandle);
            DpuDispatch(dpuHandle, imxdpu_id);
            DpuFlush(dpuHandle);
        }

        if((src->bottom - src->top) % splitHeight != 0)
        {
            DpuSetSourceRec(dpuHandle, src->left, top, src->right, src->bottom);
            if(srcRot == DPU_270_DEGREE)
            {
                DpuSetDstRec(dpuHandle, left, dst->top, dst->right, dst->bottom);
            }
            else
            {
                DpuSetDstRec(dpuHandle, dst->left, dst->top, right, dst->bottom);
            }

            DpuBlit(dpuHandle);
            DpuDispatch(dpuHandle, imxdpu_id);
            DpuFlush(dpuHandle);
        }
        DpuDisableRotationWorkaround(dpuHandle);
    }
#else
    {
        top = src->top;
        left = dst->left;
        right = dst->right;
        loop = (src->bottom - src->top) / 16;
        for(i = 0; i < loop; i++)
        {
            DpuSetSourceRec(dpuHandle, src->left, top, src->right, top + 16);
            if(srcRot == DPU_270_DEGREE)
            {
                DpuSetDstRec(dpuHandle, left, dst->top, left + 16, dst->bottom);
                left += 16;
            }
            else
            {
                DpuSetDstRec(dpuHandle, right - 16, dst->top, right, dst->bottom);
                right -= 16;
            }

            top += 16;

            DpuBlit(dpuHandle);
            DpuDispatch(dpuHandle, imxdpu_id);
            DpuFlush(dpuHandle);
        }

        if((src->bottom - src->top) % 16 != 0)
        {
            DpuSetSourceRec(dpuHandle, src->left, top, src->right, src->bottom);
            if(srcRot == DPU_270_DEGREE)
            {
                DpuSetDstRec(dpuHandle, left, dst->top, dst->right, dst->bottom);
            }
            else
            {
                DpuSetDstRec(dpuHandle, dst->left, dst->top, right, dst->bottom);
            }

            DpuBlit(dpuHandle);
            DpuDispatch(dpuHandle, imxdpu_id);
            DpuFlush(dpuHandle);
        }
    }
#endif
#if WARP_DEWARP_STRIPE_MODE_SUPPORT
    else if(context->warp_dewarp && context->coord->format == G2D_WARP_MAP_PNT
            && (src->right - src->left) == (dst->right - dst->left)
            && (src->bottom - src->top) == (dst->bottom - dst->top))
    {
        tmpSrcLeft = src->left;
        tmpSrcRight = src->right;
        tmpDstLeft = dst->left;
        tmpDstRight = dst->right;

        loop = (tmpSrcRight - tmpSrcLeft) / 120;
        DpuSetSourceRec(dpuHandle, src->left, src->top, src->right, src->bottom);

        for(i = 0; i < loop; i++)
        {
            DpuSetWarpCoordStripe(dpuHandle, 120*i, 120-1);
            DpuSetDstRec(dpuHandle, tmpDstLeft + 120*i, dst->top, tmpDstLeft + 120*(i+1), dst->bottom);

            DpuBlit(dpuHandle);
            DpuDispatch(dpuHandle, imxdpu_id);
            DpuFlush(dpuHandle);
        }

        if((tmpSrcRight - tmpSrcLeft) % 120 != 0)
        {
            DpuSetWarpCoordStripe(dpuHandle, 120*loop, tmpSrcRight - tmpSrcLeft - 120*loop - 1);
            DpuSetDstRec(dpuHandle, tmpDstLeft + 120*loop, dst->top, tmpDstRight, dst->bottom);

            DpuBlit(dpuHandle);
            DpuDispatch(dpuHandle, imxdpu_id);
            DpuFlush(dpuHandle);
        }
    }
#endif
    else
    {
        DpuSetSourceRec(dpuHandle, src->left, src->top, src->right, src->bottom);
        DpuSetDstRec(dpuHandle, dst->left, dst->top, dst->right, dst->bottom);

        DpuBlit(dpuHandle);
        DpuDispatch(dpuHandle, imxdpu_id);
        DpuFlush(dpuHandle);
    }

#if PLANE_DMABUF_FD_SUPPORT
    if (context->use_dma_fd) {
        context->use_dma_fd = g2dFALSE;
        DpuDisableDmaFd(dpuHandle);
    }
#endif
    if(context->warp_dewarp)
    {
        DpuDisableWarp(dpuHandle);
    }
    if(context->stretch)
    {
        DpuDisableStretch(dpuHandle);
    }
    if(context->blending)
    {
        DpuDisableAlphaBlend(dpuHandle);

        if(context->blend_dim)
        {
            DpuDisableSourceConstColor(dpuHandle);
        }
        if(src->blendfunc & 0xf0)
        {
            DpuDisableSourcePremul(dpuHandle);
        }
        if(dst->blendfunc & 0xf0)
        {
            DpuDisableSecPremul(dpuHandle);
        }
        if (context->global_alpha_enable && src->global_alpha < 0xFF)
        {
            DpuDisableSourceGlobalAlpha(dpuHandle);
            DpuDisableSourcePremul(dpuHandle);
        }
        if (context->global_alpha_enable && dst->global_alpha < 0xFF)
        {
            DpuDisableSecGlobalAlpha(dpuHandle);
            DpuDisableSecPremul(dpuHandle);
        }
    }

    if(srcBackupSurf != NULL)
    {
        /* Restore src surface */
        copySurface(srcBackupSurf, src);

        free(srcBackupSurf);
    }

    return G2D_STATUS_OK;
}

int g2d_multi_blit(void *handle, struct g2d_surface_pair *sp[], int layers)
{
    if(!handle || !sp || layers < 0)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    g2d_printf("%s: g2d_multi_blit is not supported on this hardware !\n", __FUNCTION__);

    return G2D_STATUS_NOT_SUPPORTED;
}

/**/
#define DPU_READ_STRIDE   2048
#define DPU_READ_MAX_HEIGHT 2048
int g2d_copy(void *handle, struct g2d_buf *d, struct g2d_buf* s, int size)
{
    int blit_size;
    int ret, width, height;
    struct g2d_surface src = {.format = G2D_RGBA8888, .rot = G2D_ROTATION_0};
    struct g2d_surface dst = {.format = G2D_RGBA8888, .rot = G2D_ROTATION_0};
    int blending = 0;

    if(size >= (int)(DPU_READ_STRIDE * 4))
    {
        width = DPU_READ_STRIDE;
    }
    else
    {
        width = DPU_READ_STRIDE >> 4;
    }

    height = size / (width * 4);
    if(height >= DPU_READ_MAX_HEIGHT) {
        height = DPU_READ_MAX_HEIGHT;
    }

    blit_size = height * width * 4;

    if(!blit_size)
    {
        if(!s->buf_vaddr) {
            g2d_printf("%s: Invalid source vaddr !\n", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
        if(!d->buf_vaddr) {
            g2d_printf("%s: Invalid destination vaddr !\n", __FUNCTION__);
            return G2D_STATUS_FAIL;
        }
        memcpy((void*)d->buf_vaddr, (void*)s->buf_vaddr, size);
        return G2D_STATUS_OK;
    }

    src.planes[0] = s->buf_paddr;
    src.right = width;
    src.bottom = height;
    src.stride = width;
    src.width  = width;
    src.height = height;

    dst.planes[0] = d->buf_paddr;
    dst.right = width;
    dst.bottom = height;
    dst.stride = width;
    dst.width  = width;
    dst.height = height;

    g2d_query_cap(handle, G2D_BLEND, &blending);
    if(blending) {
        g2d_disable(handle, G2D_BLEND);
    }

    ret = g2d_blit(handle, &src, &dst);

    if(blending) {
        g2d_disable(handle, G2D_BLEND);
    }

    if(ret)
    {
        g2d_printf("%s, g2d_blit fail !!!\n", __FUNCTION__);
        return ret;
    }

    if(blit_size == size)
    {
        return G2D_STATUS_OK;
    }

    if(!s->buf_vaddr) {
        g2d_printf("%s: Invalid source vaddr !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }
    if(!d->buf_vaddr) {
        g2d_printf("%s: Invalid destination vaddr !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if((size - blit_size) >= width * 4)
    {
        struct g2d_buf subd,subs;

        subd.buf_handle = d->buf_handle;
        subs.buf_size = d->buf_size - blit_size;
        subd.buf_paddr = d->buf_paddr + blit_size;
        subd.buf_vaddr = (void*)(((char*)d->buf_vaddr) + blit_size);

        subs.buf_handle = s->buf_handle;
        subs.buf_size = s->buf_size - blit_size;
        subs.buf_paddr = s->buf_paddr + blit_size;
        subs.buf_vaddr = (void*)(((char*)s->buf_vaddr) + blit_size);

        return g2d_copy(handle, &subd, &subs, size - blit_size);
    }

    memcpy((void*)(((char*)d->buf_vaddr) + blit_size), (void*)(((char*)s->buf_vaddr) + blit_size), size - blit_size);

    return G2D_STATUS_OK;
}

int g2d_flush(void *handle)
{
    struct g2dContext * context = g2dNULL;

    context = (struct g2dContext *)handle;
    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    if (!context->sync_dpu)
    {
        return G2D_STATUS_OK;
    }

    //DPU blitter has flushed command to hardware in g2d_blit/g2d_clear, no more flush operation required.

    return G2D_STATUS_OK;
}

int g2d_finish(void *handle)
{
    struct g2dContext * context = g2dNULL;
    context = (struct g2dContext *)handle;

    if(!context)
    {
        g2d_printf("%s: Invalid handle !\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

#if  ENABLE_OPENCL_CONVERSION
    if (isOCLEnabled() && context->ocl_context && context->sync_cl)
    {
        g2d_sync_opencl(context->ocl_context);
        context->sync_cl = 0;
    }
#endif

    if (!context->sync_dpu)
    {
        return G2D_STATUS_OK;
    }

    context->sync_dpu = 0;

    //DpuFlush(dpuHandle);
    DpuWaitCompletion(context->dpu_handle, IMXDPU_0);
#if ENABLE_DUAL_BLIT_ENGINE
#ifndef __QNXNTO__
    /* On QNX, the driver will check if both cores have finished the work, regardless of the target parameter.
     * So it is not needed to issue the second DpuWaitCompletion() call.
     */
    if (context->num_devices == 2)
    {
        DpuWaitCompletion(context->dpu_handle, IMXDPU_1);
    }
#endif
#endif

    ReleaseTemporaryBuffs(context);

    return G2D_STATUS_OK;
}


/*
 * g2d_allocator
 *
 */

struct g2dCacheBuf
{
    struct g2d_buf *bufPtr;    ///< g2d_buf or NULL if this entry is unoccupied.
    size_t size;                ///< size of g2d_buf if occupied.
    size_t lastUsed;            ///< last time buf was freed.
    bool inUse;                 ///< g2d_buf is in use, temporarily cannot be freed.
    bool preAlloc;              ///< g2d_buf was preallocated, permanently cannot be freed.
};

struct g2dCachePool
{
    struct g2dCacheBuf *pool;   ///< Array of pool entries.
    size_t count;               ///< Number of entries in pool.
    size_t preAllocCount;       ///< Number of preallocated entries in pool and index of first non-preallocated entry in pool.
    size_t maxSize;             ///< Maximum total size of g2d_bufs allocated.
    size_t highestSize;         ///< Largest size allocated so far
#if defined(INTEGRITY)
    LocalMutex mutex;           ///< Mutex protecting access to GHS cache pool.
#else
    pthread_mutex_t mutex;      ///< Mutex protecting access to cache pool.
#endif
    bool initDone;              ///< Whether initialization has been done.
};

static struct g2dCachePool g2d_buf_cache = {
#if defined(INTEGRITY)
    .mutex = NULL,
#else
	.mutex = PTHREAD_MUTEX_INITIALIZER,
#endif
};

#if 0
#define CachePrintf(fmt, ...) do { g2d_printf(fmt, ##__VA_ARGS__); } while (0)
#else
#define CachePrintf(fmt, ...)
#endif

/**
 * This function gets a timestamp for cache LRU.
 * Nothing fancy is required here.  A simple counter will do.
 * @return monotonically increasing counter value.
 */
static uint64_t
CacheGetTimestamp(void)
{
    static uint64_t nextTimestamp;
    return ++nextTimestamp;
}

/**
 * g2dCacheBuf comparison function for qsort.
 * Sorts arguments in ascending lastUsed order.
 * @param a first g2dCacheBuf pointer
 * @param b second g2dCacheBuf pointer
 * @return -1, 0, or 1 according to order of arguments
 */
static int
CacheCompareFn(const void *const a, const void *const b)
{
    const struct g2dCacheBuf *const cba = a;
    const struct g2dCacheBuf *const cbb = b;
    if (cba->lastUsed < cbb->lastUsed) {
        return -1;
    } else if (cba->lastUsed > cbb->lastUsed) {
        return 1;
    } else {
        return 0;
    }
}

/**
 * Free unused g2d buffers until total size of all buffers is below
 * maximum cache size.  Preallocated buffers are never freed.
 */
static void
CacheShrinkPool(void)
{
    /* Measure current pool size */
    size_t totalSize = 0;
    for (size_t i = 0; i < g2d_buf_cache.count; ++i) {
        if (g2d_buf_cache.pool[i].bufPtr) {
            totalSize += g2d_buf_cache.pool[i].size;
        }
    }
    /* If the pool is bigger than the limit, find and remove non-inUse, non-preAlloc entries */
    if (totalSize > g2d_buf_cache.maxSize) {
        CachePrintf("totalSize = %zu, maxSize = %zu", totalSize, g2d_buf_cache.maxSize);
        /* Sort non-prealloc array by lastUsed ascending */
        qsort(g2d_buf_cache.pool + g2d_buf_cache.preAllocCount, g2d_buf_cache.count - g2d_buf_cache.preAllocCount, sizeof(struct g2dCacheBuf), CacheCompareFn);
        /* Remove oldest non-prealloc buffer */
        for (size_t i = g2d_buf_cache.preAllocCount; i < g2d_buf_cache.count; ++i) {
            /* No poolBuf here, move on */
            if (!g2d_buf_cache.pool[i].bufPtr) {
                continue;
            }
            /* poolBuf is in use, move on */
            if (g2d_buf_cache.pool[i].inUse) {
                continue;
            }
            /* we found a match, remove it */
            CachePrintf("erasing cached g2d_buf %p size %zu", g2d_buf_cache.pool[i].bufPtr, g2d_buf_cache.pool[i].size);
            g2d_free(g2d_buf_cache.pool[i].bufPtr);
            totalSize -= g2d_buf_cache.pool[i].size;
            g2d_buf_cache.pool[i] = (struct g2dCacheBuf) {
                .bufPtr = NULL,
            };
            /* exit loop now if we reduced space enough */
            if (totalSize <= g2d_buf_cache.maxSize) {
                break;
            }
        }
        CachePrintf("final totalSize = %zu, maxSize = %zu", totalSize, g2d_buf_cache.maxSize);
    }
#ifdef __QNXNTO__
    /* If this is the largest pool size ever, slog a message with the size.  Only QNX for now. */
    if (totalSize > g2d_buf_cache.highestSize) {
        g2d_printf("g2d_buf maximum cache size exceeded (%zu bytes)", totalSize);
        g2d_buf_cache.highestSize = totalSize;
    }
#endif
}

/**
 * Increase the size of the cache pool array until it contains at least
 * one free slot.
 * @return G2D_STATUS_OK if successful, G2D_STATUS_FAIL on memory
 * allocation failure.
 */
static int
CacheGrowPool(void)
{
    size_t new_count = g2d_buf_cache.count * 2;
    /* At least double the current size */
    if (new_count < 16) {
        new_count = 16;
    }
    CachePrintf("resizing bufsCache from %zu to %zu", g2d_buf_cache.count, new_count);
    struct g2dCacheBuf *const new_pool = realloc(g2d_buf_cache.pool, new_count * sizeof(struct g2dCacheBuf));
    if (!new_pool) {
        CachePrintf("failed to resize bufsCache from %zu to %zu", g2d_buf_cache.count, new_count);
        return G2D_STATUS_FAIL;
    }
    /* NULL-initialize remaining new pool entry spaces */
    for (struct g2dCacheBuf *p = new_pool + g2d_buf_cache.count; p < new_pool + new_count; ++p) {
        *p = (struct g2dCacheBuf) {
            .bufPtr = NULL,
        };
    }
    /* Update cache pool */
    g2d_buf_cache.pool = new_pool;
    g2d_buf_cache.count = new_count;
    return G2D_STATUS_OK;
}

/**
 * Create a new cache pool.
 */
static void
CacheNewPool(struct g2d_allocator_options *const opts)
{
    /* Do nothing if already initialized. */
#if defined(INTEGRITY)
    if(g2d_buf_cache.mutex != NULL)
    {
        WaitForLocalMutex(g2d_buf_cache.mutex);
    }
#else
    pthread_mutex_lock(&g2d_buf_cache.mutex);
#endif
    if (!g2d_buf_cache.initDone) {

#if defined(INTEGRITY)
    CreateLocalMutex(&g2d_buf_cache.mutex);
#endif

	/* Get g2d_buf cache size limit */
	g2d_buf_cache.maxSize = opts->max_cache_size;

	/* Set g2d_buf cache preallocated buffers */
	if (opts->preallocated_buffer_size_list) {
	    for (size_t *bufSizePtr = opts->preallocated_buffer_size_list; *bufSizePtr; ++bufSizePtr) {
		const size_t new_size = *bufSizePtr;
		g2d_printf("preallocating g2d_buf size %g MiB (%zu bytes)", new_size / (1024 * 1024.0), new_size);

		/* Grow the pool if it is too small for the prealloc buffers */
		if (g2d_buf_cache.preAllocCount == g2d_buf_cache.count) {
		    /* Stop prealloc if we can't get the buffers */
		    if (CacheGrowPool() != G2D_STATUS_OK) {
			g2d_printf("could not grow cache pool, stopped preallocating g2d_bufs");
			break;
		    }
		}
		/* Allocate new g2d_buf */
		struct g2d_buf *buf = g2d_alloc(new_size, 0);
		if (!buf) {
		    g2d_printf("could not preallocate g2d_buf size %zu", new_size);
		    continue;
		}
		/* Insert a prealloc cache entry */
		g2d_printf("preallocated g2d_buf %p size %zu", buf, new_size);
		g2d_buf_cache.pool[g2d_buf_cache.preAllocCount] = (struct g2dCacheBuf) {
		    .bufPtr = buf,
		    .size = new_size,
		    .inUse = false,
		    .preAlloc = true,
		};
		++g2d_buf_cache.preAllocCount;
	    }
		/* Release the memory used for preallocated buffer list.
		* This list was allocated in allocator open() method. */
		free(opts->preallocated_buffer_size_list);
		opts->preallocated_buffer_size_list = NULL;
	}

	/* No "maximum cache size exceeded" until the maximum size is exceeded */
	g2d_buf_cache.highestSize = g2d_buf_cache.maxSize;
	g2d_buf_cache.initDone = true;
    }
#if defined(INTEGRITY)
    ReleaseLocalMutex(g2d_buf_cache.mutex);
#else
    pthread_mutex_unlock(&g2d_buf_cache.mutex);
#endif
}

/**
 * Destroy the cache pool.  Must be called with g2d_allocator_mutex locked.
 *
 * Note the pool persists for the lifetime of the process.  It is shared by
 * all g2d contexts.  Thus the delete function is a no-op.
 */
static void
CacheDeletePool(void)
{
#if defined(INTEGRITY)
    for (size_t i = 0; i < g2d_buf_cache.count; ++i) {
        if (g2d_buf_cache.pool[i].bufPtr) {
            g2d_free(g2d_buf_cache.pool[i].bufPtr);
            g2d_buf_cache.pool[i] = (struct g2dCacheBuf) {
                .bufPtr = NULL,
            };
        }
    }
#else
    CachePrintf("deleting cache pool intentionally does nothing");
#endif
}

/**
 * Allocate a g2d_buf of at least the requested size from the cache.
 * Creates a new g2d_buf if no suitable g2d_buf is already in the cache.
 * Caller must have locked g2d_cache_pool.mutex.
 * @param size Number of bytes to allocate in the g2d_buf.
 * @return Pointer to g2d_buf or NULL on error.
 */
static struct g2d_buf *
CacheGetPoolBufUnlocked(size_t const size)
{
    if (size > (size_t)INT_MAX) {
        g2d_printf("g2d_buf request with size %zu is too large", size);
        return NULL;
    }
    size_t bestIndex = g2d_buf_cache.count;
    size_t freeIndex = g2d_buf_cache.count;
    for (size_t i = 0; i < g2d_buf_cache.count; ++i) {
        /* No poolBuf here, a free pool slot if we create a new buf */
        if (!g2d_buf_cache.pool[i].bufPtr) {
            freeIndex = i;
            continue;
        }
        /* poolBuf is in use, move on */
        if (g2d_buf_cache.pool[i].inUse) {
            continue;
        }
        /* poolBuf is too small to be useful, move on */
        if (g2d_buf_cache.pool[i].size < size) {
            continue;
        }
        /* Exact match for size, stop searching now */
        if (g2d_buf_cache.pool[i].size == size) {
            bestIndex = i;
            break;
        }
        /* No previous best match, remember this one and keep looking */
        if (bestIndex == g2d_buf_cache.count) {
            bestIndex = i;
            continue;
        }
        /* Better than previous best match, remember this one and keep looking */
        if (g2d_buf_cache.pool[bestIndex].size > size) {
            bestIndex = i;
        }
    }

    /* Found a suitable cache entry, mark it in use and return */
    if (bestIndex < g2d_buf_cache.count) {
        CachePrintf("using g2d_buf %p size %zu for requested size %zu", g2d_buf_cache.pool[bestIndex].bufPtr, g2d_buf_cache.pool[bestIndex].size, size);
        g2d_buf_cache.pool[bestIndex].inUse = true;
        /* Make sure g2d_buf size matches request size */
        g2d_buf_cache.pool[bestIndex].bufPtr->buf_size = size;
        return g2d_buf_cache.pool[bestIndex].bufPtr;
    }

    /* No suitable cache entry, have to make a new one */
    CachePrintf("no cached buf for requested size %zu", size);

    /* No free slots in pool, resize array */
    if (freeIndex == g2d_buf_cache.count) {
        /* Stop alloc if we can't store the buffer anywhere */
        if (CacheGrowPool() != G2D_STATUS_OK) {
            return NULL;
        }
    }

    /* Create new pool buf, always uncached in g2d driver */
    struct g2d_buf *new_buf = g2d_alloc(size, 0);

    /* Failed to create new pool buf, don't need to undo pool resize */
    if (!new_buf) {
        return NULL;
    }

    /* New buf created, insert it into the cache at the free index we found or created */
    g2d_buf_cache.pool[freeIndex] = (struct g2dCacheBuf) {
        .bufPtr = new_buf,
        .size = size,
        .inUse = true,
    };

    /* Remove any excess pool entries */
    CacheShrinkPool();

    /* Return new buf */
    return new_buf;
}

/**
 * Obtain a g2d_buf from the cache.
 * @param size Minimum number of bytes in the returned g2d_buf.
 * @return g2d_buf containing at least the minimum number of bytes,
 * or NULL if no such buffer could be allocated.
 */
static struct g2d_buf *
CacheGetPoolBuf(size_t const size)
{
#if defined(INTEGRITY)
    WaitForLocalMutex(g2d_buf_cache.mutex);
#else
    pthread_mutex_lock(&g2d_buf_cache.mutex);
#endif
    struct g2d_buf *const rv = CacheGetPoolBufUnlocked(size);
#if defined(INTEGRITY)
    ReleaseLocalMutex(g2d_buf_cache.mutex);
#else
    pthread_mutex_unlock(&g2d_buf_cache.mutex);
#endif
    return rv;
}

/**
 * Release a g2d_buf to the cache.
 * The g2d_buf must have been allocated by CacheGetPoolBuf.
 * @param buf g2d_buf to be released.
 */
static void
CachePutPoolBuf(struct g2d_buf *const buf)
{
#if defined(INTEGRITY)
    WaitForLocalMutex(g2d_buf_cache.mutex);
#else
    pthread_mutex_lock(&g2d_buf_cache.mutex);
#endif
    /* Find buf in the cache */
    struct g2dCacheBuf *foundBuf = NULL;
    bool found = false;
    for (size_t i = 0; i < g2d_buf_cache.count; ++i) {
        if (g2d_buf_cache.pool[i].bufPtr == buf) {
            CachePrintf("put g2d_buf %p", buf);
            foundBuf = &g2d_buf_cache.pool[i];
            found = true;
            break;
        }
    }
    /* buf not found.  Bug in the g2d code? */
    if (!found) {
        g2d_printf("attempted to put g2d_buf %p that is not in cache", buf);
    #if defined(INTEGRITY)
        ReleaseLocalMutex(g2d_buf_cache.mutex);
    #else
        pthread_mutex_unlock(&g2d_buf_cache.mutex);
    #endif
        return;
    }
    /* Buf must be in use to be put */
    if (!foundBuf->inUse) {
        g2d_printf("FATAL: attempted double-free on g2d_buf %p", buf);
        abort();
    }
    /* Restore g2d_buf size to original allocated size */
    buf->buf_size = foundBuf->size;
    /* Mark buf not in use */
    foundBuf->inUse = false;
    foundBuf->lastUsed = CacheGetTimestamp();
    /* Pool may now have excess allocations, trim it if possible */
    CacheShrinkPool();
#if defined(INTEGRITY)
    ReleaseLocalMutex(g2d_buf_cache.mutex);
#else
    pthread_mutex_unlock(&g2d_buf_cache.mutex);
#endif
}

static struct g2d_allocator_interface *g2d_allocator = NULL;
#if defined(LINUX) || defined(__QNX__)
static pthread_mutex_t g2d_allocator_mutex = PTHREAD_MUTEX_INITIALIZER;
static int g2d_allocator_reference_counter=0;
#endif

#if !defined(INTEGRITY)
__attribute__((constructor))
#endif
void g2d_allocator_init(void)

{
    struct g2d_allocator_options opts = {
        .cacheable = 0,
        .max_cache_size = G2D_DEFAULT_CACHE_SIZE,
        .preallocated_buffer_size_list = NULL,
    };

#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_lock(&g2d_allocator_mutex);

    g2d_allocator_reference_counter++;
    if (g2d_allocator) goto exit;
#endif

    g2d_allocator = g2d_allocator_interface_get_instance();

    g2d_allocator->devfd = g2d_allocator->open(&opts);

    CacheNewPool(&opts);

#if defined(LINUX) || defined(__QNX__)
exit:
    pthread_mutex_unlock(&g2d_allocator_mutex);
#endif
}

#if !defined(INTEGRITY)
__attribute__((destructor))
#endif
void g2d_allocator_close(void)
{
#if defined(LINUX) || defined(__QNX__)
    pthread_mutex_lock(&g2d_allocator_mutex);

    if(--g2d_allocator_reference_counter > 0) goto exit;
    if (!g2d_allocator) goto exit;
#endif

    CacheDeletePool();

    g2d_allocator->close(g2d_allocator->devfd);

    g2d_allocator = NULL;

#if defined(LINUX) || defined(__QNX__)
exit:
    pthread_mutex_unlock(&g2d_allocator_mutex);
#endif
}

struct g2d_buf *g2d_alloc(int size, int cacheable)
{
    return g2d_allocator->alloc(g2d_allocator->devfd, size, cacheable);
}

int g2d_cache_op(struct g2d_buf *buf, enum g2d_cache_mode op)
{
    int ret;
    int mem_fd = g2d_allocator->devfd;
    int dpu_fd, buf_fd;
    int direction;

    if (!g2d_allocator->is_cacheable)
        return G2D_STATUS_NOT_SUPPORTED;

    if (!g2d_allocator->is_cacheable(mem_fd, buf))
        return G2D_STATUS_OK;

    if (!g2d_allocator->export_fd)
        return G2D_STATUS_NOT_SUPPORTED;

    buf_fd = g2d_allocator->export_fd(mem_fd, buf);
    if (buf_fd < 0)
        return G2D_STATUS_FAIL;

    if (op == G2D_CACHE_CLEAN)
        direction = DPU_BUF_SYNC_TO_DEVICE;
    else if (op == G2D_CACHE_INVALIDATE)
        direction = DPU_BUF_SYNC_TO_CPU;
    else if (op == G2D_CACHE_FLUSH)
        direction = DPU_BUF_SYNC_TO_BOTH;
    else
        return G2D_STATUS_FAIL;

    dpu_fd = DpuGetDeviceFD();
    if (dpu_fd < 0) {
        g2d_printf("%s: No device descriptor!\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    dpuCtx ctx = { .fd = dpu_fd };
    ret = DpuSyncBuf(&ctx, buf_fd, direction);
    if (ret < 0) {
        g2d_printf("%s: buf sync failed!\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    return G2D_STATUS_OK;
}

struct g2d_buf *g2d_buf_from_fd(int fd)
{
    return g2d_allocator->alloc_from_fd(g2d_allocator->devfd, fd);
}

int g2d_buf_export_fd(struct g2d_buf *buf)
{
    if(g2d_allocator->export_fd) {
        return g2d_allocator->export_fd(g2d_allocator->devfd, buf);
    }

    return -ENOTSUP;
}

struct g2d_buf *g2d_buf_from_virt_addr(void *vaddr, int size)
{
    return g2d_allocator->alloc_from_virt_addr(g2d_allocator->devfd, vaddr, size);
}

int g2d_free(struct g2d_buf *buf)
{
    return g2d_allocator->free(g2d_allocator->devfd, buf);
}

int g2d_create_fence_fd(void *handle)
{
    struct g2dContext * context = (struct g2dContext *)handle;

    return DpuGetFenceFD(context->dpu_handle);
}

int g2d_set_warp_coordinates(void *handle, struct g2d_warp_coordinates *coord)
{
    struct g2dContext *context = handle;

    if (!context->warp_dewarp)
        return -1;

    if (!coord->addr || !coord->width || !coord->height)
        return -1;

    context->coord = coord;

    return 0;
}

#define WARP_HEADER_WIDTH           4
#define WARP_FILE_VERSION_WIDTH     1
#define WARP_VERSION_1_HEADER_SZIE  40

#define WARP_ALOGITHMS_OFFSET       5
#define WARP_WIDTH_OFFSET           8
#define WARP_HEIGHT_OFFSET          12
#define WARP_ARB_START_X_OFFSET     16
#define WARP_ARB_START_Y_OFFSET     20
#define WARP_ARB_DELTA_XX_OFFSET    24
#define WARP_ARB_DELTA_XY_OFFSET    28
#define WARP_ARB_DELTA_YX_OFFSET    32
#define WARP_ARB_DELTA_YY_OFFSET    36

#define WARP_MAX_DIM                3840

enum dct_warp_algorithm_type{
    DCT_ABSOLUTE_32BPP = 1,
    DCT_DELTA_32BPP = 2,
    DCT_DELTA_16BPP = 3,
    DCT_DELTA_8BPP = 4,
    DCT_DELTADELTA_32BPP = 5,
    DCT_DELTADELTA_16BPP = 6,
    DCT_DELTADELTA_8BPP = 7,
    DCT_DELTADELTA_4BPP = 8,
};
#if !defined(INTEGRITY)
static int g2d_read_dct_header(FILE *fp, unsigned int *file_size, struct g2d_warp_coordinates *coord)
{
    unsigned char *pbuf = NULL;
    unsigned int header_size = 0;
    unsigned char file_version = 0;
    unsigned int data_size = 0;
    unsigned int width, height;
    enum g2d_warp_map_format map_format;
    unsigned int bpp;
    unsigned int arb_start_x, arb_start_y;
    unsigned int arb_delta_xx, arb_delta_xy, arb_delta_yx, arb_delta_yy;
    int ret = 0;

    if (!fp || !file_size || *file_size < WARP_HEADER_WIDTH || *file_size < WARP_VERSION_1_HEADER_SZIE) {
        ret = -1;
        goto exit;
    }

    /* check header size */
    if (fread(&header_size, 1, WARP_HEADER_WIDTH, fp) != WARP_HEADER_WIDTH) {
        ret = -1;
        goto exit;
    }

    if (!header_size || *file_size < header_size) {
        ret = -1;
        goto exit;
    }

    /* check file version */
    if (fread(&file_version, 1, WARP_FILE_VERSION_WIDTH, fp) != WARP_FILE_VERSION_WIDTH) {
        ret = -1;
        goto exit;
    }
    if (file_version == 1) {
        /* The header size is fixed for file version 1 */
        if (header_size != WARP_VERSION_1_HEADER_SZIE) {
            ret = -1;
            goto exit;
        }
    } else {
        if (header_size < WARP_VERSION_1_HEADER_SZIE) {
            ret = -1;
            goto exit;
        }
    }

    pbuf = (uint8_t*)malloc(header_size);
    if (!pbuf) {
        g2d_printf("%s: Failed to allocate dct_header buffer!\n", __FUNCTION__);
        ret = -1;
        goto exit;
    }

    if (fread(pbuf + WARP_ALOGITHMS_OFFSET, 1,
        header_size - WARP_ALOGITHMS_OFFSET, fp) !=
        header_size - WARP_ALOGITHMS_OFFSET) {
        ret = -1;
        goto exit;
    }

    switch (pbuf[WARP_ALOGITHMS_OFFSET]) {
        case DCT_ABSOLUTE_32BPP:
            map_format = G2D_WARP_MAP_PNT;
            bpp = 32;
            break;
        case DCT_DELTA_32BPP:
            map_format = G2D_WARP_MAP_DPNT;
            bpp = 32;
            break;
        case DCT_DELTA_16BPP:
            map_format = G2D_WARP_MAP_DPNT;
            bpp = 16;
            break;
        case DCT_DELTA_8BPP:
            map_format = G2D_WARP_MAP_DPNT;
            bpp = 8;
            break;
        case DCT_DELTADELTA_32BPP:
            map_format = G2D_WARP_MAP_DDPNT;
            bpp = 32;
            break;
        case DCT_DELTADELTA_16BPP:
            map_format = G2D_WARP_MAP_DDPNT;
            bpp = 16;
            break;
        case DCT_DELTADELTA_8BPP:
            map_format = G2D_WARP_MAP_DDPNT;
            bpp = 8;
            break;
        case DCT_DELTADELTA_4BPP:
            map_format = G2D_WARP_MAP_DDPNT;
            bpp = 4;
            break;
        default:
            ret = -1;
            goto exit;
    }

    width = *((uint32_t*)(pbuf + WARP_WIDTH_OFFSET));
    height = *((uint32_t*)(pbuf + WARP_HEIGHT_OFFSET));
    if (!width || !height || width > WARP_MAX_DIM || height > WARP_MAX_DIM) {
        ret = -1;
        goto exit;
    }
    data_size = width * height * bpp / 8;
    if ((data_size + header_size) != *file_size) {
            ret = -1;
            goto exit;
    }

    switch (map_format) {
        case G2D_WARP_MAP_PNT:
            arb_start_x=arb_start_y = 0;
            arb_delta_xx=arb_delta_xy=arb_delta_yx=arb_delta_yy = 0;
            break;
        case G2D_WARP_MAP_DPNT:
            arb_start_x = *((uint32_t*)(pbuf + WARP_ARB_START_X_OFFSET));
            arb_start_y = *((uint32_t*)(pbuf + WARP_ARB_START_Y_OFFSET));
            arb_delta_xx=arb_delta_xy=arb_delta_yx=arb_delta_yy = 0;
            break;
        case G2D_WARP_MAP_DDPNT:
            arb_start_x = *((uint32_t*)(pbuf + WARP_ARB_START_X_OFFSET));
            arb_start_y = *((uint32_t*)(pbuf + WARP_ARB_START_Y_OFFSET));
            arb_delta_xx = *((uint32_t*)(pbuf + WARP_ARB_DELTA_XX_OFFSET));
            arb_delta_xy = *((uint32_t*)(pbuf + WARP_ARB_DELTA_XY_OFFSET));
            arb_delta_yx = *((uint32_t*)(pbuf + WARP_ARB_DELTA_YX_OFFSET));
            arb_delta_yy = *((uint32_t*)(pbuf + WARP_ARB_DELTA_YY_OFFSET));
            break;
        default:
            ret = -1;
            goto exit;
    }

    *file_size = data_size;
    coord->width = width;
    coord->height = height;
    coord->format = map_format;
    coord->bpp = bpp;
    coord->arb_start_x = arb_start_x;
    coord->arb_start_y = arb_start_y;
    coord->arb_delta_xx = arb_delta_xx;
    coord->arb_delta_xy = arb_delta_xy;
    coord->arb_delta_yx = arb_delta_yx;
    coord->arb_delta_yy = arb_delta_yy;

exit:
    if (pbuf)
        free(pbuf);

    return ret;
}
#endif

int g2d_get_warp_coordinates_from_dct_file(void *handle, const char *file_name,
        struct g2d_buf *coord_buf, struct g2d_warp_coordinates *coord)
{
#if defined(INTEGRITY)
    /* No default filesystem available on GHS */
    g2d_printf("Function g2d_get_warp_coordinates_from_dct_file() is not supported on GHS!\n");
    return -1;
#else
    FILE *fp;
    unsigned int size = 0;
    int ret = 0;
    (void) handle;

    if (!file_name) {
        g2d_printf("Invalid file path for DCT Tool binary!\n");
        return -1;
    }
    if (!coord_buf) {
        g2d_printf("Invalid pointer for g2d_buf!\n");
        return -1;
    }
    if (coord_buf->buf_vaddr == NULL) {
        g2d_printf("Invalid g2d_buf!\n");
        return -1;
    }
    if (!coord) {
        g2d_printf("Invalid pointer for g2d_warp_coordinates!\n");
        return -1;
    }

    fp = fopen (file_name, "rb");
    if (fp == NULL) {
        g2d_printf("Can't open DCT Tool binary, file name: %s!\n", file_name);
        ret = -1;
        goto exit;
    }

    ret = fseek(fp, 0, SEEK_END);
    if (ret)
        goto exit;

    size = ftell(fp);
    if (size == 0) {
        g2d_printf("Empty DCT Tool binary!\n");
        ret = -1;
        goto exit;
    }

    ret = fseek(fp, 0, SEEK_SET);
    if (ret)
        goto exit;

    /* read dct binary header data */
    ret = g2d_read_dct_header(fp, &size, coord);
    if (ret) {
        g2d_printf("Invalid DCT Tool binary!\n");
        fseek(fp, 0, SEEK_SET);
        goto exit;
    }

    if (coord_buf->buf_size < (int)size) {
        g2d_printf("Insufficient coordinates buffer size!\n");
        ret = -1;
        goto exit;
    }

    coord->addr = coord_buf->buf_paddr;

    if (fread(coord_buf->buf_vaddr, 1, size, fp) != size) {
        ret = -1;
        goto exit;
    }

exit:
    if (fp)
        fclose(fp);

    return ret;
#endif
}
