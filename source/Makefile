# Copyright (C) 2013-2016 Freescale Semiconductor, Inc.
# Copyright 2017-2025 NXP
#
# SPDX-License-Identifier: BSD-3-Clause

# Linux build file for g2d library

.PHONY: clean

ENABLE_DMABUF_HEAP := 1
# BUILD_DPU_VERSION: 1 for imx8, 2 for imx95
BUILD_DPU_VERSION ?= 1
ifeq ($(BUILD_DPU_VERSION), 1)
	FOLDER = dpuv1
else ifeq ($(BUILD_DPU_VERSION), 2)
	FOLDER = dpuv2
endif

OBJS := g2d.o dpu_lib.o dpu_ioctl.o g2d_utils.o g2d_ocl.o

SONAME_VERSION := 2
#API version
API_VERSION := $(SONAME_VERSION).6.0

#Library name used in application
LIBRARY := libg2d.so

#Make g2d wrapper with soname later
SONAME := $(LIBRARY).$(SONAME_VERSION)

#Change target as symlink, make target with new rule in wrapper later
#libg2d-dpu.so -> libg2d-dpu.so.x.y
TARGET := libg2d-dpu.so.$(API_VERSION)

PKG_CONFIG := $(shell which pkg-config 2>/dev/null)
ifeq ($(PKG_CONFIG),)
    $(warning pkg-config not found, need declare drm.h path in CFLAGS)
    LDFLAGS += -ldrm
else
    CFLAGS += $(shell pkg-config --cflags libdrm)
    LDFLAGS += $(shell pkg-config --libs libdrm)
endif
CFLAGS += -fPIC
CFLAGS += -I../include
CFLAGS += -I./$(FOLDER)
CFLAGS += -I./$(FOLDER)/include
CFLAGS += -I./$(FOLDER)/hardware
CFLAGS += -I./os/linux
CFLAGS += -Werror
CFLAGS += -Wall
CFLAGS += -DLINUX
CFLAGS += -DOPENDRMDEVICE
CFLAGS += -DBUILD_DPU_VERSION=${BUILD_DPU_VERSION}

ifeq ($(ENABLE_DMABUF_HEAP), 1)
	CFLAGS += -DENABLE_DMABUF_HEAP
	OBJS += g2d_allocator_dmabuf.o
else
	OBJS += g2d_allocator_ion.o
endif

ifeq ($(BUILD_DPU_VERSION), 1)
	CFLAGS += -DENABLE_DUAL_BLIT_ENGINE=1
	CFLAGS += -DENABLE_OPENCL_CONVERSION=1
	CFLAGS += -DCL_TARGET_OPENCL_VERSION=120
endif

ifeq ($(BUILD_DPU_VERSION), 2)
	CFLAGS += -DPLANAR_YUV_DST_SUPPORT=1
	CFLAGS += -DPACKED_YUV_SRC_DST_SUPPORT=1
	CFLAGS += -DPACKED_YUV_ROT_EN=1
	CFLAGS += -DWARP_DEWARP_STRIPE_MODE_SUPPORT=1
	CFLAGS += -DPLANE_DMABUF_FD_SUPPORT=1
	CFLAGS += -DVERSION_QUERY_SUPPORT=1
endif

ifneq ($(findstring asan, $(DEBUG)),)
	CFLAGS += -fsanitize=address
	LDFLAGS += -fsanitize=address -lasan
endif

ifeq ($(BUILD_DPU_VERSION), 1)
	LDFLAGS += -lOpenCL
endif

COMMITNR=$(shell git log -n 1 --format=%h)
DIRTY=$(shell (git diff --quiet HEAD || echo '-dirty'))
CFLAGS += -DGIT_STRING=$(COMMITNR)$(DIRTY)

all: $(TARGET)

# build as shared library
$(TARGET): $(OBJS)
	$(CC) -shared -fPIC -Wl,-soname,$(SONAME) -o $@ $(OBJS) $(LDFLAGS)
	-@ln -s -f $@ $(SONAME)
	-@ln -s -f $(SONAME) $(LIBRARY)
ifeq ($(SDK_BUILD), 1)
	-@cp -af $@ $(SDK_DIR)/drivers/
	-@cp -af $(LIBRARY)* $(SDK_DIR)/drivers/
endif
	-@mkdir -p ../lib/
	-@cp -af $@ ../lib/
	-@cp -af $(LIBRARY)* ../lib/

dpu_lib.o:./$(FOLDER)/dpu_lib.c
	$(CC) $(CFLAGS) -o $@ -c $<

dpu_ioctl.o:./$(FOLDER)/hardware/dpu_ioctl.c
	$(CC) $(CFLAGS) -o $@ -c $<

g2d_allocator_ion.o:./os/linux/g2d_allocator_ion.c
	$(CC) $(CFLAGS) -o $@ -c $<

g2d_allocator_dmabuf.o:./os/linux/g2d_allocator_dmabuf.c
	$(CC) $(CFLAGS) -o $@ -c $<

g2d_utils.o:./os/linux/g2d_utils.c
	$(CC) $(CFLAGS) -o $@ -c $<

clean:
	-@rm $(TARGET) $(LIBRARY)* $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -o $@ -c $<
