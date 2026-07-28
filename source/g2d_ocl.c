/*
 * Copyright 2020-2023 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#if ENABLE_OPENCL_CONVERSION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "g2d.h"
#include "g2dExt.h"
#include "g2d_macros.h"
#include <CL/cl.h>
#include <CL/cl_ext.h>
#ifndef CL_MEM_USE_UNCACHED_HOST_MEMORY_VIV
#include <CL/cl_ext_viv.h>
#endif
#if defined(LINUX) || defined(__QNX__)
#include <pthread.h>
#endif

#define CL_ERROR !CL_SUCCESS

struct opencl_context
{
    char *src;
    size_t size;

    cl_platform_id  platform_id;
    cl_device_id  device_id;
    cl_context  context;
    cl_command_queue cq;
    cl_program  program;
    cl_kernel  kernel_read_row;
    cl_kernel  kernel_10_to_8;
    cl_kernel  kernel_yuyv_to_nv12;
    cl_kernel  kernel_yuyv_to_nv21;
};

//static cl_int LoadKernelSource (char *filename, kernel_src_str *kernel);
static cl_int BuildProgram (cl_program *program, cl_device_id *device_id, cl_context context,  char *kernel_string);
static cl_int Init (cl_platform_id *platform_id, cl_device_id *device_id, cl_context *context, cl_command_queue *cq);
//static cl_int LoadKernelSource (char *kernel_string, kernel_src_str *kernel_src);
static int CreateKernel (cl_program program, cl_kernel *kernel, char *kernel_name);

#ifdef DEBUG_INFO
typedef struct {
  char deviceName[10240];
  char driverVersion[10240];

  uint numCUs;
  uint maxWGSize;
  ulong maxAllocSize;
  ulong maxGlobalSize;
  uint maxClockFreq;

  bool halfSupported;
  bool doubleSupported;
  cl_device_type  deviceType;

  // Test specific options
  int gloalBWIters;
  int computeWgsPerCU;
  int computeIters;
  int transferBWIters;
  int kernelLatencyIters;
}device_info_t;
static device_info_t devInfo;
device_info_t PrintInfo (cl_platform_id platform_id, cl_device_id device_id);
float GetElapsedTime_ms (std::chrono::high_resolution_clock::time_point tick, std::chrono::high_resolution_clock::time_point tock);
std::chrono::high_resolution_clock::time_point StartTimer (void);
std::chrono::high_resolution_clock::time_point StopTimer (void);
#endif

char  g_tile2linear_kernel []=
"#pragma unroll 		\n"
"__kernel void convert_10_to_8_bits (__global unsigned char *buf_base, 		\n"
"                                   __global unsigned char *pbuffer, 		\n"
"                                   int nDstStride, int stride, int vtile)	\n"
"{   \n"
"    int x = get_global_id(0);\n"
"    int y = get_global_id(1);\n"
"\n"
"    int dy = vtile*128;\n"
"    int sy = dy + y;\n"
"    {\n"
"        int sx = x * 5;\n"
"        uchar *outbuf = pbuffer + sy * nDstStride + x * 4;\n"
"        uchar *pbuf = buf_base + (sy >> 7) * stride + ((sy & 127) << 3) + ((sx >> 3) << 10);\n"
"        int j_in_src = sx & 7;\n"
"        uchar8 input_bytes = vload8(0, pbuf + j_in_src);\n"
"\n"
"        if (j_in_src > 3)\n"
"        {\n"
"            uchar4 temp_bytes = vload4(0, pbuf + 1024);\n"
"\n"
"            vstore3(input_bytes.s123, 0, outbuf);\n"
"            vstore4(temp_bytes, 0, outbuf+7-j_in_src);\n"
"\n"
"            input_bytes.s1234 = vload4(0, outbuf);\n"
"        }\n"
"\n"
"        uint4 shift = {0,10,20,30};\n"
"        unsigned int bit_pos = x * 40;\n"
"        shift = (shift + bit_pos) & 7;\n"
"\n"
"        uchar4 output_bytes = input_bytes.s0123 << shift;\n"
"        uint4  temp_output = convert_uint4(input_bytes.s1234);\n"
"        output_bytes |= convert_uchar4(temp_output >> (8 - shift));\n"
"\n"
"        vstore4(output_bytes, 0, outbuf);\n"
"    }\n"
"}\n"
"\n"
"__kernel void read_row_of_tiles (__global unsigned char *buf_base,\n"
"                                 __global unsigned char *pbuffer,\n"
"                                 int nDstStride, int stride, int vtile)\n"
"{\n"
"    int x = get_global_id(0);\n"
"    int y = get_global_id(1);\n"
"\n"
"    int sy = vtile*128 + y;\n"
"    {\n"
"        int base_offset = (sy >> 7) * stride + x * 1024 + (sy & 127) * 8;\n"
"        int buf_offset = (sy * nDstStride) + (x * 8);\n"
"\n"
"        uchar8 bytes = vload8(0, buf_base + base_offset);\n"
"        vstore8(bytes, 0, pbuffer + buf_offset);\n"
"    }\n"
"}\n"
"__kernel void convert_yuyv_to_nv12 (__global unsigned char *buf_base,\n"
"                                    __global unsigned char *buf_luma,\n"
"                                    __global unsigned char *buf_chroma,\n"
"                                    int nDstStride, int stride, int vtile)\n"
"{\n"
"    int x = get_global_id(0);\n"
"    int y = get_global_id(1);\n"
"\n"
"    int sy = vtile*128 + y;\n"
"    {\n"
"        uchar *pbuf = buf_base + x * 16 + stride * sy;\n"
"        uchar16 yuyv = vload16(0, pbuf);\n"
"\n"
"        uchar8 y8 = yuyv.s02468ace;\n"
"        vstore8(y8, 0, buf_luma + x * 8 + nDstStride * sy);\n"
"\n"
"        if (sy & 1)\n"
"        {\n"
"            uchar8 uv8 = yuyv.s13579bdf;\n"
"            yuyv = vload16(0, pbuf - stride);\n"
"\n"
"            uv8 = convert_uchar8((convert_ushort8(uv8) + convert_ushort8(yuyv.s13579bdf)) >> 1);\n"
"            vstore8(uv8, 0, buf_chroma + x * 8 + nDstStride * (sy >> 1));\n"
"        }\n"
"    }\n"
"}\n"
"__kernel void convert_yuyv_to_nv21 (__global unsigned char *buf_base,\n"
"                                    __global unsigned char *buf_luma,\n"
"                                    __global unsigned char *buf_chroma,\n"
"                                    int nDstStride, int stride, int vtile)\n"
"{\n"
"    int x = get_global_id(0);\n"
"    int y = get_global_id(1);\n"
"\n"
"    int sy = vtile*128 + y;\n"
"    {\n"
"        uchar *pbuf = buf_base + x * 16 + stride * sy;\n"
"        uchar16 yuyv = vload16(0, pbuf);\n"
"\n"
"        uchar8 y8 = yuyv.s02468ace;\n"
"        vstore8(y8, 0, buf_luma + x * 8 + nDstStride * sy);\n"
"\n"
"        if (sy & 1)\n"
"        {\n"
"            uchar8 uv8 = yuyv.s3175b9fd;\n"
"            yuyv = vload16(0, pbuf - stride);\n"
"\n"
"            uv8 = convert_uchar8((convert_ushort8(uv8) + convert_ushort8(yuyv.s3175b9fd)) >> 1);\n"
"            vstore8(uv8, 0, buf_chroma + x * 8 + nDstStride * (sy >> 1));\n"
"        }\n"
"    }\n"
"}\n";

int g2d_init_opencl(void **context)
{
    cl_int ret;

    if (!context)
    {
        g2d_printf("%s NULL context pointer\n", __FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    struct opencl_context *ocl_context = (struct opencl_context *)malloc(sizeof(struct opencl_context));
    if (!ocl_context)
    {
        g2d_printf("%sFailed to allocate opencl context\n",__FUNCTION__);
        return G2D_STATUS_FAIL;
    }

    memset(ocl_context, 0, sizeof(struct opencl_context));

 //prepare opencl
    ret = Init (&ocl_context->platform_id, &ocl_context->device_id, &ocl_context->context, &ocl_context->cq);
    if (ret != CL_SUCCESS) 
    {
        g2d_printf("%sFailed Initializing OpenCL\n",__FUNCTION__);
        free(ocl_context);
        return G2D_STATUS_FAIL;
    }
 
    ret = BuildProgram (&ocl_context->program, &ocl_context->device_id, ocl_context->context, g_tile2linear_kernel);
    if (ret != CL_SUCCESS) 
    {
        g2d_printf ("%s Failed Building kernel\n",__FUNCTION__);
        free(ocl_context);
        return G2D_STATUS_FAIL;
    }

    if(CreateKernel (ocl_context->program, &ocl_context->kernel_read_row, (char *) "read_row_of_tiles"))
    {
        g2d_printf ("%sFailed creating kernel_read_row\n",__FUNCTION__);
        free(ocl_context);
        return G2D_STATUS_FAIL;
    }

    if(CreateKernel (ocl_context->program, &ocl_context->kernel_10_to_8, (char *) "convert_10_to_8_bits"))
    {
        g2d_printf ("%sFailed creating kernel_10_to_8\n",__FUNCTION__);
        free(ocl_context);
        return G2D_STATUS_FAIL;
    }

    if(CreateKernel (ocl_context->program, &ocl_context->kernel_yuyv_to_nv12, (char *) "convert_yuyv_to_nv12"))
    {
        g2d_printf ("%sFailed creating kernel_yuyv_to_nv12\n",__FUNCTION__);
        free(ocl_context);
        return G2D_STATUS_FAIL;
    }

    if(CreateKernel (ocl_context->program, &ocl_context->kernel_yuyv_to_nv21, (char *) "convert_yuyv_to_nv21"))
    {
        g2d_printf ("%sFailed creating kernel_yuyv_to_nv21\n",__FUNCTION__);
        free(ocl_context);
        return G2D_STATUS_FAIL;
    }

    *context = ocl_context;

    return G2D_STATUS_OK;
}

int g2d_opencl_conversion(void *context, struct g2d_surfaceEx *srcEx, struct g2d_surfaceEx *dstEx)
{
   int status = G2D_STATUS_OK;
   unsigned int vtile = 0;
   unsigned int  nDstStride, nPicHeight, nStride;
   unsigned int h_tiles, v_tiles;
   int size1, size2, uDstLumaSize;
   size_t global2d[2];
   size_t local2d [2];
   cl_int ret;
   void *data;

   struct g2d_surface *src = (struct g2d_surface *)srcEx;
   struct g2d_surface *dst = (struct g2d_surface *)dstEx;

   cl_mem mem_base_luma = NULL;
   cl_mem mem_base_chroma = NULL;
   cl_mem mem_pbuffer_luma = NULL;
   cl_mem mem_pbuffer_chroma = NULL;
   cl_kernel g2d_opencl_kernel = NULL;

   struct opencl_context *ocl_context = (struct opencl_context *)context;

   if (!ocl_context)
   {
       g2d_printf ("%s invalid opencl context \n", __FUNCTION__);
       return G2D_STATUS_FAIL;
   }

   nDstStride = dst->stride;
   nPicHeight= dst->height;
   nStride = src->stride;

   if (srcEx->tiling & (G2D_AMPHION_TILED | G2D_AMPHION_TILED_10BIT))
   {
       if (src->format != G2D_NV12)
       {
            g2d_printf ("%s tile2linear does not support input format %d \n", __FUNCTION__, src->format);
            return G2D_STATUS_FAIL;
       }

       if (dst->format != G2D_NV12)
       {
            g2d_printf ("%s tile2linear does not support output format %d \n", __FUNCTION__, dst->format);
            return G2D_STATUS_FAIL;
       }

       if (dstEx->tiling != G2D_LINEAR)
       {
            g2d_printf ("%s tile2linear does not support output tiling format %d \n", __FUNCTION__, dstEx->tiling);
            return G2D_STATUS_FAIL;
       }
   }
   else if (srcEx->tiling == G2D_LINEAR && dstEx->tiling == G2D_LINEAR)
   {
       if (src->format != G2D_YUYV)
       {
            g2d_printf ("%s opencl conversion does not support input format %d \n", __FUNCTION__, src->format);
            return G2D_STATUS_FAIL;
       }

       if (dst->format != G2D_NV12 && dst->format != G2D_NV21)
       {
            g2d_printf ("%s opencl conversion does not support output format %d \n", __FUNCTION__, dst->format);
            return G2D_STATUS_FAIL;
       }

       nStride = nStride << 1;
   }
   else
   {
       g2d_printf ("%s unsupported conversion src format %d tiling %d, dst tiling %d \n", __FUNCTION__, src->format, srcEx->tiling, dstEx->tiling);
   }

   if (srcEx->tiling == G2D_AMPHION_TILED_10BIT)
   {
       h_tiles = (nDstStride + 3) / 4;
   }
   else
   {
       h_tiles = (nDstStride + 7) / 8;
   }

   size1 = nStride * nPicHeight;  //luma src data size
   size2 = size1 / 2;   //chroma src data size
   uDstLumaSize= nDstStride * nPicHeight;

   data = (void*)(unsigned long)(unsigned int)src->planes[0];
   mem_base_luma= clCreateBuffer (ocl_context->context, CL_MEM_USE_HOST_PHYSICAL_ADDR_VIV | CL_MEM_USE_UNCACHED_HOST_MEMORY_VIV | CL_MEM_READ_ONLY, size1, data, &ret);
   if (ret != CL_SUCCESS)
   {
        g2d_printf ("%s Failed to Allocate mem_base_luma buffer\n",__FUNCTION__);
        status = G2D_STATUS_FAIL;
        goto exit;
   }

   if (src->format != G2D_YUYV)
   {
       data = (void*)(unsigned long)(unsigned int)src->planes[1];
       mem_base_chroma= clCreateBuffer (ocl_context->context, CL_MEM_USE_HOST_PHYSICAL_ADDR_VIV | CL_MEM_USE_UNCACHED_HOST_MEMORY_VIV | CL_MEM_READ_ONLY, size2, data, &ret);
       if (ret != CL_SUCCESS)
       {
           g2d_printf ("%s Failed to Allocate mem_base_chroma buffer\n",__FUNCTION__);
           status = G2D_STATUS_FAIL;
           goto exit;
       }
   }

   data = (void*)(unsigned long)(unsigned int)dst->planes[0];
   mem_pbuffer_luma= clCreateBuffer (ocl_context->context, CL_MEM_USE_HOST_PHYSICAL_ADDR_VIV | CL_MEM_USE_UNCACHED_HOST_MEMORY_VIV | CL_MEM_READ_WRITE, uDstLumaSize , data, &ret);
   if (ret != CL_SUCCESS)
   {
        g2d_printf ("%s Failed to Allocate mem_output buffer\n", __FUNCTION__);
        status = G2D_STATUS_FAIL;
        goto exit;
   }

   data = (void*)(unsigned long)(unsigned int)dst->planes[1];
   mem_pbuffer_chroma=clCreateBuffer (ocl_context->context, CL_MEM_USE_HOST_PHYSICAL_ADDR_VIV | CL_MEM_USE_UNCACHED_HOST_MEMORY_VIV | CL_MEM_READ_WRITE, uDstLumaSize/2, data, &ret);
   if (ret != CL_SUCCESS)
   {
        g2d_printf ("%s Failed to Allocate mem_output buffer\n", __FUNCTION__);
        status = G2D_STATUS_FAIL;
        goto exit;
   }

   v_tiles = nPicHeight/128;

   global2d[0] = h_tiles;
   global2d[1] = v_tiles*128;

   local2d [0] = 8;
   /*global_work_size needs to be multiple of local_work_size*/
   while ((local2d [0] > 0) && (global2d[0] % local2d [0]))
   {
     local2d [0] >>= 1;
   }
   local2d [1] = 128;

   if (srcEx->tiling == G2D_AMPHION_TILED_10BIT)
   {
       g2d_opencl_kernel = ocl_context->kernel_10_to_8;
   }
   else if (srcEx->tiling == G2D_AMPHION_TILED)
   {
       g2d_opencl_kernel = ocl_context->kernel_read_row;
   }
   else
   {
       if (dst->format == G2D_NV12)
       {
           g2d_opencl_kernel = ocl_context->kernel_yuyv_to_nv12;
       }
       else
       {
           g2d_opencl_kernel = ocl_context->kernel_yuyv_to_nv21;
       }

       clSetKernelArg(g2d_opencl_kernel, 0, sizeof(cl_mem), &mem_base_luma);
       clSetKernelArg(g2d_opencl_kernel, 1, sizeof(cl_mem), &mem_pbuffer_luma);
       clSetKernelArg(g2d_opencl_kernel, 2, sizeof(cl_mem), &mem_pbuffer_chroma);
       clSetKernelArg(g2d_opencl_kernel, 3, sizeof(int), &nDstStride);
       clSetKernelArg(g2d_opencl_kernel, 4, sizeof(int), &nStride);

       if (v_tiles > 0)
       {
           clSetKernelArg(g2d_opencl_kernel, 5, sizeof(int), &vtile);
           clEnqueueNDRangeKernel(ocl_context->cq, g2d_opencl_kernel, 2, NULL, global2d, local2d, 0, NULL, NULL);
       }

       if (nPicHeight > v_tiles * 128)
       {
           global2d[1] = local2d[1] = nPicHeight - v_tiles * 128;
           clSetKernelArg(g2d_opencl_kernel, 5, sizeof(int), &v_tiles);
           clEnqueueNDRangeKernel(ocl_context->cq, g2d_opencl_kernel, 2, NULL, global2d, local2d, 0, NULL, NULL);
       }

       clFlush (ocl_context->cq);

       goto exit;
   }

   nStride = nStride * 128;

   clSetKernelArg(g2d_opencl_kernel, 0, sizeof(cl_mem), &mem_base_luma);
   clSetKernelArg(g2d_opencl_kernel, 1, sizeof(cl_mem), &mem_pbuffer_luma);

   clSetKernelArg(g2d_opencl_kernel, 2, sizeof(int), &nDstStride);
   clSetKernelArg(g2d_opencl_kernel, 3, sizeof(int), &nStride);

   if (v_tiles > 0)
   {
       clSetKernelArg(g2d_opencl_kernel, 4, sizeof(int), &vtile);
       clEnqueueNDRangeKernel(ocl_context->cq, g2d_opencl_kernel, 2, NULL, global2d, local2d, 0, NULL, NULL);
   }

   if (nPicHeight > v_tiles * 128)
   {
       global2d[1] = local2d[1] = nPicHeight - v_tiles * 128;
       clSetKernelArg(g2d_opencl_kernel, 4, sizeof(int), &v_tiles);
       clEnqueueNDRangeKernel(ocl_context->cq, g2d_opencl_kernel, 2, NULL, global2d, local2d, 0, NULL, NULL);
   }

   v_tiles = nPicHeight/2/128;
   global2d[1] = v_tiles*128;
   local2d[1] = 128;

   clSetKernelArg(g2d_opencl_kernel, 0, sizeof(cl_mem), &mem_base_chroma);
   clSetKernelArg(g2d_opencl_kernel, 1, sizeof(cl_mem), &mem_pbuffer_chroma);

   if (v_tiles > 0)
   {
       clSetKernelArg(g2d_opencl_kernel, 4, sizeof(int), &vtile);
       clEnqueueNDRangeKernel(ocl_context->cq, g2d_opencl_kernel, 2, NULL, global2d, local2d, 0, NULL, NULL);
   }

   if (nPicHeight/2 > v_tiles * 128)
   {
       global2d[1] = local2d[1] = nPicHeight/2 - v_tiles * 128;
       clSetKernelArg(g2d_opencl_kernel, 4, sizeof(int), &v_tiles);
       clEnqueueNDRangeKernel(ocl_context->cq, g2d_opencl_kernel, 2, NULL, global2d, local2d, 0, NULL, NULL);
   }

   clFlush (ocl_context->cq);

