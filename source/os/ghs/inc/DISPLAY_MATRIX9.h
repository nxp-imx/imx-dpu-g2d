/*
 * Copyright 2024 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _DISPLAY__SEERIS__MATRIX_REGISTERS_H_
#define _DISPLAY__SEERIS__MATRIX_REGISTERS_H_

/* Offset of the register block */
#define PIXENG_MATRIX9_OFFSET                              0x60000

/* matrix registers */
#define PIXENG_MATRIX9_LOCKUNLOCK                          (PIXENG_MATRIX9_OFFSET + 0x0)
#define PIXENG_MATRIX9_LOCKSTATUS                          (PIXENG_MATRIX9_OFFSET + 0x4)
#define PIXENG_MATRIX9_STATICCONTROL                       (PIXENG_MATRIX9_OFFSET + 0x8)
#define PIXENG_MATRIX9_CONTROL                             (PIXENG_MATRIX9_OFFSET + 0xC)
#define PIXENG_MATRIX9_RED0                                (PIXENG_MATRIX9_OFFSET + 0x10)
#define PIXENG_MATRIX9_RED1                                (PIXENG_MATRIX9_OFFSET + 0x14)
#define PIXENG_MATRIX9_GREEN0                              (PIXENG_MATRIX9_OFFSET + 0x18)
#define PIXENG_MATRIX9_GREEN1                              (PIXENG_MATRIX9_OFFSET + 0x1C)
#define PIXENG_MATRIX9_BLUE0                               (PIXENG_MATRIX9_OFFSET + 0x20)
#define PIXENG_MATRIX9_BLUE1                               (PIXENG_MATRIX9_OFFSET + 0x24)
#define PIXENG_MATRIX9_ALPHA0                              (PIXENG_MATRIX9_OFFSET + 0x28)
#define PIXENG_MATRIX9_ALPHA1                              (PIXENG_MATRIX9_OFFSET + 0x2C)
#define PIXENG_MATRIX9_OFFSETVECTOR0                       (PIXENG_MATRIX9_OFFSET + 0x30)
#define PIXENG_MATRIX9_OFFSETVECTOR1                       (PIXENG_MATRIX9_OFFSET + 0x34)
#define PIXENG_MATRIX9_LASTCONTROLWORD                     (PIXENG_MATRIX9_OFFSET + 0x38)

/* pixeng_matrix9_LockUnlock - Register to change the protection status of this address block. */
#define PIXENG_MATRIX9_LOCKUNLOCK_SHIFT                    0
#define PIXENG_MATRIX9_LOCKUNLOCK_MASK                     (0xFFFFFFFF << 0)
#define PIXENG_MATRIX9_LOCKUNLOCK_VAL(x)                   (((x) << PIXENG_MATRIX9_LOCKUNLOCK_SHIFT) & PIXENG_MATRIX9_LOCKUNLOCK_MASK)
#define PIXENG_MATRIX9_LOCKUNLOCK_LOCK_KEY                 0x5651F763
#define PIXENG_MATRIX9_LOCKUNLOCK_UNLOCK_KEY               0x691DB936
#define PIXENG_MATRIX9_LOCKUNLOCK_PRIVILEGE_KEY            0xAEE95CDC
#define PIXENG_MATRIX9_LOCKUNLOCK_UNPRIVILEGE_KEY          0xB5E2466E
#define PIXENG_MATRIX9_LOCKUNLOCK_FREEZE_KEY               0xFBE8B1E6

/* pixeng_matrix9_LockStatus - Protection status of this address block. */
#define PIXENG_MATRIX9_FREEZESTATUS_SHIFT                  8
#define PIXENG_MATRIX9_FREEZESTATUS_MASK                   (0x1 << 8)
#define PIXENG_MATRIX9_FREEZESTATUS_VAL(x)                 (((x) << PIXENG_MATRIX9_FREEZESTATUS_SHIFT) & PIXENG_MATRIX9_FREEZESTATUS_MASK)
#define PIXENG_MATRIX9_PRIVILEGESTATUS_SHIFT               4
#define PIXENG_MATRIX9_PRIVILEGESTATUS_MASK                (0x1 << 4)
#define PIXENG_MATRIX9_PRIVILEGESTATUS_VAL(x)              (((x) << PIXENG_MATRIX9_PRIVILEGESTATUS_SHIFT) & PIXENG_MATRIX9_PRIVILEGESTATUS_MASK)
#define PIXENG_MATRIX9_LOCKSTATUS_SHIFT                    0
#define PIXENG_MATRIX9_LOCKSTATUS_MASK                     (0x1 << 0)
#define PIXENG_MATRIX9_LOCKSTATUS_VAL(x)                   (((x) << PIXENG_MATRIX9_LOCKSTATUS_SHIFT) & PIXENG_MATRIX9_LOCKSTATUS_MASK)

