/*
*  Copyright 2024-2025 NXP
*
*  SPDX-License-Identifier: BSD-3-Clause
*
*  blit_cmd_seq.c
*  control the Blit Engine using the Command Sequencer (Blit configuration B)
*
*/

#if USE_COMMAND_SEQUENCER

#include <stdlib.h>
#include "MIMX9596_cm7.h"
#include "imxdpuv2_be.h"
#include "g2d_macros.h"

#define FIFO_BUFFER_SIZE (1024 * 1024 * 50)
#define MAX_COMMAND_LIST_SIZE (FIFO_BUFFER_SIZE / sizeof(uint32_t))
#define WRITE_SINGLE_COMMAND (0x14000000 + 0x1)
#define CMDSEQ_UNLOCK_KEY 0x691DB936
#define CMDSEQ_LOCK_KEY   0x5651F763
#define CMDSEQ_CONTROL_CLEAR  (1 << 4U)
#define CMDSEQ_IDLE_MASK      (1 << 30U)
#define CMDSEQ_FIFOSPACE_MASK (0x1FFFF)
#define SEQUENCE_COMPLETE_INT (1 << 22U) // CMD SEQ Software Interrupt 1 (Common Control)

struct be_blit_cfg;

static volatile uint32_t* cmd_seq_fifo     = (uint32_t*)&(DISPLAY_SEERIS->CMDSEQ_HIF[0]);
static volatile uint32_t* cmd_seq_status   = (uint32_t*)&(DISPLAY_SEERIS->CMDSEQ_STATUS);

static volatile uint32_t* interrupt_status = (uint32_t*)&(DISPLAY_SEERIS->CMDSEQIRQ_INTERRUPTSTATUS1);
static volatile uint32_t* interrupt_enable = (uint32_t*)&(DISPLAY_SEERIS->CMDSEQIRQ_INTERRUPTENABLE1);
static volatile uint32_t* interrupt_preset = (uint32_t*)&(DISPLAY_SEERIS->CMDSEQIRQ_INTERRUPTPRESET1);
static volatile uint32_t* interrupt_clear  = (uint32_t*)&(DISPLAY_SEERIS->CMDSEQIRQ_INTERRUPTCLEAR1);

int check_timeout_cmd_seq(int start_ticks, Timeout_type type)
{
    int seconds_passed = (hal_get_current_time() - start_ticks)
                                / CLOCK_TICKS_PER_SEC;

    if (seconds_passed == TIMEOUT_SECONDS)
    {
        switch (type)
        {
            case TIMEOUT_CS_IDLE:
                hal_print("Timeout (Command Sequencer): waiting for status idle\n");
                break;
            case TIMEOUT_CS_FIFOSPACE:
                hal_print("Timeout (Command Sequencer): waiting for FIFO availability\n");
                break;
            case TIMEOUT_CS_SEQCOMPLETE:
                hal_print("Timeout (Command Sequencer): waiting for the blit finished\n");
                break;
            default:
                hal_print("%s: unexpected timeout type (%d)\n", __FUNCTION__, type);
                break;
        }
        return -1;
    }
    return 0;
}

// wait until all pending instructions have been processed
static int wait_cmd_seq_idle(void)
{
    int start = hal_get_current_time();

    // poll the idle flag of CMD SEQ status
    while ((*cmd_seq_status & CMDSEQ_IDLE_MASK) == 0)
    {
        if (check_timeout_cmd_seq(start, TIMEOUT_CS_IDLE)) {
            return -1;
        }
    }

    return 0;
}

// wait until the command FIFO has space for another list
static int wait_fifospace(int list_size)
{
    int start = hal_get_current_time();

    // poll status until it returns sufficient space
    while ((*cmd_seq_status & CMDSEQ_FIFOSPACE_MASK) < list_size)
    {
        if (check_timeout_cmd_seq(start, TIMEOUT_CS_FIFOSPACE)) {
            return -1;
        }
    }

    return 0;
}