exit:
   if (mem_base_luma)
       clReleaseMemObject (mem_base_luma);

   if (mem_base_chroma)
       clReleaseMemObject (mem_base_chroma);

   if (mem_pbuffer_luma)
       clReleaseMemObject (mem_pbuffer_luma);

   if (mem_pbuffer_chroma)
       clReleaseMemObject (mem_pbuffer_chroma);

   return status;
}

int g2d_sync_opencl(void *context)
{
   struct opencl_context *ocl_context = (struct opencl_context *)context;

   if (!ocl_context)
   {
       g2d_printf ("%s invalid opencl context \n", __FUNCTION__);
       return G2D_STATUS_FAIL;
   }

   clFinish (ocl_context->cq);

   return G2D_STATUS_OK;
}

int g2d_close_opencl(void *context)
{
   struct opencl_context *ocl_context = (struct opencl_context *)context;

   if (!ocl_context)
   {
       g2d_printf ("%s invalid opencl context \n", __FUNCTION__);
       return G2D_STATUS_FAIL;
   }

   clFinish (ocl_context->cq);

   clReleaseKernel (ocl_context->kernel_yuyv_to_nv21);
   clReleaseKernel (ocl_context->kernel_yuyv_to_nv12);
   clReleaseKernel (ocl_context->kernel_read_row);
   clReleaseKernel (ocl_context->kernel_10_to_8);
   clReleaseProgram(ocl_context->program);
   clReleaseCommandQueue(ocl_context->cq);
   clReleaseContext(ocl_context->context);

   ocl_context->kernel_yuyv_to_nv21 = NULL;
   ocl_context->kernel_yuyv_to_nv12 = NULL;
   ocl_context->kernel_read_row = NULL;
   ocl_context->kernel_10_to_8 = NULL;
   ocl_context->program = NULL;
   ocl_context->cq = NULL;
   ocl_context->context = NULL;

   free(ocl_context);
   return G2D_STATUS_OK;
}

