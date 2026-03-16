/*
 * Copyright 2024 NXP
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef _DISPLAY__SEERIS__CMDSEQ_CMDSEQ_REGISTERS_H_
#define _DISPLAY__SEERIS__CMDSEQ_CMDSEQ_REGISTERS_H_

/* Offset of the register block */
#define CMDSEQ_OFFSET                                      0x10000

/* cmdseq registers */
#define CMDSEQ_HIF0                                        (CMDSEQ_OFFSET + 0x0)
#define CMDSEQ_HIF1                                        (CMDSEQ_OFFSET + 0x4)
#define CMDSEQ_HIF2                                        (CMDSEQ_OFFSET + 0x8)
#define CMDSEQ_HIF3                                        (CMDSEQ_OFFSET + 0xC)
#define CMDSEQ_HIF4                                        (CMDSEQ_OFFSET + 0x10)
#define CMDSEQ_HIF5                                        (CMDSEQ_OFFSET + 0x14)
#define CMDSEQ_HIF6                                        (CMDSEQ_OFFSET + 0x18)
#define CMDSEQ_HIF7                                        (CMDSEQ_OFFSET + 0x1C)
#define CMDSEQ_HIF8                                        (CMDSEQ_OFFSET + 0x20)
#define CMDSEQ_HIF9                                        (CMDSEQ_OFFSET + 0x24)
#define CMDSEQ_HIF10                                       (CMDSEQ_OFFSET + 0x28)
#define CMDSEQ_HIF11                                       (CMDSEQ_OFFSET + 0x2C)
#define CMDSEQ_HIF12                                       (CMDSEQ_OFFSET + 0x30)
#define CMDSEQ_HIF13                                       (CMDSEQ_OFFSET + 0x34)
#define CMDSEQ_HIF14                                       (CMDSEQ_OFFSET + 0x38)
#define CMDSEQ_HIF15                                       (CMDSEQ_OFFSET + 0x3C)
#define CMDSEQ_HIF16                                       (CMDSEQ_OFFSET + 0x40)
#define CMDSEQ_HIF17                                       (CMDSEQ_OFFSET + 0x44)
#define CMDSEQ_HIF18                                       (CMDSEQ_OFFSET + 0x48)
#define CMDSEQ_HIF19                                       (CMDSEQ_OFFSET + 0x4C)
#define CMDSEQ_HIF20                                       (CMDSEQ_OFFSET + 0x50)
#define CMDSEQ_HIF21                                       (CMDSEQ_OFFSET + 0x54)
#define CMDSEQ_HIF22                                       (CMDSEQ_OFFSET + 0x58)
#define CMDSEQ_HIF23                                       (CMDSEQ_OFFSET + 0x5C)
#define CMDSEQ_HIF24                                       (CMDSEQ_OFFSET + 0x60)
#define CMDSEQ_HIF25                                       (CMDSEQ_OFFSET + 0x64)
#define CMDSEQ_HIF26                                       (CMDSEQ_OFFSET + 0x68)
#define CMDSEQ_HIF27                                       (CMDSEQ_OFFSET + 0x6C)
#define CMDSEQ_HIF28                                       (CMDSEQ_OFFSET + 0x70)
#define CMDSEQ_HIF29                                       (CMDSEQ_OFFSET + 0x74)
#define CMDSEQ_HIF30                                       (CMDSEQ_OFFSET + 0x78)
#define CMDSEQ_HIF31                                       (CMDSEQ_OFFSET + 0x7C)
#define CMDSEQ_HIF32                                       (CMDSEQ_OFFSET + 0x80)
#define CMDSEQ_HIF33                                       (CMDSEQ_OFFSET + 0x84)
#define CMDSEQ_HIF34                                       (CMDSEQ_OFFSET + 0x88)
#define CMDSEQ_HIF35                                       (CMDSEQ_OFFSET + 0x8C)
#define CMDSEQ_HIF36                                       (CMDSEQ_OFFSET + 0x90)
#define CMDSEQ_HIF37                                       (CMDSEQ_OFFSET + 0x94)
#define CMDSEQ_HIF38                                       (CMDSEQ_OFFSET + 0x98)
#define CMDSEQ_HIF39                                       (CMDSEQ_OFFSET + 0x9C)
#define CMDSEQ_HIF40                                       (CMDSEQ_OFFSET + 0xA0)
#define CMDSEQ_HIF41                                       (CMDSEQ_OFFSET + 0xA4)
#define CMDSEQ_HIF42                                       (CMDSEQ_OFFSET + 0xA8)
#define CMDSEQ_HIF43                                       (CMDSEQ_OFFSET + 0xAC)
#define CMDSEQ_HIF44                                       (CMDSEQ_OFFSET + 0xB0)
#define CMDSEQ_HIF45                                       (CMDSEQ_OFFSET + 0xB4)
#define CMDSEQ_HIF46                                       (CMDSEQ_OFFSET + 0xB8)
#define CMDSEQ_HIF47                                       (CMDSEQ_OFFSET + 0xBC)
#define CMDSEQ_HIF48                                       (CMDSEQ_OFFSET + 0xC0)
#define CMDSEQ_HIF49                                       (CMDSEQ_OFFSET + 0xC4)
#define CMDSEQ_HIF50                                       (CMDSEQ_OFFSET + 0xC8)
#define CMDSEQ_HIF51                                       (CMDSEQ_OFFSET + 0xCC)
#define CMDSEQ_HIF52                                       (CMDSEQ_OFFSET + 0xD0)
#define CMDSEQ_HIF53                                       (CMDSEQ_OFFSET + 0xD4)
#define CMDSEQ_HIF54                                       (CMDSEQ_OFFSET + 0xD8)
#define CMDSEQ_HIF55                                       (CMDSEQ_OFFSET + 0xDC)
#define CMDSEQ_HIF56                                       (CMDSEQ_OFFSET + 0xE0)
#define CMDSEQ_HIF58                                       (CMDSEQ_OFFSET + 0xE8)
#define CMDSEQ_HIF59                                       (CMDSEQ_OFFSET + 0xEC)
#define CMDSEQ_HIF60                                       (CMDSEQ_OFFSET + 0xF0)
#define CMDSEQ_HIF61                                       (CMDSEQ_OFFSET + 0xF4)
#define CMDSEQ_HIF62                                       (CMDSEQ_OFFSET + 0xF8)
#define CMDSEQ_HIF63                                       (CMDSEQ_OFFSET + 0xFC)

