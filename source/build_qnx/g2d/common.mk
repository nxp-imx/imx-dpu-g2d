# Find the driver's root directory, which is 3 levels below the current make file
g2d_source_root:=$(abspath ../../$(dir $(lastword $(MAKEFILE_LIST))))
qnx_build_dir:=$(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)


ifndef QCONFIG
QCONFIG=qconfig.mk
endif
include $(QCONFIG)

define PINFO
PINFO DESCRIPTION="g2d"
endef

NAME=libg2d

include $(qnx_build_dir)/common.mk

LDFLAGS += -Wl,--version-script=$(qnx_build_dir)/g2d/libg2d_export.exp

ifeq ($(PLATFORM),iMX8QM)
  dpu_source_folder=dpuv1
  CCFLAGS += -DENABLE_DUAL_BLIT_ENGINE=1
  CCFLAGS += -DG2D_DEFAULT_POOL_NAME=\"/memory/below4G/ram/sysram\"
  CCFLAGS += -DBUILD_DPU_VERSION=1
else ifeq ($(PLATFORM),iMX8QXP)
  dpu_source_folder=dpuv1
  CCFLAGS += -DENABLE_DUAL_BLIT_ENGINE=0
  CCFLAGS += -DG2D_DEFAULT_POOL_NAME=\"/memory/below4G/ram/sysram\"
  CCFLAGS += -DBUILD_DPU_VERSION=1
else ifeq ($(PLATFORM),iMX95)
  dpu_source_folder=dpuv2
  CCFLAGS += -DENABLE_DUAL_BLIT_ENGINE=0
  CCFLAGS += -DPLANAR_YUV_DST_SUPPORT=1
  CCFLAGS += -DPACKED_YUV_ROT_EN=1
  CCFLAGS += -DPACKED_YUV_SRC_DST_SUPPORT=1
  CCFLAGS += -DBUILD_DPU_VERSION=2
  #This is to distinguish between DPUv2 version in iMX95 (1) and iMX952(2)
  CCFLAGS += -DDPU_VERSION=1
else ifeq ($(PLATFORM),iMX952)
  dpu_source_folder=dpuv2
  CCFLAGS += -DENABLE_DUAL_BLIT_ENGINE=0
  CCFLAGS += -DPLANAR_YUV_DST_SUPPORT=1
  CCFLAGS += -DPACKED_YUV_ROT_EN=1
  CCFLAGS += -DPACKED_YUV_SRC_DST_SUPPORT=1
  CCFLAGS += -DBUILD_DPU_VERSION=2
  #This is to distinguish between DPUv2 version in iMX95 (1) and iMX952(2)
  CCFLAGS += -DDPU_VERSION=2
else
  dpu_source_folder=dpu
endif

# Set command sequencer
CCFLAGS += -DUSE_COMMAND_SEQUENCER=1

EXTRA_INCVPATH += $(g2d_source_root)/../include
EXTRA_INCVPATH += $(g2d_source_root)/os/qnx
EXTRA_INCVPATH += $(g2d_source_root)/$(dpu_source_folder)
EXTRA_INCVPATH += $(g2d_source_root)/$(dpu_source_folder)/include
EXTRA_INCVPATH += $(g2d_source_root)/$(dpu_source_folder)/hardware
# We expect that GPU HAL header files are copied in SDP file system in following directory
EXTRA_INCVPATH += $(QNX_TARGET)/usr/include/hal

EXTRA_SRCVPATH += $(g2d_source_root)
EXTRA_SRCVPATH += $(g2d_source_root)/$(dpu_source_folder)
EXTRA_SRCVPATH += $(g2d_source_root)/$(dpu_source_folder)/hardware
EXTRA_SRCVPATH += $(g2d_source_root)/os/qnx

SOURCE_OBJECTS += $(g2d_source_root)/g2d.o
SOURCE_OBJECTS += $(g2d_source_root)/$(dpu_source_folder)/dpu_lib.o
SOURCE_OBJECTS += $(g2d_source_root)/$(dpu_source_folder)/hardware/dpu_ioctl.o
SOURCE_OBJECTS += $(g2d_source_root)/os/qnx/g2d_allocator.o

OBJECTS_FROM_SRCVPATH := $(basename $(wildcard $(foreach dir, $(EXTRA_SRCVPATH), $(addprefix $(dir)/*., s S c cc cpp))))
MISSING_OBJECTS := $(filter-out $(OBJECTS_FROM_SRCVPATH), $(basename $(SOURCE_OBJECTS)))
ifneq ($(MISSING_OBJECTS), )
$(error ***** Missing source objects:  $(MISSING_OBJECTS))
endif

EXCLUDE_OBJS += $(addsuffix .o, $(notdir $(filter-out $(basename $(SOURCE_OBJECTS)), $(OBJECTS_FROM_SRCVPATH))))
#$(warning ***** Excluded objects: $(EXCLUDE_OBJS))

include $(MKFILES_ROOT)/qmacros.mk

LDFLAGS += -Wl,--unresolved-symbols=report-all
LDOPTS += -lkhronosS
LIBS += m

ifeq ($(filter so, $(VARIANT_LIST)),so)
POST_BUILD=$(CP_HOST) lib$(NAME).so $(install_dir)/lib$(NAME).so
endif

include $(qnx_build_dir)/.qnx_internal.mk
include $(MKFILES_ROOT)/qtargets.mk
