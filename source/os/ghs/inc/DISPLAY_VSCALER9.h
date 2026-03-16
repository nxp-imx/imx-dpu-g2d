/*
 * Copyright 2024 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _DISPLAY__SEERIS__VSCALER_REGISTERS_H_
#define _DISPLAY__SEERIS__VSCALER_REGISTERS_H_

/* Offset of the register block */
#define PIXENG_VSCALER9_OFFSET                             0xC0000

/* vscaler registers */
#define PIXENG_VSCALER9_LOCKUNLOCK                         (PIXENG_VSCALER9_OFFSET + 0x0)
#define PIXENG_VSCALER9_LOCKSTATUS                         (PIXENG_VSCALER9_OFFSET + 0x4)
#define PIXENG_VSCALER9_STATICCONTROL                      (PIXENG_VSCALER9_OFFSET + 0x8)
#define PIXENG_VSCALER9_SETUP1                             (PIXENG_VSCALER9_OFFSET + 0xC)
#define PIXENG_VSCALER9_SETUP2                             (PIXENG_VSCALER9_OFFSET + 0x10)
#define PIXENG_VSCALER9_CONTROL                            (PIXENG_VSCALER9_OFFSET + 0x14)

/* pixeng_vscaler9_LockUnlock - Register to change the protection status of this address block. */
#define PIXENG_VSCALER9_LOCKUNLOCK_SHIFT                   0
#define PIXENG_VSCALER9_LOCKUNLOCK_MASK                    (0xFFFFFFFF << 0)
#define PIXENG_VSCALER9_LOCKUNLOCK_VAL(x)                  (((x) << PIXENG_VSCALER9_LOCKUNLOCK_SHIFT) & PIXENG_VSCALER9_LOCKUNLOCK_MASK)
#define PIXENG_VSCALER9_LOCKUNLOCK_LOCK_KEY                0x5651F763
#define PIXENG_VSCALER9_LOCKUNLOCK_UNLOCK_KEY              0x691DB936
#define PIXENG_VSCALER9_LOCKUNLOCK_PRIVILEGE_KEY           0xAEE95CDC
#define PIXENG_VSCALER9_LOCKUNLOCK_UNPRIVILEGE_KEY         0xB5E2466E
#define PIXENG_VSCALER9_LOCKUNLOCK_FREEZE_KEY              0xFBE8B1E6

/* pixeng_vscaler9_LockStatus - Protection status of this address block. */
#define PIXENG_VSCALER9_FREEZESTATUS_SHIFT                 8
#define PIXENG_VSCALER9_FREEZESTATUS_MASK                  (0x1 << 8)
#define PIXENG_VSCALER9_FREEZESTATUS_VAL(x)                (((x) << PIXENG_VSCALER9_FREEZESTATUS_SHIFT) & PIXENG_VSCALER9_FREEZESTATUS_MASK)
#define PIXENG_VSCALER9_PRIVILEGESTATUS_SHIFT              4
#define PIXENG_VSCALER9_PRIVILEGESTATUS_MASK               (0x1 << 4)
#define PIXENG_VSCALER9_PRIVILEGESTATUS_VAL(x)             (((x) << PIXENG_VSCALER9_PRIVILEGESTATUS_SHIFT) & PIXENG_VSCALER9_PRIVILEGESTATUS_MASK)
#define PIXENG_VSCALER9_LOCKSTATUS_SHIFT                   0
#define PIXENG_VSCALER9_LOCKSTATUS_MASK                    (0x1 << 0)
#define PIXENG_VSCALER9_LOCKSTATUS_VAL(x)                  (((x) << PIXENG_VSCALER9_LOCKSTATUS_SHIFT) & PIXENG_VSCALER9_LOCKSTATUS_MASK)

/* pixeng_vscaler9_StaticControl - Static control settings that must typically be setup once only. */
#define PIXENG_VSCALER9_SHDEN_SHIFT                        0
#define PIXENG_VSCALER9_SHDEN_MASK                         (0x1 << 0)
#define PIXENG_VSCALER9_SHDEN_VAL(x)                       (((x) << PIXENG_VSCALER9_SHDEN_SHIFT) & PIXENG_VSCALER9_SHDEN_MASK)

/* pixeng_vscaler9_Setup1 - Phase interpolator setup. */
#define PIXENG_VSCALER9_SCALE_FACTOR_SHIFT                 0
#define PIXENG_VSCALER9_SCALE_FACTOR_MASK                  (0xFFFFF << 0)
#define PIXENG_VSCALER9_SCALE_FACTOR_VAL(x)                (((x) << PIXENG_VSCALER9_SCALE_FACTOR_SHIFT) & PIXENG_VSCALER9_SCALE_FACTOR_MASK)

/* pixeng_vscaler9_Setup2 - Phase interpolator setup, selected if input and output field polarity is 0. */
#define PIXENG_VSCALER9_PHASE_OFFSET_SHIFT                 0
#define PIXENG_VSCALER9_PHASE_OFFSET_MASK                  (0x1FFFFF << 0)
#define PIXENG_VSCALER9_PHASE_OFFSET_VAL(x)                (((x) << PIXENG_VSCALER9_PHASE_OFFSET_SHIFT) & PIXENG_VSCALER9_PHASE_OFFSET_MASK)

/* pixeng_vscaler9_Control - Scaler operation control. */
#define PIXENG_VSCALER9_OUTPUT_SIZE_SHIFT                  16
#define PIXENG_VSCALER9_OUTPUT_SIZE_MASK                   (0x3FFF << 16)
#define PIXENG_VSCALER9_OUTPUT_SIZE_VAL(x)                 (((x) << PIXENG_VSCALER9_OUTPUT_SIZE_SHIFT) & PIXENG_VSCALER9_OUTPUT_SIZE_MASK)
#define PIXENG_VSCALER9_FILTER_MODE_SHIFT                  8
#define PIXENG_VSCALER9_FILTER_MODE_MASK                   (0x1 << 8)
#define PIXENG_VSCALER9_FILTER_MODE_VAL(x)                 (((x) << PIXENG_VSCALER9_FILTER_MODE_SHIFT) & PIXENG_VSCALER9_FILTER_MODE_MASK)
#define PIXENG_VSCALER9_FILTER_MODE_NEAREST                0x0
#define PIXENG_VSCALER9_FILTER_MODE_LINEAR                 0x1
#define PIXENG_VSCALER9_SCALE_MODE_SHIFT                   4
#define PIXENG_VSCALER9_SCALE_MODE_MASK                    (0x1 << 4)
#define PIXENG_VSCALER9_SCALE_MODE_VAL(x)                  (((x) << PIXENG_VSCALER9_SCALE_MODE_SHIFT) & PIXENG_VSCALER9_SCALE_MODE_MASK)
#define PIXENG_VSCALER9_SCALE_MODE_DOWNSCALE               0x0
#define PIXENG_VSCALER9_SCALE_MODE_UPSCALE                 0x1
#define PIXENG_VSCALER9_MODE_SHIFT                         0
#define PIXENG_VSCALER9_MODE_MASK                          (0x1 << 0)
#define PIXENG_VSCALER9_MODE_VAL(x)                        (((x) << PIXENG_VSCALER9_MODE_SHIFT) & PIXENG_VSCALER9_MODE_MASK)
#define PIXENG_VSCALER9_MODE_NEUTRAL                       0x0
#define PIXENG_VSCALER9_MODE_ACTIVE                        0x1

#endif /* _DISPLAY__SEERIS__VSCALER_REGISTERS_H_*/
