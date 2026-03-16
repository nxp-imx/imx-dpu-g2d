/*
*  Copyright 2024-2025 NXP
*
*  SPDX-License-Identifier: BSD-3-Clause
*
*  hal.c
*  abstraction for i.MX95 M7 SDK functions
*
*/

#include <stdarg.h>
#include "fsl_debug_console.h"
#include "fsl_common_arm.h"

#define DISPLAYMIX_TO_IRQSTEER7_CHANNEL 0x7U
#define IRQSTEER7_TO_NVIC_MODULE 219
#define TSTMR_BASE TSTMR2

// enable Blit Engine interrupts to be visible for SW
void hal_init_DPU_IRQ(void)
{
    // turn on the blitter channel in IRQ Steer
    DPU_IRQSTEER->CHN_MASK[1] = DISPLAYMIX_TO_IRQSTEER7_CHANNEL;

    // enable the IRQ Steer module in the NVIC
    (void)EnableIRQ(IRQSTEER7_TO_NVIC_MODULE);
}

// disable interrupt in the IRQ Steer and NVIC
void hal_deinit_DPU_IRQ(void)
{
    (void)DisableIRQ(IRQSTEER7_TO_NVIC_MODULE);
    DPU_IRQSTEER->CHN_MASK[1] = 0;
}

// printf wrapper
uint32_t hal_print(const char *format, ...) 
{
    va_list args;
    va_start(args, format);

    const char *src = format;
    int log_max = 128;
    char fmt[log_max];
    char *dst = fmt;
    
    // prepend a carriage return to each newline
    while (*src && (dst - fmt) < log_max - 1) {
        if (*src == '\n') {
            *dst++ = '\r';
        }
        *dst++ = *src++;
    }
    *dst = '\0';
    
    int result = DbgConsole_Vprintf(fmt, args);
    va_end(args);
    return result;
}

// read TS Timer timestamp
int hal_get_current_time(void)
{
    uint32_t reg_l;
    uint32_t reg_h;
    uint32_t regPrimask = DisableGlobalIRQ();

    reg_l = TSTMR_BASE->L;
    __DMB();
    reg_h = TSTMR_BASE->H;

    EnableGlobalIRQ(regPrimask);

    return (uint64_t)reg_l | (((uint64_t)reg_h) << 32U);
}

// use global IRQ to replace OS mutex locking
static uint32_t key;
void hal_mutex_lock(void) {
    key = DisableGlobalIRQ();
}

void hal_mutex_unlock(void) {
    EnableGlobalIRQ(key);
}