#ifndef CMDSEQ_LOCKUNLOCKHIF
#define CMDSEQ_LOCKUNLOCKHIF                               (CMDSEQ_OFFSET + 0x100)
#endif
#define CMDSEQ_LOCKSTATUSHIF                               (CMDSEQ_OFFSET + 0x104)

#ifndef CMDSEQ_LOCKUNLOCK
#define CMDSEQ_LOCKUNLOCK                                  (CMDSEQ_OFFSET + 0x180)
#endif
#define CMDSEQ_LOCKSTATUS                                  (CMDSEQ_OFFSET + 0x184)
#ifndef CMDSEQ_BUFFERADDRESS
#define CMDSEQ_BUFFERADDRESS                               (CMDSEQ_OFFSET + 0x188)
#endif
#define CMDSEQ_BUFFERADDRESSMSB                            (CMDSEQ_OFFSET + 0x18C)
#ifndef CMDSEQ_BUFFERSIZE
#define CMDSEQ_BUFFERSIZE                                  (CMDSEQ_OFFSET + 0x190)
#endif
#define CMDSEQ_WATERMARKCONTROL                            (CMDSEQ_OFFSET + 0x194)
#ifndef CMDSEQ_CONTROL
#define CMDSEQ_CONTROL                                     (CMDSEQ_OFFSET + 0x198)
#endif
#ifndef CMDSEQ_STATUS
#define CMDSEQ_STATUS                                      (CMDSEQ_OFFSET + 0x19C)
#endif
#define CMDSEQ_PREFETCHWINDOWSTART                         (CMDSEQ_OFFSET + 0x1A0)
#define CMDSEQ_PREFETCHWINDOWSTARTMSB                      (CMDSEQ_OFFSET + 0x1A4)
#define CMDSEQ_PREFETCHWINDOWEND                           (CMDSEQ_OFFSET + 0x1A8)
#define CMDSEQ_PREFETCHWINDOWENDMSB                        (CMDSEQ_OFFSET + 0x1AC)

/* cmdseq_HIFx - Command input buffer */
#define CMDSEQ_COMMANDFIFO_SHIFT                           0
#define CMDSEQ_COMMANDFIFO_MASK                            (0xFFFFFFFF << 0)
#define CMDSEQ_COMMANDFIFO_VAL(x)                          (((x) << CMDSEQ_COMMANDFIFO_SHIFT) & CMDSEQ_COMMANDFIFO_MASK)