int cmd_seq_init(void)
{
    // disable lock protection for registers
    DISPLAY_SEERIS->CMDSEQ_LOCKUNLOCK = CMDSEQ_UNLOCK_KEY;
    DISPLAY_SEERIS->CMDSEQ_LOCKUNLOCKHIF = CMDSEQ_UNLOCK_KEY;

    // reset state and clear buffers
    DISPLAY_SEERIS->CMDSEQ_CONTROL = CMDSEQ_CONTROL_CLEAR;

    // setup FIFO command buffer
    void* fifo = malloc(FIFO_BUFFER_SIZE);
    if (!fifo) {
        g2d_printf("%s: fifo allocation failed\n", __FUNCTION__);
        return -1;
    }
    DISPLAY_SEERIS->CMDSEQ_BUFFERADDRESS = (uint32_t)fifo;
    DISPLAY_SEERIS->CMDSEQ_BUFFERADDRESSMSB = 0;
    DISPLAY_SEERIS->CMDSEQ_BUFFERSIZE = FIFO_BUFFER_SIZE;

    // enable a general purpose interrupt
    *interrupt_enable |= SEQUENCE_COMPLETE_INT;

    return 0;
}

int cmd_seq_deinit(void)
{
    wait_cmd_seq_idle();

    // disable and clear interrupts
    *interrupt_enable = 0;
    *interrupt_clear = SEQUENCE_COMPLETE_INT;

    DISPLAY_SEERIS->CMDSEQ_CONTROL = 0;

    void* fifo = (void*)DISPLAY_SEERIS->CMDSEQ_BUFFERADDRESS;
    if (fifo == NULL) {
        g2d_printf("%s: attempted free on NULL pointer\n", __FUNCTION__);
        return -1;
    }
    else {
        free(fifo);
        fifo = NULL;
    }

    DISPLAY_SEERIS->CMDSEQ_BUFFERADDRESS = 0;
    DISPLAY_SEERIS->CMDSEQ_BUFFERSIZE = 0;

    // enable lock protection, decrement lock counter
    DISPLAY_SEERIS->CMDSEQ_LOCKUNLOCK = CMDSEQ_LOCK_KEY;
    DISPLAY_SEERIS->CMDSEQ_LOCKUNLOCKHIF = CMDSEQ_LOCK_KEY;

    return 0;
}

// send the command list to the Command Sequencer
int blit_push_configuration(struct be_blit_cfg* blitCfg)
{
    uint32_t* cmd_list = blitCfg->cmd_list;
    uint16_t cmd_count = blitCfg->cmd_count;

    if (cmd_count > MAX_COMMAND_LIST_SIZE) {
        g2d_printf("%s: command list exceeded %d-command limit\n",
                    __FUNCTION__, MAX_COMMAND_LIST_SIZE);
        return -1;
    }

    wait_fifospace(cmd_count);

    // push each command to the FIFO buffer
    for (int i = 0; i < cmd_count; i++)
    {
        *cmd_seq_fifo = cmd_list[i];
    }

    return 0;
}

// wait for the blit finished and stored
int blit_wait_completion(void)
{
    // enable the HW handler for the sequence complete IRQ
    *cmd_seq_fifo = WRITE_SINGLE_COMMAND;
    *cmd_seq_fifo = (uint32_t)interrupt_preset;
    *cmd_seq_fifo = SEQUENCE_COMPLETE_INT;

    int start = hal_get_current_time();

    // wait for the sequence complete interrupt
    while ((*interrupt_status & SEQUENCE_COMPLETE_INT) == 0)
    {
        if(check_timeout_cmd_seq(start, TIMEOUT_CS_SEQCOMPLETE)) {
            return -1;
        }
    }

    *interrupt_clear = SEQUENCE_COMPLETE_INT;
    __DSB();

    return 0;
}

#endif
