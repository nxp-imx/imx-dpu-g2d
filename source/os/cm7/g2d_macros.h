/*
*  Copyright 2024-2025 NXP
*
*  SPDX-License-Identifier: BSD-3-Clause
*/

#ifndef G2D_MACROS_H
#define G2D_MACROS_H

#include <stdint.h>

#define CLOCK_TICKS_PER_SEC (1000000 * 24U)
#define TIMEOUT_SECONDS 3

#define g2d_printf hal_print
#define pthread_mutex_lock(mutex) hal_mutex_lock()
#define pthread_mutex_unlock(mutex) hal_mutex_unlock()

typedef uint32_t pthread_mutex_t;

typedef enum {
    TIMEOUT_CS_IDLE          = 1,
    TIMEOUT_CS_FIFOSPACE     = 2,
    TIMEOUT_CS_SEQCOMPLETE   = 3,
    TIMEOUT_BLIT_SHLD        = 4,
    TIMEOUT_BLIT_FRAME_STORE = 5
} Timeout_type;

uint32_t hal_print(const char *format, ...);
void hal_mutex_lock(void);
void hal_mutex_unlock(void);
int hal_get_current_time(void);

#endif