/* cmdseq_LockUnlockHIF - Register to change the protection status of this address block. */
#define CMDSEQ_LOCKUNLOCKHIF_SHIFT                         0
#define CMDSEQ_LOCKUNLOCKHIF_MASK                          (0xFFFFFFFF << 0)
#define CMDSEQ_LOCKUNLOCKHIF_VAL(x)                        (((x) << CMDSEQ_LOCKUNLOCKHIF_SHIFT) & CMDSEQ_LOCKUNLOCKHIF_MASK)
#define CMDSEQ_LOCKUNLOCKHIF_LOCK_KEY                      0x5651F763
#define CMDSEQ_LOCKUNLOCKHIF_UNLOCK_KEY                    0x691DB936
#define CMDSEQ_LOCKUNLOCKHIF_PRIVILEGE_KEY                 0xAEE95CDC
#define CMDSEQ_LOCKUNLOCKHIF_UNPRIVILEGE_KEY               0xB5E2466E
#define CMDSEQ_LOCKUNLOCKHIF_FREEZE_KEY                    0xFBE8B1E6

/* cmdseq_LockStatusHIF - Protection status of this address block. */
#define CMDSEQ_FREEZESTATUSHIF_SHIFT                       8
#define CMDSEQ_FREEZESTATUSHIF_MASK                        (0x1 << 8)
#define CMDSEQ_FREEZESTATUSHIF_VAL(x)                      (((x) << CMDSEQ_FREEZESTATUSHIF_SHIFT) & CMDSEQ_FREEZESTATUSHIF_MASK)
#define CMDSEQ_PRIVILEGESTATUSHIF_SHIFT                    4
#define CMDSEQ_PRIVILEGESTATUSHIF_MASK                     (0x1 << 4)
#define CMDSEQ_PRIVILEGESTATUSHIF_VAL(x)                   (((x) << CMDSEQ_PRIVILEGESTATUSHIF_SHIFT) & CMDSEQ_PRIVILEGESTATUSHIF_MASK)
#define CMDSEQ_LOCKSTATUSHIF_SHIFT                         0
#define CMDSEQ_LOCKSTATUSHIF_MASK                          (0x1 << 0)
#define CMDSEQ_LOCKSTATUSHIF_VAL(x)                        (((x) << CMDSEQ_LOCKSTATUSHIF_SHIFT) & CMDSEQ_LOCKSTATUSHIF_MASK)

/* cmdseq_LockUnlock - Register to change the protection status of this address block. */
#define CMDSEQ_LOCKUNLOCK_SHIFT                            0
#define CMDSEQ_LOCKUNLOCK_MASK                             (0xFFFFFFFF << 0)
#define CMDSEQ_LOCKUNLOCK_VAL(x)                           (((x) << CMDSEQ_LOCKUNLOCK_SHIFT) & CMDSEQ_LOCKUNLOCK_MASK)
#define CMDSEQ_LOCKUNLOCK_LOCK_KEY                         0x5651F763
#define CMDSEQ_LOCKUNLOCK_UNLOCK_KEY                       0x691DB936
#define CMDSEQ_LOCKUNLOCK_PRIVILEGE_KEY                    0xAEE95CDC
#define CMDSEQ_LOCKUNLOCK_UNPRIVILEGE_KEY                  0xB5E2466E
#define CMDSEQ_LOCKUNLOCK_FREEZE_KEY                       0xFBE8B1E6

/* cmdseq_LockStatus - Protection status of this address block. */
#define CMDSEQ_FREEZESTATUS_SHIFT                          8
#define CMDSEQ_FREEZESTATUS_MASK                           (0x1 << 8)
#define CMDSEQ_FREEZESTATUS_VAL(x)                         (((x) << CMDSEQ_FREEZESTATUS_SHIFT) & CMDSEQ_FREEZESTATUS_MASK)
#define CMDSEQ_PRIVILEGESTATUS_SHIFT                       4
#define CMDSEQ_PRIVILEGESTATUS_MASK                        (0x1 << 4)
#define CMDSEQ_PRIVILEGESTATUS_VAL(x)                      (((x) << CMDSEQ_PRIVILEGESTATUS_SHIFT) & CMDSEQ_PRIVILEGESTATUS_MASK)
#define CMDSEQ_LOCKSTATUS_SHIFT                            0
#define CMDSEQ_LOCKSTATUS_MASK                             (0x1 << 0)
#define CMDSEQ_LOCKSTATUS_VAL(x)                           (((x) << CMDSEQ_LOCKSTATUS_SHIFT) & CMDSEQ_LOCKSTATUS_MASK)

