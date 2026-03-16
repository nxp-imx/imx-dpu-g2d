/*
 * Copyright 2024 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _DISPLAY__SEERIS__SEERIS_MDR5_IRQ_2_REGISTERS_H_
#define _DISPLAY__SEERIS__SEERIS_MDR5_IRQ_2_REGISTERS_H_

/* Offset of the register block */
#define BLITIRQ_OFFSET                                     0x31000

/* seeris_mdr5_irq_2 registers */
#define BLITIRQ_LOCKUNLOCK                                 (BLITIRQ_OFFSET + 0x0)
#define BLITIRQ_LOCKSTATUS                                 (BLITIRQ_OFFSET + 0x4)
#define BLITIRQ_INTERRUPTENABLE0                           (BLITIRQ_OFFSET + 0x8)
#define BLITIRQ_INTERRUPTENABLE1                           (BLITIRQ_OFFSET + 0xC)
#define BLITIRQ_INTERRUPTENABLE2                           (BLITIRQ_OFFSET + 0x10)
#define BLITIRQ_INTERRUPTPRESET0                           (BLITIRQ_OFFSET + 0x14)
#define BLITIRQ_INTERRUPTPRESET1                           (BLITIRQ_OFFSET + 0x18)
#define BLITIRQ_INTERRUPTPRESET2                           (BLITIRQ_OFFSET + 0x1C)
#define BLITIRQ_INTERRUPTCLEAR0                            (BLITIRQ_OFFSET + 0x20)
#define BLITIRQ_INTERRUPTCLEAR1                            (BLITIRQ_OFFSET + 0x24)
#define BLITIRQ_INTERRUPTCLEAR2                            (BLITIRQ_OFFSET + 0x28)
#define BLITIRQ_INTERRUPTSTATUS0                           (BLITIRQ_OFFSET + 0x2C)
#define BLITIRQ_INTERRUPTSTATUS1                           (BLITIRQ_OFFSET + 0x30)
#define BLITIRQ_INTERRUPTSTATUS2                           (BLITIRQ_OFFSET + 0x34)

/* blitirq_LockUnlock - Register to change the protection status of this address block. */
#define BLITIRQ_LOCKUNLOCK_SHIFT                           0
#define BLITIRQ_LOCKUNLOCK_MASK                            (0xFFFFFFFF << 0)
#define BLITIRQ_LOCKUNLOCK_VAL(x)                          (((x) << BLITIRQ_LOCKUNLOCK_SHIFT) & BLITIRQ_LOCKUNLOCK_MASK)
#define BLITIRQ_LOCKUNLOCK_LOCK_KEY                        0x5651F763
#define BLITIRQ_LOCKUNLOCK_UNLOCK_KEY                      0x691DB936
#define BLITIRQ_LOCKUNLOCK_PRIVILEGE_KEY                   0xAEE95CDC
#define BLITIRQ_LOCKUNLOCK_UNPRIVILEGE_KEY                 0xB5E2466E
#define BLITIRQ_LOCKUNLOCK_FREEZE_KEY                      0xFBE8B1E6

/* blitirq_LockStatus - Protection status of this address block. */
#define BLITIRQ_FREEZESTATUS_SHIFT                         8
#define BLITIRQ_FREEZESTATUS_MASK                          (0x1 << 8)
#define BLITIRQ_FREEZESTATUS_VAL(x)                        (((x) << BLITIRQ_FREEZESTATUS_SHIFT) & BLITIRQ_FREEZESTATUS_MASK)
#define BLITIRQ_PRIVILEGESTATUS_SHIFT                      4
#define BLITIRQ_PRIVILEGESTATUS_MASK                       (0x1 << 4)
#define BLITIRQ_PRIVILEGESTATUS_VAL(x)                     (((x) << BLITIRQ_PRIVILEGESTATUS_SHIFT) & BLITIRQ_PRIVILEGESTATUS_MASK)
#define BLITIRQ_LOCKSTATUS_SHIFT                           0
#define BLITIRQ_LOCKSTATUS_MASK                            (0x1 << 0)
#define BLITIRQ_LOCKSTATUS_VAL(x)                          (((x) << BLITIRQ_LOCKSTATUS_SHIFT) & BLITIRQ_LOCKSTATUS_MASK)

/* blitirq_InterruptEnable0 - Interrupt Enable register 0. */
#define BLITIRQ_INTERRUPTENABLE0_SHIFT                     0
#define BLITIRQ_INTERRUPTENABLE0_MASK                      (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTENABLE0_VAL(x)                    (((x) << BLITIRQ_INTERRUPTENABLE0_SHIFT) & BLITIRQ_INTERRUPTENABLE0_MASK)

/* blitirq_InterruptEnable1 - Interrupt Enable register 1. */
#define BLITIRQ_INTERRUPTENABLE1_SHIFT                     0
#define BLITIRQ_INTERRUPTENABLE1_MASK                      (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTENABLE1_VAL(x)                    (((x) << BLITIRQ_INTERRUPTENABLE1_SHIFT) & BLITIRQ_INTERRUPTENABLE1_MASK)