/* pixeng_matrix9_StaticControl - Color Matrix static control register */
#define PIXENG_MATRIX9_SHDEN_SHIFT                         0
#define PIXENG_MATRIX9_SHDEN_MASK                          (0x1 << 0)
#define PIXENG_MATRIX9_SHDEN_VAL(x)                        (((x) << PIXENG_MATRIX9_SHDEN_SHIFT) & PIXENG_MATRIX9_SHDEN_MASK)

/* pixeng_matrix9_Control - Color Matrix control register */
#define PIXENG_MATRIX9_ALPHAINVERT_SHIFT                   5
#define PIXENG_MATRIX9_ALPHAINVERT_MASK                    (0x1 << 5)
#define PIXENG_MATRIX9_ALPHAINVERT_VAL(x)                  (((x) << PIXENG_MATRIX9_ALPHAINVERT_SHIFT) & PIXENG_MATRIX9_ALPHAINVERT_MASK)
#define PIXENG_MATRIX9_ALPHAMASK_SHIFT                     4
#define PIXENG_MATRIX9_ALPHAMASK_MASK                      (0x1 << 4)
#define PIXENG_MATRIX9_ALPHAMASK_VAL(x)                    (((x) << PIXENG_MATRIX9_ALPHAMASK_SHIFT) & PIXENG_MATRIX9_ALPHAMASK_MASK)
#define PIXENG_MATRIX9_MODE_SHIFT                          0
#define PIXENG_MATRIX9_MODE_MASK                           (0x3 << 0)
#define PIXENG_MATRIX9_MODE_VAL(x)                         (((x) << PIXENG_MATRIX9_MODE_SHIFT) & PIXENG_MATRIX9_MODE_MASK)
#define PIXENG_MATRIX9_MODE_NEUTRAL                        0x0
#define PIXENG_MATRIX9_MODE_MATRIX                         0x1
#define PIXENG_MATRIX9_MODE_PREMUL                         0x2
#define PIXENG_MATRIX9_MODE_RSVD                           0x3

/* pixeng_matrix9_Red0 - Matrix values for calculation of the red output value. */
#define PIXENG_MATRIX9_A12_SHIFT                           16
#define PIXENG_MATRIX9_A12_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A12_VAL(x)                          (((x) << PIXENG_MATRIX9_A12_SHIFT) & PIXENG_MATRIX9_A12_MASK)
#define PIXENG_MATRIX9_A11_SHIFT                           0
#define PIXENG_MATRIX9_A11_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A11_VAL(x)                          (((x) << PIXENG_MATRIX9_A11_SHIFT) & PIXENG_MATRIX9_A11_MASK)

/* pixeng_matrix9_Red1 - Matrix values for calculation of the red output value. */
#define PIXENG_MATRIX9_A14_SHIFT                           16
#define PIXENG_MATRIX9_A14_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A14_VAL(x)                          (((x) << PIXENG_MATRIX9_A14_SHIFT) & PIXENG_MATRIX9_A14_MASK)
#define PIXENG_MATRIX9_A13_SHIFT                           0
#define PIXENG_MATRIX9_A13_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A13_VAL(x)                          (((x) << PIXENG_MATRIX9_A13_SHIFT) & PIXENG_MATRIX9_A13_MASK)

/* pixeng_matrix9_Green0 - Matrix values for calculation of the green output value. */
#define PIXENG_MATRIX9_A22_SHIFT                           16
#define PIXENG_MATRIX9_A22_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A22_VAL(x)                          (((x) << PIXENG_MATRIX9_A22_SHIFT) & PIXENG_MATRIX9_A22_MASK)
#define PIXENG_MATRIX9_A21_SHIFT                           0
#define PIXENG_MATRIX9_A21_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A21_VAL(x)                          (((x) << PIXENG_MATRIX9_A21_SHIFT) & PIXENG_MATRIX9_A21_MASK)

/* pixeng_matrix9_Green1 - Matrix values for calculation of the green output value. */
#define PIXENG_MATRIX9_A24_SHIFT                           16
#define PIXENG_MATRIX9_A24_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A24_VAL(x)                          (((x) << PIXENG_MATRIX9_A24_SHIFT) & PIXENG_MATRIX9_A24_MASK)
#define PIXENG_MATRIX9_A23_SHIFT                           0
#define PIXENG_MATRIX9_A23_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A23_VAL(x)                          (((x) << PIXENG_MATRIX9_A23_SHIFT) & PIXENG_MATRIX9_A23_MASK)

