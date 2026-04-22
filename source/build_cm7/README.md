G2D-DPU CM7 Build Instructions:
- Install the i.MX95 SDK 26.03 from https://mcuxpresso.nxp.com/ (IMX95LPD5EVK-19)
- Install Arm-GNU toolchain and export the ARMGCC_DIR environment variable

$ cmake \
    -G "Unix Makefiles" \
    -DSdkRootDirPath="${IMX95_SDK}" \
    -DCMAKE_TOOLCHAIN_FILE="${IMX95_SDK}/cmake/toolchain/armgcc.cmake" \
    -B build
$ cmake --build build -j