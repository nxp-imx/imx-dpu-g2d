LOCAL_PATH := $(call my-dir)

COMMITNR :=$(shell awk 'NR==1' $(LOCAL_PATH)/../.git/FETCH_HEAD | cut -c -7)

include $(CLEAR_VARS)

# BUILD_DPU_VERSION: 1 for imx8, 2 for imx95
ifeq ($(BOARD_SOC_CLASS),IMX8)
BUILD_DPU_VERSION ?= 1
else ifeq ($(BOARD_SOC_CLASS),IMX9)
BUILD_DPU_VERSION ?= 2
endif

ifeq ($(BUILD_DPU_VERSION), 1)
    FOLDER = dpuv1
else ifeq ($(BUILD_DPU_VERSION), 2)
    FOLDER = dpuv2
endif

LOCAL_CFLAGS += -DBUILD_DPU_VERSION=${BUILD_DPU_VERSION}
LOCAL_CFLAGS += -DLINUX -DANDROID -DOPENDRMDEVICE -DLOG_TAG=\"dpug2d\"
LOCAL_CFLAGS += -DGIT_STRING=$(COMMITNR) -Wno-unused-parameter
ifeq ($(BUILD_DPU_VERSION), 1)
    LOCAL_CFLAGS += -DENABLE_DUAL_BLIT_ENGINE=1
    LOCAL_CFLAGS += -DENABLE_OPENCL_CONVERSION=1
    LOCAL_CFLAGS += -DCL_TARGET_OPENCL_VERSION=120
endif

ifeq ($(BUILD_DPU_VERSION), 2)
    LOCAL_CFLAGS += -DPLANAR_YUV_DST_SUPPORT=1
    LOCAL_CFLAGS += -DPACKED_YUV_SRC_DST_SUPPORT=1
    LOCAL_CFLAGS += -DPACKED_YUV_ROT_EN=1
    LOCAL_CFLAGS += -DWARP_DEWARP_STRIPE_MODE_SUPPORT=1
    LOCAL_CFLAGS += -DPLANE_DMABUF_FD_SUPPORT=1
    LOCAL_CFLAGS += -DVERSION_QUERY_SUPPORT=1
endif

LOCAL_SHARED_LIBRARIES := libutils libc liblog libdrm_android \
                          libcutils
ifeq ($(BUILD_DPU_VERSION), 1)
    LOCAL_SHARED_LIBRARIES += libOpenCL
endif

LOCAL_C_INCLUDES += \
    $(LOCAL_PATH)/../include \
    $(LOCAL_PATH)/$(FOLDER) \
    $(LOCAL_PATH)/$(FOLDER)/include \
    $(LOCAL_PATH)/os/linux \
    $(LOCAL_PATH)/$(FOLDER)/hardware \
    $(IMX_PATH)/libdrm-imx \
    $(IMX_PATH)/libdrm-imx/include/ \
    $(FSL_PROPRIETARY_PATH)/fsl-proprietary/include

ifeq ($(shell expr $(PLATFORM_SDK_VERSION) ">=" 30),1)
LOCAL_C_INCLUDES += \
    system/memory/libion \
    system/memory/libion/kernel-headers \
    system/memory/libion/kernel-headers/linux
else
LOCAL_C_INCLUDES += \
    system/core/libion \
    system/core/libion/kernel-headers
endif

LOCAL_SRC_FILES := \
    g2d.c \
    $(FOLDER)/dpu_lib.c \
    $(FOLDER)/hardware/dpu_ioctl.c \
    os/linux/g2d_utils.c \
    g2d_ocl.c

ifeq ($(shell expr $(PLATFORM_SDK_VERSION) ">=" 31),1)
ifdef ENABLE_DMABUF_HEAP
LOCAL_CFLAGS += -DENABLE_DMABUF_HEAP
LOCAL_SRC_FILES += os/linux/g2d_allocator_dmabuf.c
else
LOCAL_SRC_FILES += os/linux/g2d_allocator_ion.c
endif
endif

ifeq ($(shell expr $(PLATFORM_SDK_VERSION) ">=" 29),1)
LOCAL_MODULE := libg2d-dpu
else
LOCAL_MODULE := libg2d
endif

LOCAL_VENDOR_MODULE := true

include $(BUILD_SHARED_LIBRARY)
