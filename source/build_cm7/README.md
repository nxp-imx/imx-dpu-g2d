G2D-DPU CM7 Build Instructions:
- Install the i.MX95 SDK
- Install Arm-GNU toolchain and export the ARMGCC_DIR environment variable

$ cmake \
    -G "Unix Makefiles" \
    -DSdkRootDirPath="<path to i.MX95 SDK>" \
    -DCMAKE_SYSROOT=$OECORE_TARGET_SYSROOT \
    -DCMAKE_TOOLCHAIN_FILE="<path to i.MX95 SDK>/tools/cmake_toolchain_files/armgcc.cmake" \
    -B build
$ cmake --build build -j