/* pixeng_matrix9_Blue0 - Matrix values for calculation of the blue output value. */
#define PIXENG_MATRIX9_A32_SHIFT                           16
#define PIXENG_MATRIX9_A32_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A32_VAL(x)                          (((x) << PIXENG_MATRIX9_A32_SHIFT) & PIXENG_MATRIX9_A32_MASK)
#define PIXENG_MATRIX9_A31_SHIFT                           0
#define PIXENG_MATRIX9_A31_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A31_VAL(x)                          (((x) << PIXENG_MATRIX9_A31_SHIFT) & PIXENG_MATRIX9_A31_MASK)

/* pixeng_matrix9_Blue1 - Matrix values for calculation of the blue output value. */
#define PIXENG_MATRIX9_A34_SHIFT                           16
#define PIXENG_MATRIX9_A34_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A34_VAL(x)                          (((x) << PIXENG_MATRIX9_A34_SHIFT) & PIXENG_MATRIX9_A34_MASK)
#define PIXENG_MATRIX9_A33_SHIFT                           0
#define PIXENG_MATRIX9_A33_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A33_VAL(x)                          (((x) << PIXENG_MATRIX9_A33_SHIFT) & PIXENG_MATRIX9_A33_MASK)

/* pixeng_matrix9_Alpha0 - Matrix values for calculation of the alpha output value. */
#define PIXENG_MATRIX9_A42_SHIFT                           16
#define PIXENG_MATRIX9_A42_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A42_VAL(x)                          (((x) << PIXENG_MATRIX9_A42_SHIFT) & PIXENG_MATRIX9_A42_MASK)
#define PIXENG_MATRIX9_A41_SHIFT                           0
#define PIXENG_MATRIX9_A41_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A41_VAL(x)                          (((x) << PIXENG_MATRIX9_A41_SHIFT) & PIXENG_MATRIX9_A41_MASK)

/* pixeng_matrix9_Alpha1 - Matrix values for calculation of the alpha output value. */
#define PIXENG_MATRIX9_A44_SHIFT                           16
#define PIXENG_MATRIX9_A44_MASK                            (0x1FFF << 16)
#define PIXENG_MATRIX9_A44_VAL(x)                          (((x) << PIXENG_MATRIX9_A44_SHIFT) & PIXENG_MATRIX9_A44_MASK)
#define PIXENG_MATRIX9_A43_SHIFT                           0
#define PIXENG_MATRIX9_A43_MASK                            (0x1FFF << 0)
#define PIXENG_MATRIX9_A43_VAL(x)                          (((x) << PIXENG_MATRIX9_A43_SHIFT) & PIXENG_MATRIX9_A43_MASK)

/* pixeng_matrix9_OffsetVector0 - Offset vectors for red and green output. */
#define PIXENG_MATRIX9_C2_SHIFT                            16
#define PIXENG_MATRIX9_C2_MASK                             (0x1FFF << 16)
#define PIXENG_MATRIX9_C2_VAL(x)                           (((x) << PIXENG_MATRIX9_C2_SHIFT) & PIXENG_MATRIX9_C2_MASK)
#define PIXENG_MATRIX9_C1_SHIFT                            0
#define PIXENG_MATRIX9_C1_MASK                             (0x1FFF << 0)
#define PIXENG_MATRIX9_C1_VAL(x)                           (((x) << PIXENG_MATRIX9_C1_SHIFT) & PIXENG_MATRIX9_C1_MASK)

/* pixeng_matrix9_OffsetVector1 - Offset vectors for blue and alpha output. */
#define PIXENG_MATRIX9_C4_SHIFT                            16
#define PIXENG_MATRIX9_C4_MASK                             (0x1FFF << 16)
#define PIXENG_MATRIX9_C4_VAL(x)                           (((x) << PIXENG_MATRIX9_C4_SHIFT) & PIXENG_MATRIX9_C4_MASK)
#define PIXENG_MATRIX9_C3_SHIFT                            0
#define PIXENG_MATRIX9_C3_MASK                             (0x1FFF << 0)
#define PIXENG_MATRIX9_C3_VAL(x)                           (((x) << PIXENG_MATRIX9_C3_SHIFT) & PIXENG_MATRIX9_C3_MASK)

/* pixeng_matrix9_LastControlWord - Value of last received control word, for debugging. */
#define PIXENG_MATRIX9_L_VAL_SHIFT                         0
#define PIXENG_MATRIX9_L_VAL_MASK                          (0xFFFFFFFF << 0)
#define PIXENG_MATRIX9_L_VAL_VAL(x)                        (((x) << PIXENG_MATRIX9_L_VAL_SHIFT) & PIXENG_MATRIX9_L_VAL_MASK)

#endif /* _DISPLAY__SEERIS__MATRIX_REGISTERS_H_*/