/* cmdseq_BufferAddress - Command buffer address register */
#define CMDSEQ_ADDR_SHIFT                                  5
#define CMDSEQ_ADDR_MASK                                   (0x7FFFFFF << 5)
#define CMDSEQ_ADDR_VAL(x)                                 (((x) << CMDSEQ_ADDR_SHIFT) & CMDSEQ_ADDR_MASK)
#define CMDSEQ_LOCAL_SHIFT                                 0
#define CMDSEQ_LOCAL_MASK                                  (0x1 << 0)
#define CMDSEQ_LOCAL_VAL(x)                                (((x) << CMDSEQ_LOCAL_SHIFT) & CMDSEQ_LOCAL_MASK)

/* cmdseq_BufferAddressMSB - Command buffer address register */
#define CMDSEQ_ADDRMSB_SHIFT                               0
#define CMDSEQ_ADDRMSB_MASK                                (0xFF << 0)
#define CMDSEQ_ADDRMSB_VAL(x)                              (((x) << CMDSEQ_ADDRMSB_SHIFT) & CMDSEQ_ADDRMSB_MASK)

/* cmdseq_BufferSize - Command buffer size register */
#define CMDSEQ_SIZE_SHIFT                                  3
#define CMDSEQ_SIZE_MASK                                   (0x1FFF << 3)
#define CMDSEQ_SIZE_VAL(x)                                 (((x) << CMDSEQ_SIZE_SHIFT) & CMDSEQ_SIZE_MASK)

/* cmdseq_WatermarkControl - Watermark Control register */
#define CMDSEQ_HIGHWM_SHIFT                                16
#define CMDSEQ_HIGHWM_MASK                                 (0xFFFF << 16)
#define CMDSEQ_HIGHWM_VAL(x)                               (((x) << CMDSEQ_HIGHWM_SHIFT) & CMDSEQ_HIGHWM_MASK)
#define CMDSEQ_LOWWM_SHIFT                                 0
#define CMDSEQ_LOWWM_MASK                                  (0xFFFF << 0)
#define CMDSEQ_LOWWM_VAL(x)                                (((x) << CMDSEQ_LOWWM_SHIFT) & CMDSEQ_LOWWM_MASK)

/* cmdseq_Control - Control register */
#define CMDSEQ_CLEAR_SHIFT                                 4
#define CMDSEQ_CLEAR_MASK                                  (0x1 << 4)
#define CMDSEQ_CLEAR_VAL(x)                                (((x) << CMDSEQ_CLEAR_SHIFT) & CMDSEQ_CLEAR_MASK)
#define CMDSEQ_CLRCMDBUF_SHIFT                             3
#define CMDSEQ_CLRCMDBUF_MASK                              (0x1 << 3)
#define CMDSEQ_CLRCMDBUF_VAL(x)                            (((x) << CMDSEQ_CLRCMDBUF_SHIFT) & CMDSEQ_CLRCMDBUF_MASK)
#define CMDSEQ_CLRRBUF_SHIFT                               2
#define CMDSEQ_CLRRBUF_MASK                                (0x1 << 2)
#define CMDSEQ_CLRRBUF_VAL(x)                              (((x) << CMDSEQ_CLRRBUF_SHIFT) & CMDSEQ_CLRRBUF_MASK)
#define CMDSEQ_CLRAXIW_SHIFT                               0
#define CMDSEQ_CLRAXIW_MASK                                (0x1 << 0)
#define CMDSEQ_CLRAXIW_VAL(x)                              (((x) << CMDSEQ_CLRAXIW_SHIFT) & CMDSEQ_CLRAXIW_MASK)

