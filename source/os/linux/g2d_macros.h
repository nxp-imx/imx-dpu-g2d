/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2018, 2022 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_MACROS_H
#define G2D_MACROS_H

#ifdef ANDROID
#include <cutils/log.h>
#if defined(LOGE)
#define g2d_printf LOGE
#elif defined(ALOGE)
#define g2d_printf ALOGE
#endif
#else
#define g2d_printf(...) fprintf(stderr, __VA_ARGS__)
#endif

int isOCLEnabled();
#endif
