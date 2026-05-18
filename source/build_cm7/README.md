G2D-DPU CM7 Build Instructions:
- Install the i.MX95 SDK from https://mcuxpresso.nxp.com/ (IMX95LPD5EVK-19)
- Install Arm-GNU toolchain and export the ARMGCC_DIR environment variable

To build g2d_basic example from the SDK:
$ cd <sdk install dir>/mcuxsdk
$ west build -b imx95lpd5evk19 examples/driver_examples/dpu_1/g2d_basic_test/ \
    -Dcore_id=cm7 \
    -t standalone_project \
    -d g2d_basic_example
$ cd g2d_basic_example/armgcc
$ ./build_all.sh
-> dpu_1_g2d_basic_test_cm7.bin is created

To build g2d-dpu binary:
$ cd g2d-dpu/source/build_cm7
$ cmake \
    -G "Unix Makefiles" \
    -DSdkRootDirPath="${IMX95_SDK}" \
    -DCMAKE_TOOLCHAIN_FILE="${IMX95_SDK}/cmake/toolchain/armgcc.cmake" \
    -B build
$ cmake --build build -j
-> libg2d.a is created