static cl_int Init (cl_platform_id *platform_id, cl_device_id *device_id, cl_context *context, cl_command_queue *cq)
{
    cl_uint  platforms, devices;
    cl_int error;
 
    error = clGetPlatformIDs (1, platform_id, &platforms);
    if (error != CL_SUCCESS) 
     return CL_ERROR;
 
    error = clGetDeviceIDs ((* platform_id), CL_DEVICE_TYPE_GPU, 1, device_id, &devices);
    if (error != CL_SUCCESS) 
     return CL_ERROR;
 
    cl_context_properties properties[] = {CL_CONTEXT_PLATFORM, (cl_context_properties)(* platform_id), 0};
 
    (* context) = clCreateContext (properties, 1, device_id, NULL, NULL, &error);
 
    if (error != CL_SUCCESS) 
     return CL_ERROR;
 
    (* cq) = clCreateCommandQueue ((* context), (* device_id), 0, &error);
    if (error != CL_SUCCESS) 
    return CL_ERROR;

    return CL_SUCCESS;
}

static unsigned char *read_bin(const char *src_file_name,int *pu4_length)
{

    FILE *fp;
    int err;
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    static int size;
    static unsigned char *src = NULL;

    pthread_mutex_lock(&mutex);
    if(NULL != src)
    {
        *pu4_length = size;
        pthread_mutex_unlock(&mutex);
        return src;
    }

    fp = fopen(src_file_name, "rb");
    if(fp == NULL)
    {
        printf("No g2d kernel cache file %s\n", src_file_name);
        goto OnError;
    }

    err = fseek(fp, 0, SEEK_END);
    if(err != 0)
    {
        printf("Error seeking to end of file\n");
        goto OnError;
    }

    size = ftell(fp);
    if(size < 0)
    {
        printf("Error getting file position\n");
        goto OnError;
    }

    err = fseek(fp, 0, SEEK_SET);
    if(err != 0)
    {
        printf("Error seeking to start of file\n");
        goto OnError;
    }

    src = (unsigned char *)malloc(size);
    if(src == NULL)
    {
        printf("Error allocating %d bytes for the program source\n", size+1);
        goto OnError;
    }

    err = fread(src, 1, size, fp);
    if(err != size)
    {
        printf("only read %d bytes\n", err);
        free(src);
        src = NULL;
        goto OnError;
    }
    *pu4_length = size;
    fclose(fp);
    pthread_mutex_unlock(&mutex);

    return src;

OnError:
    if(NULL != fp)
    {
        fclose(fp);
    }
    pthread_mutex_unlock(&mutex);

    return NULL;
}

