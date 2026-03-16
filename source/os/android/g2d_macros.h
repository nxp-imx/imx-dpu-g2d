/*
 * Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_MACROS_H
#define G2D_MACROS_H

#include <cutils/log.h>

#if defined(LOGE)
#define g2d_printf LOGE
#elif defined(ALOGE)
#define g2d_printf ALOGE
#endif

static int isOCLEnabled();

#endif