/* blitirq_InterruptEnable2 - Interrupt Enable register 2. */
#define BLITIRQ_INTERRUPTENABLE2_SHIFT                     0
#define BLITIRQ_INTERRUPTENABLE2_MASK                      (0x3FFFFF << 0)
#define BLITIRQ_INTERRUPTENABLE2_VAL(x)                    (((x) << BLITIRQ_INTERRUPTENABLE2_SHIFT) & BLITIRQ_INTERRUPTENABLE2_MASK)

/* blitirq_InterruptPreset0 - Interrupt Preset register 0 */
#define BLITIRQ_INTERRUPTPRESET0_SHIFT                     0
#define BLITIRQ_INTERRUPTPRESET0_MASK                      (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTPRESET0_VAL(x)                    (((x) << BLITIRQ_INTERRUPTPRESET0_SHIFT) & BLITIRQ_INTERRUPTPRESET0_MASK)

/* blitirq_InterruptPreset1 - Interrupt Preset register 1 */
#define BLITIRQ_INTERRUPTPRESET1_SHIFT                     0
#define BLITIRQ_INTERRUPTPRESET1_MASK                      (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTPRESET1_VAL(x)                    (((x) << BLITIRQ_INTERRUPTPRESET1_SHIFT) & BLITIRQ_INTERRUPTPRESET1_MASK)

/* blitirq_InterruptPreset2 - Interrupt Preset register 2 */
#define BLITIRQ_INTERRUPTPRESET2_SHIFT                     0
#define BLITIRQ_INTERRUPTPRESET2_MASK                      (0x3FFFFF << 0)
#define BLITIRQ_INTERRUPTPRESET2_VAL(x)                    (((x) << BLITIRQ_INTERRUPTPRESET2_SHIFT) & BLITIRQ_INTERRUPTPRESET2_MASK)

/* blitirq_InterruptClear0 - Interrupt Clear register 0 */
#define BLITIRQ_INTERRUPTCLEAR0_SHIFT                      0
#define BLITIRQ_INTERRUPTCLEAR0_MASK                       (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTCLEAR0_VAL(x)                     (((x) << BLITIRQ_INTERRUPTCLEAR0_SHIFT) & BLITIRQ_INTERRUPTCLEAR0_MASK)

/* blitirq_InterruptClear1 - Interrupt Clear register 1 */
#define BLITIRQ_INTERRUPTCLEAR1_SHIFT                      0
#define BLITIRQ_INTERRUPTCLEAR1_MASK                       (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTCLEAR1_VAL(x)                     (((x) << BLITIRQ_INTERRUPTCLEAR1_SHIFT) & BLITIRQ_INTERRUPTCLEAR1_MASK)

/* blitirq_InterruptClear2 - Interrupt Clear register 2 */
#define BLITIRQ_INTERRUPTCLEAR2_SHIFT                      0
#define BLITIRQ_INTERRUPTCLEAR2_MASK                       (0x3FFFFF << 0)
#define BLITIRQ_INTERRUPTCLEAR2_VAL(x)                     (((x) << BLITIRQ_INTERRUPTCLEAR2_SHIFT) & BLITIRQ_INTERRUPTCLEAR2_MASK)

/* blitirq_InterruptStatus0 - Interrupt Status register 0 */
#define BLITIRQ_INTERRUPTSTATUS0_SHIFT                     0
#define BLITIRQ_INTERRUPTSTATUS0_MASK                      (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTSTATUS0_VAL(x)                    (((x) << BLITIRQ_INTERRUPTSTATUS0_SHIFT) & BLITIRQ_INTERRUPTSTATUS0_MASK)

/* blitirq_InterruptStatus1 - Interrupt Status register 1 */
#define BLITIRQ_INTERRUPTSTATUS1_SHIFT                     0
#define BLITIRQ_INTERRUPTSTATUS1_MASK                      (0xFFFFFFFF << 0)
#define BLITIRQ_INTERRUPTSTATUS1_VAL(x)                    (((x) << BLITIRQ_INTERRUPTSTATUS1_SHIFT) & BLITIRQ_INTERRUPTSTATUS1_MASK)

/* blitirq_InterruptStatus2 - Interrupt Status register 2 */
#define BLITIRQ_INTERRUPTSTATUS2_SHIFT                     0
#define BLITIRQ_INTERRUPTSTATUS2_MASK                      (0x3FFFFF << 0)
#define BLITIRQ_INTERRUPTSTATUS2_VAL(x)                    (((x) << BLITIRQ_INTERRUPTSTATUS2_SHIFT) & BLITIRQ_INTERRUPTSTATUS2_MASK)

#endif /* _DISPLAY__SEERIS__SEERIS_MDR5_IRQ_2_REGISTERS_H_*/
