/*
 * Copyright 2024 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _DISPLAY__SEERIS__SEERIS_MDR5_ROP9CFG_REGISTERS_H_
#define _DISPLAY__SEERIS__SEERIS_MDR5_ROP9CFG_REGISTERS_H_

/* Offset of the register block */
#define PIXENG_ROP9CFG9_OFFSET                             0x41000

/* seeris_mdr5_rop9cfg registers */
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK                     (PIXENG_ROP9CFG9_OFFSET + 0x0)
#define PIXENG_ROP9CFG_ROP9_LOCKSTATUS                     (PIXENG_ROP9CFG9_OFFSET + 0x4)
#define PIXENG_ROP9CFG_ROP9_DYNAMIC                        (PIXENG_ROP9CFG9_OFFSET + 0x8)
#define PIXENG_ROP9CFG_ROP9_STATUS                         (PIXENG_ROP9CFG9_OFFSET + 0xC)

/* pixeng_rop9cfg_rop9_LockUnlock - Register to change the protection status of this address block. */
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_SHIFT               0
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_MASK                (0xFFFFFFFF << 0)
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_VAL(x)              (((x) << PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_SHIFT) & PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_MASK)
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_LOCK_KEY            0x5651F763
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_UNLOCK_KEY          0x691DB936
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_PRIVILEGE_KEY       0xAEE95CDC
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_UNPRIVILEGE_KEY     0xB5E2466E
#define PIXENG_ROP9CFG_ROP9_LOCKUNLOCK_FREEZE_KEY          0xFBE8B1E6

/* pixeng_rop9cfg_rop9_LockStatus - Protection status of this address block. */
#define PIXENG_ROP9CFG_ROP9_FREEZESTATUS_SHIFT             8
#define PIXENG_ROP9CFG_ROP9_FREEZESTATUS_MASK              (0x1 << 8)
#define PIXENG_ROP9CFG_ROP9_FREEZESTATUS_VAL(x)            (((x) << PIXENG_ROP9CFG_ROP9_FREEZESTATUS_SHIFT) & PIXENG_ROP9CFG_ROP9_FREEZESTATUS_MASK)
#define PIXENG_ROP9CFG_ROP9_PRIVILEGESTATUS_SHIFT          4
#define PIXENG_ROP9CFG_ROP9_PRIVILEGESTATUS_MASK           (0x1 << 4)
#define PIXENG_ROP9CFG_ROP9_PRIVILEGESTATUS_VAL(x)         (((x) << PIXENG_ROP9CFG_ROP9_PRIVILEGESTATUS_SHIFT) & PIXENG_ROP9CFG_ROP9_PRIVILEGESTATUS_MASK)
#define PIXENG_ROP9CFG_ROP9_LOCKSTATUS_SHIFT               0
#define PIXENG_ROP9CFG_ROP9_LOCKSTATUS_MASK                (0x1 << 0)
#define PIXENG_ROP9CFG_ROP9_LOCKSTATUS_VAL(x)              (((x) << PIXENG_ROP9CFG_ROP9_LOCKSTATUS_SHIFT) & PIXENG_ROP9CFG_ROP9_LOCKSTATUS_MASK)

/* pixeng_rop9cfg_rop9_Dynamic - Dynamic pixel engine configuration for rop9 */
#define PIXENG_ROP9CFG_ROP9_CLKEN_SHIFT                    24
#define PIXENG_ROP9CFG_ROP9_CLKEN_MASK                     (0x3 << 24)
#define PIXENG_ROP9CFG_ROP9_CLKEN_VAL(x)                   (((x) << PIXENG_ROP9CFG_ROP9_CLKEN_SHIFT) & PIXENG_ROP9CFG_ROP9_CLKEN_MASK)
#define PIXENG_ROP9CFG_ROP9_CLKEN_DISABLE                  0x0
#define PIXENG_ROP9CFG_ROP9_CLKEN_AUTOMATIC                0x1
#define PIXENG_ROP9CFG_ROP9_CLKEN_FULL                     0x3
#define PIXENG_ROP9CFG_ROP9_TERT_SEL_SHIFT                 16
#define PIXENG_ROP9CFG_ROP9_TERT_SEL_MASK                  (0x3F << 16)
#define PIXENG_ROP9CFG_ROP9_TERT_SEL_VAL(x)                (((x) << PIXENG_ROP9CFG_ROP9_TERT_SEL_SHIFT) & PIXENG_ROP9CFG_ROP9_TERT_SEL_MASK)
#define PIXENG_ROP9CFG_ROP9_TERT_SEL_DISABLE               0x0
#define PIXENG_ROP9CFG_ROP9_TERT_SEL_FETCHROT9             0x5
#define PIXENG_ROP9CFG_ROP9_TERT_SEL_FETCHDECODE9          0x6
#define PIXENG_ROP9CFG_ROP9_SEC_SEL_SHIFT                  8
#define PIXENG_ROP9CFG_ROP9_SEC_SEL_MASK                   (0x3F << 8)
#define PIXENG_ROP9CFG_ROP9_SEC_SEL_VAL(x)                 (((x) << PIXENG_ROP9CFG_ROP9_SEC_SEL_SHIFT) & PIXENG_ROP9CFG_ROP9_SEC_SEL_MASK)
#define PIXENG_ROP9CFG_ROP9_SEC_SEL_DISABLE                0x0
#define PIXENG_ROP9CFG_ROP9_SEC_SEL_FETCHECO9              0x7
#define PIXENG_ROP9CFG_ROP9_PRIM_SEL_SHIFT                 0
#define PIXENG_ROP9CFG_ROP9_PRIM_SEL_MASK                  (0x3F << 0)
#define PIXENG_ROP9CFG_ROP9_PRIM_SEL_VAL(x)                (((x) << PIXENG_ROP9CFG_ROP9_PRIM_SEL_SHIFT) & PIXENG_ROP9CFG_ROP9_PRIM_SEL_MASK)
#define PIXENG_ROP9CFG_ROP9_PRIM_SEL_DISABLE               0x0
#define PIXENG_ROP9CFG_ROP9_PRIM_SEL_FETCHROT9             0x5
#define PIXENG_ROP9CFG_ROP9_PRIM_SEL_FETCHDECODE9          0x6

/* pixeng_rop9cfg_rop9_Status - Status information for pixel engine configuration of rop9 */
#define PIXENG_ROP9CFG_ROP9_SEL_SHIFT                      16
#define PIXENG_ROP9CFG_ROP9_SEL_MASK                       (0x7 << 16)
#define PIXENG_ROP9CFG_ROP9_SEL_VAL(x)                     (((x) << PIXENG_ROP9CFG_ROP9_SEL_SHIFT) & PIXENG_ROP9CFG_ROP9_SEL_MASK)
#define PIXENG_ROP9CFG_ROP9_SEL_DISABLE                    0x0
#define PIXENG_ROP9CFG_ROP9_SEL_STORE9                     0x1
#define PIXENG_ROP9CFG_ROP9_SEL_EXTDST0                    0x2
#define PIXENG_ROP9CFG_ROP9_SEL_EXTDST4                    0x3
#define PIXENG_ROP9CFG_ROP9_SEL_EXTDST1                    0x4
#define PIXENG_ROP9CFG_ROP9_SEL_EXTDST5                    0x5

#endif /* _DISPLAY__SEERIS__SEERIS_MDR5_ROP9CFG_REGISTERS_H_*/
