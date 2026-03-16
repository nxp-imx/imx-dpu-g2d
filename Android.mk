ifeq ($(findstring imx, $(TARGET_BOARD_PLATFORM)), imx)
ifneq ($(PREBUILT_FSL_IMX_GPU),true)
ifneq ($(PREBUILT_FSL_IMX_GPU_MALI),true)

#we dont need FSL_IMX_2D anymore
ifneq ($(shell expr $(PLATFORM_SDK_VERSION) ">=" 29),1)

ifeq ($(TARGET_FSL_IMX_2D),DPU2D)
GPU_LOCAL_PATH := $(call my-dir)
include $(GPU_LOCAL_PATH)/source/Android.mk
endif #TARGET_FSL_IMX_2D

else

GPU_LOCAL_PATH := $(call my-dir)
include $(GPU_LOCAL_PATH)/source/Android.mk

endif #PLATFORM_SDK_VERSION

endif #PREBUILT_FSL_IMX_GPU_MALI
endif #PREBUILT_FSL_IMX_GPU
endif