/* cmdseq_Status - Status register */
#define CMDSEQ_ERRORHALT_SHIFT                             31
#define CMDSEQ_ERRORHALT_MASK                              (0x1 << 31)
#define CMDSEQ_ERRORHALT_VAL(x)                            (((x) << CMDSEQ_ERRORHALT_SHIFT) & CMDSEQ_ERRORHALT_MASK)
#define CMDSEQ_IDLE_SHIFT                                  30
#define CMDSEQ_IDLE_MASK                                   (0x1 << 30)
#define CMDSEQ_IDLE_VAL(x)                                 (((x) << CMDSEQ_IDLE_SHIFT) & CMDSEQ_IDLE_MASK)
#define CMDSEQ_WRITEBUSY_SHIFT                             29
#define CMDSEQ_WRITEBUSY_MASK                              (0x1 << 29)
#define CMDSEQ_WRITEBUSY_VAL(x)                            (((x) << CMDSEQ_WRITEBUSY_SHIFT) & CMDSEQ_WRITEBUSY_MASK)
#define CMDSEQ_READBUSY_SHIFT                              28
#define CMDSEQ_READBUSY_MASK                               (0x1 << 28)
#define CMDSEQ_READBUSY_VAL(x)                             (((x) << CMDSEQ_READBUSY_SHIFT) & CMDSEQ_READBUSY_MASK)
#define CMDSEQ_WATCHDOG_SHIFT                              27
#define CMDSEQ_WATCHDOG_MASK                               (0x1 << 27)
#define CMDSEQ_WATCHDOG_VAL(x)                             (((x) << CMDSEQ_WATCHDOG_SHIFT) & CMDSEQ_WATCHDOG_MASK)
#define CMDSEQ_FIFOWMSTATE_SHIFT                           26
#define CMDSEQ_FIFOWMSTATE_MASK                            (0x1 << 26)
#define CMDSEQ_FIFOWMSTATE_VAL(x)                          (((x) << CMDSEQ_FIFOWMSTATE_SHIFT) & CMDSEQ_FIFOWMSTATE_MASK)
#define CMDSEQ_FIFOFULL_SHIFT                              25
#define CMDSEQ_FIFOFULL_MASK                               (0x1 << 25)
#define CMDSEQ_FIFOFULL_VAL(x)                             (((x) << CMDSEQ_FIFOFULL_SHIFT) & CMDSEQ_FIFOFULL_MASK)
#define CMDSEQ_FIFOEMPTY_SHIFT                             24
#define CMDSEQ_FIFOEMPTY_MASK                              (0x1 << 24)
#define CMDSEQ_FIFOEMPTY_VAL(x)                            (((x) << CMDSEQ_FIFOEMPTY_SHIFT) & CMDSEQ_FIFOEMPTY_MASK)
#define CMDSEQ_FIFOSPACE_SHIFT                             0
#define CMDSEQ_FIFOSPACE_MASK                              (0x1FFFF << 0)
#define CMDSEQ_FIFOSPACE_VAL(x)                            (((x) << CMDSEQ_FIFOSPACE_SHIFT) & CMDSEQ_FIFOSPACE_MASK)

/* cmdseq_PrefetchWindowStart - PrefetchWindowStart register */
#define CMDSEQ_PWSTART_SHIFT                               2
#define CMDSEQ_PWSTART_MASK                                (0x3FFFFFFF << 2)
#define CMDSEQ_PWSTART_VAL(x)                              (((x) << CMDSEQ_PWSTART_SHIFT) & CMDSEQ_PWSTART_MASK)

/* cmdseq_PrefetchWindowStartMSB - PrefetchWindowStart register MSB bits */
#define CMDSEQ_PWSTARTMSB_SHIFT                            0
#define CMDSEQ_PWSTARTMSB_MASK                             (0xFF << 0)
#define CMDSEQ_PWSTARTMSB_VAL(x)                           (((x) << CMDSEQ_PWSTARTMSB_SHIFT) & CMDSEQ_PWSTARTMSB_MASK)

/* cmdseq_PrefetchWindowEnd - PrefetchWindowEnd register */
#define CMDSEQ_PWEND_SHIFT                                 2
#define CMDSEQ_PWEND_MASK                                  (0x3FFFFFFF << 2)
#define CMDSEQ_PWEND_VAL(x)                                (((x) << CMDSEQ_PWEND_SHIFT) & CMDSEQ_PWEND_MASK)

/* cmdseq_PrefetchWindowEndMSB - PrefetchWindowEnd register MSB bits */
#define CMDSEQ_PWENDMSB_SHIFT                              0
#define CMDSEQ_PWENDMSB_MASK                               (0xFF << 0)
#define CMDSEQ_PWENDMSB_VAL(x)                             (((x) << CMDSEQ_PWENDMSB_SHIFT) & CMDSEQ_PWENDMSB_MASK)

#endif /* _DISPLAY__SEERIS__CMDSEQ_CMDSEQ_REGISTERS_H_*/
