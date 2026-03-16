#/bin/bash
# This script is used to copy android gpu binaries and header files
# from android out folder to vendor/nxp/fsl-proprietary.
# And auto generate a commit which contains current branch and commit info.
# Pre-condition:
# Need source/lunch under android source code root directory firstly.
# Need setup a branch to track remote branch and local branch name must be
# same as remote one.
# This script assmues every commit contains "Signed-off-by:***".

function update_lib()
{
    if [ -e "$SRC_PWD/lib/$1" ];then
        cp $SRC_PWD/lib/$1   $DST_PWD/fsl-dpu/$DPU_PLATFORM/lib/$1 && \
        echo "update the file $DST_PWD/fsl-dpu/$DPU_PLATFORM/lib/$1 based on $SRC_PWD/lib/$1"
    else
        echo "$SRC_PWD/lib/$1 not exits!"
    fi

    if [ -e "$SRC_PWD/lib64/$1" ];then
        cp $SRC_PWD/lib64/$1 $DST_PWD/fsl-dpu/$DPU_PLATFORM/lib64/$1 && \
        echo "update the file $DST_PWD/fsl-dpu/$DPU_PLATFORM/lib64/$1 based on $SRC_PWD/lib64/$1"
    else
        echo "$SRC_PWD/lib64/$1 not exits!"
    fi
}

# Once there's anything need to be copied, need add it here.
function update_all()
{
    update_lib libg2d-dpu.so
}

# Auto generate a commit which contains current branch and commit info.
# Commit message format is as below:
# MA-**** ****
# Source git: g2d-dpu.git
# Source branch: remotes/origin/****
# Source commit: ****
function auto_commit()
{
    COMMIT_ID=`git rev-parse HEAD`
    COMMIT_BRANCH=`git rev-parse --abbrev-ref HEAD`
    TEMP_FILE=`pwd`/temp.txt
    git log -1 --pretty='%B' > ${TEMP_FILE}
    sed -i "s/Change-Id:.*//g" ${TEMP_FILE}
    sed -i "s/Signed-off-by.*/Source git: g2d-dpu.git\nSource branch: remotes\/origin\/${COMMIT_BRANCH}\nSource commit: ${COMMIT_ID}/g" ${TEMP_FILE}
    sed -i "s/ \[#imx-.*\]//g" ${TEMP_FILE}

    cd $DST_PWD/
    git add *
    git commit -s -F ${TEMP_FILE}
    rm -rf ${TEMP_FILE}
}

if [ -z $OUT ] && [ -z $ANDROID_BUILD_TOP ];then
    echo "Env is not ready! Please go to android source code root directory:"
    echo "source build/envsetup.sh"
    echo "lunch"
    exit
else
    if [ -z $1 ]; then
        echo "No parameter after command, so the dpu platform will be imx95 by default"
        DPU_PLATFORM=imx95
    else
        DPU_PLATFORM=$1
    fi
    SRC_PWD=$OUT/vendor
    DST_PWD=$ANDROID_BUILD_TOP/vendor/nxp/fsl-proprietary
    DRIVER_PWD=`pwd`
    update_all
    auto_commit
fi

