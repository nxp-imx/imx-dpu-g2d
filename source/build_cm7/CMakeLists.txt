# G2D library build file for i.MX95 CM7 standalone applications

set(CMAKE_SYSTEM_NAME Generic)
cmake_minimum_required(VERSION 3.10.0)

set(MCUX_SDK_PROJECT_NAME g2d)
project(MCUX_SDK_PROJECT_NAME)

set(G2D_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(${MCUX_SDK_PROJECT_NAME}
    "${G2D_SOURCE}/g2d.c"
    "${G2D_SOURCE}/dpuv2/dpu_lib.c"
    "${G2D_SOURCE}/dpuv2/hardware/dpu_ioctl.c"
    "${G2D_SOURCE}/os/cm7/g2d_allocator.c"
    "${G2D_SOURCE}/os/cm7/blit_ioctl.c"
    "${G2D_SOURCE}/os/cm7/blit_controller.c"
    "${G2D_SOURCE}/os/cm7/blit_cmd_seq.c"
    "${G2D_SOURCE}/os/cm7/hal.c"
)

target_include_directories(${MCUX_SDK_PROJECT_NAME} PRIVATE
    ${G2D_SOURCE}/../include/
    ${G2D_SOURCE}/dpuv2/
    ${G2D_SOURCE}/dpuv2/include/
    ${G2D_SOURCE}/dpuv2/hardware/
    ${G2D_SOURCE}/os/cm7
)

# CM7 core build configuration
set(CONFIG_USE_CMSIS_Include_core_cm true)
set(CONFIG_USE_device_CMSIS true)
set(CONFIG_USE_driver_lpuart true)
set(CONFIG_USE_component_lpuart_adapter true)
set(CONFIG_USE_utility_str true)
set(CONFIG_USE_utility_debug_console_lite true)
set(CONFIG_USE_component_hal_clock true)
set(CONFIG_USE_component_hal_clock_imx95 true)
set(CONFIG_USE_component_sm_clock true)
set(CONFIG_USE_component_sm_imx95_cm7 true)
set(CONFIG_USE_component_sm_crc true)
set(CONFIG_USE_component_sm_scmi true)
set(CONFIG_USE_component_sm_smt true)
set(CONFIG_USE_driver_common true)
set(CONFIG_DEVICE MIMX9596)

include(${SdkRootDirPath}/devices/MIMX9596/all_lib_device.cmake)

# Compilation Flags
set(CMAKE_C_FLAGS " \
    -DCPU_MIMX9596AVZXN_cm7 \
    -DFSL_SDK_DISABLE_DRIVER_CLOCK_CONTROL=1 \
    -Os \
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

target_compile_definitions(${MCUX_SDK_PROJECT_NAME} PRIVATE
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
)

target_link_libraries(${MCUX_SDK_PROJECT_NAME} PRIVATE
    -L${SDKTARGETSYSROOT}/usr/lib
    --sysroot=${SDKTARGETSYSROOT}
    -Wl,-rpath-link,${SDKTARGETSYSROOT}/usr/lib
    -Wl,--start-group
    gcc c m
    -Wl,--end-group
)
