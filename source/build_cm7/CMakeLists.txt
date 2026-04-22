# G2D library build file for i.MX95 CM7 standalone applications

set(CMAKE_SYSTEM_NAME Generic)
cmake_minimum_required(VERSION 3.10.0)

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(g2d)

set(G2D_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(g2d
    "${G2D_SOURCE}/g2d.c"
    "${G2D_SOURCE}/dpuv2/dpu_lib.c"
    "${G2D_SOURCE}/dpuv2/hardware/dpu_ioctl.c"
    "${G2D_SOURCE}/os/cm7/g2d_allocator.c"
    "${G2D_SOURCE}/os/cm7/blit_ioctl.c"
    "${G2D_SOURCE}/os/cm7/blit_controller.c"
    "${G2D_SOURCE}/os/cm7/blit_cmd_seq.c"
    "${G2D_SOURCE}/os/cm7/hal.c"
)

target_include_directories(g2d PRIVATE
    ${G2D_SOURCE}/../include/
    ${G2D_SOURCE}/dpuv2/
    ${G2D_SOURCE}/dpuv2/include/
    ${G2D_SOURCE}/dpuv2/hardware/
    ${G2D_SOURCE}/os/cm7

    ${SdkRootDirPath}/devices/i.MX/i.MX95/MIMX9596/
    ${SdkRootDirPath}/devices/i.MX/i.MX95/MIMX9596/drivers
    ${SdkRootDirPath}/devices/i.MX/i.MX95/periph/
    ${SdkRootDirPath}/drivers/common/
    ${SdkRootDirPath}/arch/arm/CMSIS/Core/Include/
    ${SdkRootDirPath}/components/serial_manager/
    ${SdkRootDirPath}/components/debug_console/
    ${SdkRootDirPath}/components/uart/
)

set(CMAKE_C_FLAGS " \
    -DCPU_MIMX9596AVZXN_cm7 \
    -DFSL_SDK_DISABLE_DRIVER_CLOCK_CONTROL=1 \
    -O2 \
    -Wall \
    -Wno-incompatible-pointer-types \
    -std=gnu99 \
    -flarge-source-files \
    -fno-common \
    -ffunction-sections \
    -fdata-sections \
    -fno-builtin \
    -mcpu=cortex-m7 \
    -mthumb \
    -mapcs \
    -mfloat-abi=hard \
    -mfpu=fpv5-sp-d16 \
")

target_compile_definitions(g2d PRIVATE
    CORTEX_M7=1
    BUILD_DPU_VERSION=2
    USE_COMMAND_SEQUENCER=1
    EXTERN_IOCTL=1
    OPEN_NAME=blit_init_engine
    CLOSE_NAME=blit_deinit_engine
    IOCTL_NAME=blit_ioctl_handler
    PLANAR_YUV_DST_SUPPORT=1
	PACKED_YUV_SRC_DST_SUPPORT=1
	PACKED_YUV_ROT_EN=1
	WARP_DEWARP_STRIPE_MODE_SUPPORT=1
    PTHREAD_MUTEX_INITIALIZER=0
    SERIAL_PORT_TYPE_UART=1
)

target_link_libraries(g2d PRIVATE
    -Wl,--start-group
    gcc c m
    -Wl,--end-group
)
