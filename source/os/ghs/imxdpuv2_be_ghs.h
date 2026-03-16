/*
 * Copyright 2024-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef G2D_DPU_IMXDPUV2_BE_GHS_H
#define G2D_DPU_IMXDPUV2_BE_GHS_H

#include <stdbool.h>
#include <imxdpuv2_be.h>

#ifndef IMXDPUV2_MAX_NUM
    #define IMXDPUV2_MAX_NUM                    1
#endif

#define WORD_SIZE                               4

#define IMXDPUV2_BE_TRACE(fmt, ...)
#define IMXDPUV2_BE_TRACE_REG(fmt, ...)
#define IMXDPUV2_BE_TRACE_IRQ(fmt, ...)

#define MINUS_CMDSEQ_FIFO_SPACE_THRESHOLD       192

#define CMD_SEQUENCER_STORE9_SHDLOAD            0
#define CMD_SEQUENCER_STORE9_FRAMECOMPLETE      1
#define CMD_SEQUENCER_STORE9_SEQCOMPLETE        2
#define CMD_SEQUENCER_SYNC(level, id) (0x20000000 | (((level) > 0)?0x100:0) | ((id) & 0xFF))

#define IMXDPUV2_IOC_BLIT       IMXDPUV1_IOC_BLIT
#define IMXDPUV2_IOC_WAIT       IMXDPUV1_IOC_WAIT
#define IMXDPUV2_IOC_GET_PARAM  IMXDPUV1_IOC_GET_PARAM

/* 3.4.1 Add a command to the command FIFO, pg104.
 * You can do a bulk WRITE when the modified registers are mapped at consecutive addresses.
 */
#define CMD_SEQUENCER_REG_WRITE(data_count) (0x14000000+(data_count))
/* 3.4.3.7 SYNC – Wait for hardware event
* The id field in the operand can be any from column CmdSeq given in the Command Sequencer Sync Status Map.
* SYSSTATUS is equivalent to the following signals:
*   [id 0..48 = Interrupt events]
*   [id 49..52 = HW status signals]
*   [id 53..95 = Shadow load status]
* Operation:
*   while ((SYSSTATUS[id] != level)
*     wait
*/

typedef struct imxdpuv2_info_t
{
    int dpu_index;
    void *regs_base;
    bool blit_scheduled;
} imxdpuv2_info;

#define CMDSEQ_BUFFER_SIZE 0x10000

static inline uint32_t imxdpuv2_be_read(imxdpuv2_info *imxdpu, uint32_t offset)
{
    uint32_t val = *(volatile uint32_t *) (imxdpu->regs_base + offset);
    IMXDPUV2_BE_TRACE_REG("##read reg 0x%08x --> val 0x%08x\n", (uint32_t)offset, (uint32_t)val);
    return val;
}

static inline void imxdpuv2_be_write(imxdpuv2_info *imxdpu, uint32_t offset, uint32_t value)
{
    *(volatile uint32_t *) (imxdpu->regs_base + offset) = value;
    IMXDPUV2_BE_TRACE_REG("##write reg 0x%08x <-- val 0x%08x\n", (uint32_t)offset, (uint32_t)value);
}

int  imxdpuv2_be_cs_blit(imxdpuv2_info *imxdpu, struct be_blit_cfg *cfg);
int  imxdpuv2_be_wait_complete(imxdpuv2_info *imxdpu);
int  imxdpuv2_be_load(imxdpuv2_info *imxdpu, struct be_blit_cfg *blit);
int  imxdpuv2_be_wait(imxdpuv2_info *imxdpu);
void imxdpuv2_be_init_units_setup(imxdpuv2_info *imxdpu);

int  imxdpuv2_cs_static_setup(imxdpuv2_info *imxdpu, uint16_t dpu_version);
int  imxdpuv2_cs_wait_idle(imxdpuv2_info *imxdpu, uint16_t fifospace);

int  imxdpuv2_be_open(const char *devname, int reading, ...);
int  imxdpuv2_be_close(int fd);
int  imxdpuv2_be_ioctl(int fd, unsigned long cmd, ...);

#endif /* G2D_DPU_IMXDPUV2_BE_GHS_H */