static cl_int BuildProgram (cl_program *program, cl_device_id *device_id, cl_context context, char *kernel_string)
{
    cl_int error = CL_SUCCESS;
    size_t size = strlen(kernel_string);
    unsigned char *source_binary;
    int length_binary;
    cl_int binary_status;
    FILE *fp_binary;
#if defined(ANDROID)
    const char *fullFileName = "/data/vendor/.opencl-g2d-bin/g2d_opencl_kernel.bin";
#else
    const char *fullFileName = "/tmp/g2d_opencl_kernel.bin";
#endif

    source_binary = read_bin(fullFileName, &length_binary);
    if(NULL == source_binary)
    {
        printf("Building g2d kernel ... ");
        (* program) = clCreateProgramWithSource (context,
                            1, (const char **)&kernel_string, &size, &error);
        if (error != CL_SUCCESS)
        {
            g2d_printf ("%s  error %d createProgramWithSource failed %8s",
                    __FUNCTION__, error, kernel_string);
            return CL_ERROR;
        }
    }
    else
    {
        (* program) = clCreateProgramWithBinary (context, 1, device_id,
                            (size_t*)&length_binary, (const unsigned char **)&source_binary,
                            &binary_status, &error);

        if (error != CL_SUCCESS)
        {
            g2d_printf ("%s  error %d createProgramWithBinary failed ",
                    __FUNCTION__, error);
            return CL_ERROR;
        }
    }
 
    error = clBuildProgram ((* program), 1, device_id, "", NULL, NULL);
    if (error < 0)
    {
        clGetProgramBuildInfo((* program), (* device_id), CL_PROGRAM_BUILD_LOG, size, kernel_string, NULL);
        g2d_printf ("%s  Failed  error %d \n %s \n  ", __FUNCTION__, error, kernel_string);
        return error;
    }

    /* if no kernel bianry file, store it*/
    if(NULL == source_binary)
    {
        char *build_binary;
        size_t build_binary_size = 0;
        size_t returned_binary_size = 0;

        error = clGetProgramInfo((* program),
                                  CL_PROGRAM_BINARY_SIZES,
                                  sizeof(size_t),
                                  &build_binary_size,
                                  NULL);
        if(error != CL_SUCCESS)
        {
            printf("clGetProgramInfo failed\n");
            exit(-1);
        }

        printf("buildBinarySize = %zu\n", build_binary_size);

        build_binary = (char*)malloc(build_binary_size);
        if(build_binary == NULL)
        {
            perror("malloc");
            exit(-1);
        }

        error = clGetProgramInfo((* program),
                                  CL_PROGRAM_BINARIES,
                                  build_binary_size,
                                  &build_binary,
                                  &returned_binary_size);

        if(error != CL_SUCCESS)
        {
            printf("clGetProgramInfo failed\n");
            free(build_binary);
            exit(-1);
        }

        fp_binary = fopen(fullFileName, "wb");
        if(fp_binary != NULL)
        {
            fwrite(build_binary, 1, build_binary_size, fp_binary);
            fclose(fp_binary);
        }
        else
        {
            printf("file open FAILED\n");
        }

        free(build_binary);
    }

    return error;
}

