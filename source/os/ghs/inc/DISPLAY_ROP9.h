/*
 * Copyright 2024 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _DISPLAY__SEERIS__ROP_REGISTERS_H_
#define _DISPLAY__SEERIS__ROP_REGISTERS_H_

/* Offset of the register block */
#define PIXENG_ROP9_OFFSET                                 0x40000

/* rop registers */
#define PIXENG_ROP9_LOCKUNLOCK                             (PIXENG_ROP9_OFFSET + 0x0)
#define PIXENG_ROP9_LOCKSTATUS                             (PIXENG_ROP9_OFFSET + 0x4)
#define PIXENG_ROP9_STATICCONTROL                          (PIXENG_ROP9_OFFSET + 0x8)
#define PIXENG_ROP9_CONTROL                                (PIXENG_ROP9_OFFSET + 0xC)
#define PIXENG_ROP9_RASTEROPERATIONINDICES                 (PIXENG_ROP9_OFFSET + 0x10)
#define PIXENG_ROP9_PRIMCONTROLWORD                        (PIXENG_ROP9_OFFSET + 0x14)
#define PIXENG_ROP9_SECCONTROLWORD                         (PIXENG_ROP9_OFFSET + 0x18)
#define PIXENG_ROP9_TERTCONTROLWORD                        (PIXENG_ROP9_OFFSET + 0x1C)

/* pixeng_rop9_LockUnlock - Register to change the protection status of this address block. */
#define PIXENG_ROP9_LOCKUNLOCK_SHIFT                       0
#define PIXENG_ROP9_LOCKUNLOCK_MASK                        (0xFFFFFFFF << 0)
#define PIXENG_ROP9_LOCKUNLOCK_VAL(x)                      (((x) << PIXENG_ROP9_LOCKUNLOCK_SHIFT) & PIXENG_ROP9_LOCKUNLOCK_MASK)
#define PIXENG_ROP9_LOCKUNLOCK_LOCK_KEY                    0x5651F763
#define PIXENG_ROP9_LOCKUNLOCK_UNLOCK_KEY                  0x691DB936
#define PIXENG_ROP9_LOCKUNLOCK_PRIVILEGE_KEY               0xAEE95CDC
#define PIXENG_ROP9_LOCKUNLOCK_UNPRIVILEGE_KEY             0xB5E2466E
#define PIXENG_ROP9_LOCKUNLOCK_FREEZE_KEY                  0xFBE8B1E6

/* pixeng_rop9_LockStatus - Protection status of this address block. */
#define PIXENG_ROP9_FREEZESTATUS_SHIFT                     8
#define PIXENG_ROP9_FREEZESTATUS_MASK                      (0x1 << 8)
#define PIXENG_ROP9_FREEZESTATUS_VAL(x)                    (((x) << PIXENG_ROP9_FREEZESTATUS_SHIFT) & PIXENG_ROP9_FREEZESTATUS_MASK)
#define PIXENG_ROP9_PRIVILEGESTATUS_SHIFT                  4
#define PIXENG_ROP9_PRIVILEGESTATUS_MASK                   (0x1 << 4)
#define PIXENG_ROP9_PRIVILEGESTATUS_VAL(x)                 (((x) << PIXENG_ROP9_PRIVILEGESTATUS_SHIFT) & PIXENG_ROP9_PRIVILEGESTATUS_MASK)
#define PIXENG_ROP9_LOCKSTATUS_SHIFT                       0
#define PIXENG_ROP9_LOCKSTATUS_MASK                        (0x1 << 0)
#define PIXENG_ROP9_LOCKSTATUS_VAL(x)                      (((x) << PIXENG_ROP9_LOCKSTATUS_SHIFT) & PIXENG_ROP9_LOCKSTATUS_MASK)

/* pixeng_rop9_StaticControl - Raster Operation static control register */
#define PIXENG_ROP9_SHDEN_SHIFT                            0
#define PIXENG_ROP9_SHDEN_MASK                             (0x1 << 0)
#define PIXENG_ROP9_SHDEN_VAL(x)                           (((x) << PIXENG_ROP9_SHDEN_SHIFT) & PIXENG_ROP9_SHDEN_MASK)

