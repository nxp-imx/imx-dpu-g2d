/*
 * Copyright 2024-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 *
 */

#ifndef G2D_DPU_RES_MGR_H
#define G2D_DPU_RES_MGR_H

#include <devtree.h>
#include <imxdpuv2_be_ghs.h>

#define G2D_DPU_TRANSLATE_ADDRESS      0x40UL
#define DPU_GET_VERSION                0x80000000

#define G2D_DPU_ACTIVITY_PRIORITY       5
#define G2D_DPU_STORE9_SEQCOMPLETE      2

#define g2dFALSE                        0
#define g2dTRUE                         1

/* G2D DPU descriptor */
struct g2d_dpu_descriptor
{
    /* G2D DPU ISR data */
    struct g2d_dpu_isr_data *isr_data;
    /* Interrupts semaphore */
    Semaphore sem_irq;
    /* G2D DPU Base Virtual address */
    Address reg_address_virt;
    /* G2D DPU IODevice */
    IODevice iod;
    /* IMX DPU info */
    imxdpuv2_info* imx_dpu;
    /* DPU version */
    uint16_t dpu_version;
};

/* G2D DPU ISR data structure*/
struct g2d_dpu_isr_data
{
    /* Reserved item to handle interrupt activity */
    Address reserved;
    /* Interrupt handler */
    Object (*interrupt_handler)(Value);
    /* IRQ Activity */
    Activity irq_activity;
    /* Event object for IRQ handling */
    Object event_object;
    /* IRQ Importer */
    struct DevTree_InterruptImporter *interrupt_importer;
    /* G2D DPU descriptor data */
    struct g2d_dpu_descriptor *data_ptr;
};

void g2d_dpu_irq_handler(void *Cookie);
Object g2d_dpu_event_handler(Value identification);
struct g2d_dpu_descriptor* g2d_dpu_init_ghs(void);

#endif /* G2D_DPU_RES_MGR_H */
