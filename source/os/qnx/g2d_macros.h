/*
 *  Copyright (C) 2015-2016 Freescale Semiconductor, Inc.
 *  Copyright 2022, 2023 NXP
 *
 *  SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_MACROS_H
#define G2D_MACROS_H

#include <sys/slog.h>
#include <sys/slogcodes.h>

#define g2d_printf(...)   slogf(_SLOG_SETCODE(_SLOGC_CHAR, 0), _SLOG_ERROR, ##__VA_ARGS__)

#if ENABLE_OPENCL_CONVERSION
static int isOCLEnabled()
{
    return 1;
}
#endif
#endif