static int CreateKernel (cl_program program, cl_kernel *kernel, char *kernel_name)
{
    cl_int ret; 
    *kernel = clCreateKernel (program, kernel_name, &ret);
     
    if (ret != CL_SUCCESS) 
    {
      g2d_printf ("%s failed to create %s:  %d\n", __FUNCTION__, kernel_name,  ret);
      return -1;
    }
    return 0;
}

#ifdef DEBUG_INFO
#define MIN(X, Y)       \
  (X < Y)? X: Y;
static device_info_t PrintInfo (cl_platform_id platform_id, cl_device_id device_id)
{

   char buffer[10240];
    cl_ulong i;
    cl_int ret;
    cl_device_type devType;
    
    device_info_t devInfo;
    
    printf ("\n-=-=-=- Platform Information -=-=-=-\n\n");
  
    clGetPlatformInfo (platform_id, CL_PLATFORM_NAME, 10240, buffer, NULL);
    printf ("Platform Name: %s\n", buffer);

    clGetPlatformInfo (platform_id, CL_PLATFORM_PROFILE, 10240, buffer, NULL);
    printf ("Platform Profile: %s\n", buffer);
 
    clGetPlatformInfo (platform_id, CL_PLATFORM_VERSION, 10240, buffer, NULL);
    printf ("Platform Version: %s\n", buffer);
 
    clGetPlatformInfo (platform_id, CL_PLATFORM_VENDOR, 10240, buffer, NULL);
    printf ("Platform Vendor: %s\n", buffer);
 
    printf ("\n-=-=-=- Device Information -=-=-=-\n\n");
    ret = clGetDeviceInfo( device_id, CL_DEVICE_NAME, 10240, devInfo.deviceName, NULL);
    printf ("Device Name: %s\n", devInfo.deviceName);

    ret = clGetDeviceInfo( device_id, CL_DRIVER_VERSION, 10240, devInfo.driverVersion, NULL);
    printf ("Driver Version: %s\n", devInfo.driverVersion);
    
    ret = clGetDeviceInfo (device_id, CL_DEVICE_PROFILE, 10240, buffer, NULL);
    printf ("Device Profile: %s\n", buffer);

    ret = clGetDeviceInfo (device_id, CL_DEVICE_VERSION, 10240, buffer, NULL);
    printf ("Device Version: %s\n", buffer);

    ret = clGetDeviceInfo (device_id, CL_DEVICE_VENDOR, 10240, buffer, NULL);
    printf ("Device Vendor: %s\n", buffer);
    
    ret = clGetDeviceInfo (device_id, CL_DEVICE_MAX_WORK_ITEM_DIMENSIONS, sizeof (cl_uint), &i, NULL);
    printf ("Device Max Work Item Dimensions: %u\n", i);

    ret = clGetDeviceInfo (device_id, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof (cl_uint), &i, NULL);
    printf ("Device Max Work Compute Units: %u\n", i);
    devInfo.numCUs = i;

    size_t v[3];
    ret = clGetDeviceInfo (device_id, CL_DEVICE_MAX_WORK_ITEM_SIZES, sizeof (size_t) * 3, v, NULL);
    printf ("Device Max Work Item Size: %u\n", v[0]);
    devInfo.maxWGSize = v[0];
    #define MAX_WG_SIZE 256
    devInfo.maxWGSize = MIN(devInfo.maxWGSize, MAX_WG_SIZE);
    
    ret = clGetDeviceInfo (device_id, CL_DEVICE_MAX_WORK_GROUP_SIZE, sizeof (size_t), &i, NULL);
    printf ("Device Max Work Group Size: %u\n", i);
    
    ret = clGetDeviceInfo(device_id, CL_DEVICE_MAX_MEM_ALLOC_SIZE, sizeof (cl_ulong), &i, NULL);
    printf ("Device Max Memory Allocation: %lu\n", i);
    devInfo.maxAllocSize = i;

    ret = clGetDeviceInfo(device_id, CL_DEVICE_GLOBAL_MEM_SIZE, sizeof (cl_ulong), &i, NULL);
    printf ("Device Global Memory Size: %lu\n", i);
    devInfo.maxGlobalSize = i;
   
    ret = clGetDeviceInfo(device_id, CL_DEVICE_MAX_CLOCK_FREQUENCY, sizeof (cl_uint), &i, NULL);
    printf ("Device Max Clock Frequency: %u\n", i);
    devInfo.maxClockFreq = i;
    
    clGetDeviceInfo (device_id, CL_DEVICE_TYPE, sizeof (cl_device_type), &devType, NULL);
    devInfo.deviceType = devType;
        
     if(devInfo.deviceType & CL_DEVICE_TYPE_CPU) 
     {
         printf ("\nDevice Type: CPU\n");
         devInfo.gloalBWIters = 20;
         devInfo.computeWgsPerCU = 512;
         devInfo.computeIters = 10;
     } 
     else 
     {            // GPU
         printf ("\nDevice Type: GPU\n");
         devInfo.gloalBWIters = 50;
         devInfo.computeWgsPerCU = 2048;
         devInfo.computeIters = 30;
     }
    
    devInfo.transferBWIters = 20;
    devInfo.kernelLatencyIters = 20000;
    
    printf ("\n-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-=-\n");

    return devInfo;
}


std::chrono::high_resolution_clock::time_point StartTimer (void)
{
    return std::chrono::high_resolution_clock::now();   
}

std::chrono::high_resolution_clock::time_point StopTimer (void)
{
    return std::chrono::high_resolution_clock::now();   
}

float GetElapsedTime_ms (std::chrono::high_resolution_clock::time_point tick, std::chrono::high_resolution_clock::time_point tock)
{
    
    float res_timer = (float)(std::chrono::duration_cast<std::chrono::microseconds>(tock - tick).count() / 1000.000);
    
    return res_timer;
}
#endif

#endif