/* pixeng_rop9_Control - Raster Operation control register */
#define PIXENG_ROP9_TERTDIV2_SHIFT                         10
#define PIXENG_ROP9_TERTDIV2_MASK                          (0x1 << 10)
#define PIXENG_ROP9_TERTDIV2_VAL(x)                        (((x) << PIXENG_ROP9_TERTDIV2_SHIFT) & PIXENG_ROP9_TERTDIV2_MASK)
#define PIXENG_ROP9_TERTDIV2_BYPASS                        0x0
#define PIXENG_ROP9_TERTDIV2_DIVIDEBY2                     0x1
#define PIXENG_ROP9_SECDIV2_SHIFT                          9
#define PIXENG_ROP9_SECDIV2_MASK                           (0x1 << 9)
#define PIXENG_ROP9_SECDIV2_VAL(x)                         (((x) << PIXENG_ROP9_SECDIV2_SHIFT) & PIXENG_ROP9_SECDIV2_MASK)
#define PIXENG_ROP9_SECDIV2_BYPASS                         0x0
#define PIXENG_ROP9_SECDIV2_DIVIDEBY2                      0x1
#define PIXENG_ROP9_PRIMDIV2_SHIFT                         8
#define PIXENG_ROP9_PRIMDIV2_MASK                          (0x1 << 8)
#define PIXENG_ROP9_PRIMDIV2_VAL(x)                        (((x) << PIXENG_ROP9_PRIMDIV2_SHIFT) & PIXENG_ROP9_PRIMDIV2_MASK)
#define PIXENG_ROP9_PRIMDIV2_BYPASS                        0x0
#define PIXENG_ROP9_PRIMDIV2_DIVIDEBY2                     0x1
#define PIXENG_ROP9_REDMODE_SHIFT                          7
#define PIXENG_ROP9_REDMODE_MASK                           (0x1 << 7)
#define PIXENG_ROP9_REDMODE_VAL(x)                         (((x) << PIXENG_ROP9_REDMODE_SHIFT) & PIXENG_ROP9_REDMODE_MASK)
#define PIXENG_ROP9_REDMODE_ROP                            0x0
#define PIXENG_ROP9_REDMODE_ADD                            0x1
#define PIXENG_ROP9_GREENMODE_SHIFT                        6
#define PIXENG_ROP9_GREENMODE_MASK                         (0x1 << 6)
#define PIXENG_ROP9_GREENMODE_VAL(x)                       (((x) << PIXENG_ROP9_GREENMODE_SHIFT) & PIXENG_ROP9_GREENMODE_MASK)
#define PIXENG_ROP9_GREENMODE_ROP                          0x0
#define PIXENG_ROP9_GREENMODE_ADD                          0x1
#define PIXENG_ROP9_BLUEMODE_SHIFT                         5
#define PIXENG_ROP9_BLUEMODE_MASK                          (0x1 << 5)
#define PIXENG_ROP9_BLUEMODE_VAL(x)                        (((x) << PIXENG_ROP9_BLUEMODE_SHIFT) & PIXENG_ROP9_BLUEMODE_MASK)
#define PIXENG_ROP9_BLUEMODE_ROP                           0x0
#define PIXENG_ROP9_BLUEMODE_ADD                           0x1
#define PIXENG_ROP9_ALPHAMODE_SHIFT                        4
#define PIXENG_ROP9_ALPHAMODE_MASK                         (0x1 << 4)
#define PIXENG_ROP9_ALPHAMODE_VAL(x)                       (((x) << PIXENG_ROP9_ALPHAMODE_SHIFT) & PIXENG_ROP9_ALPHAMODE_MASK)
#define PIXENG_ROP9_ALPHAMODE_ROP                          0x0
#define PIXENG_ROP9_ALPHAMODE_ADD                          0x1
#define PIXENG_ROP9_MODE_SHIFT                             0
#define PIXENG_ROP9_MODE_MASK                              (0x1 << 0)
#define PIXENG_ROP9_MODE_VAL(x)                            (((x) << PIXENG_ROP9_MODE_SHIFT) & PIXENG_ROP9_MODE_MASK)
#define PIXENG_ROP9_MODE_NEUTRAL                           0x0
#define PIXENG_ROP9_MODE_OPERATION                         0x1

/* pixeng_rop9_RasterOperationIndices - ROP operation indices */
#define PIXENG_ROP9_OPINDEXRED_SHIFT                       24
#define PIXENG_ROP9_OPINDEXRED_MASK                        (0xFF << 24)
#define PIXENG_ROP9_OPINDEXRED_VAL(x)                      (((x) << PIXENG_ROP9_OPINDEXRED_SHIFT) & PIXENG_ROP9_OPINDEXRED_MASK)
#define PIXENG_ROP9_OPINDEXGREEN_SHIFT                     16
#define PIXENG_ROP9_OPINDEXGREEN_MASK                      (0xFF << 16)
#define PIXENG_ROP9_OPINDEXGREEN_VAL(x)                    (((x) << PIXENG_ROP9_OPINDEXGREEN_SHIFT) & PIXENG_ROP9_OPINDEXGREEN_MASK)
#define PIXENG_ROP9_OPINDEXBLUE_SHIFT                      8
#define PIXENG_ROP9_OPINDEXBLUE_MASK                       (0xFF << 8)
#define PIXENG_ROP9_OPINDEXBLUE_VAL(x)                     (((x) << PIXENG_ROP9_OPINDEXBLUE_SHIFT) & PIXENG_ROP9_OPINDEXBLUE_MASK)
#define PIXENG_ROP9_OPINDEXALPHA_SHIFT                     0
#define PIXENG_ROP9_OPINDEXALPHA_MASK                      (0xFF << 0)
#define PIXENG_ROP9_OPINDEXALPHA_VAL(x)                    (((x) << PIXENG_ROP9_OPINDEXALPHA_SHIFT) & PIXENG_ROP9_OPINDEXALPHA_MASK)

/* pixeng_rop9_PrimControlWord - Value of last received primary control word */
#define PIXENG_ROP9_P_VAL_SHIFT                            0
#define PIXENG_ROP9_P_VAL_MASK                             (0xFFFFFFFF << 0)
#define PIXENG_ROP9_P_VAL_VAL(x)                           (((x) << PIXENG_ROP9_P_VAL_SHIFT) & PIXENG_ROP9_P_VAL_MASK)

/* pixeng_rop9_SecControlWord - Value of last received secondary control word */
#define PIXENG_ROP9_S_VAL_SHIFT                            0
#define PIXENG_ROP9_S_VAL_MASK                             (0xFFFFFFFF << 0)
#define PIXENG_ROP9_S_VAL_VAL(x)                           (((x) << PIXENG_ROP9_S_VAL_SHIFT) & PIXENG_ROP9_S_VAL_MASK)

/* pixeng_rop9_TertControlWord - Value of last received tertiary control word */
#define PIXENG_ROP9_T_VAL_SHIFT                            0
#define PIXENG_ROP9_T_VAL_MASK                             (0xFFFFFFFF << 0)
#define PIXENG_ROP9_T_VAL_VAL(x)                           (((x) << PIXENG_ROP9_T_VAL_SHIFT) & PIXENG_ROP9_T_VAL_MASK)

#endif /* _DISPLAY__SEERIS__ROP_REGISTERS_H_*/
