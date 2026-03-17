/*
 * Copyright 2024, 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <devtree.h>
#include <dtb_user.h>
#include <devtree_user_import.h>
#include <imx95_g2d_dpu_res_mgr.h>
#include <imx95_g2d_dpu_server.h>
#include <DISPLAY_BLITIRQ.h>

RESOURCE_TRY_IMPORT(G2dDpuResIodHandle, "g2d_dpu_iod");
RESOURCE_TRY_IMPORT(G2dDpuResHandle, "G2D_DPU[0]");

static DevTree_ImportContext G2dDpuContext = {
    .Name = "G2D_DPU",
};

static DevTree_ImportData DevData;

void g2d_dpu_irq_handler(void *Cookie)
{
    if (Cookie == NULL)
    {
        return;
    }
    struct g2d_dpu_descriptor* g2d_dpu_descriptor = (struct g2d_dpu_descriptor*)Cookie;

    IMXDPUV2_BE_TRACE_IRQ("%s:%d irq:%x\n", __FUNCTION__, __LINE__, irq);

    if (g2d_dpu_descriptor->imx_dpu == NULL)
    {
        printf("Wrong imx_dpu address - interrupt cannot be resolved!\n");
        return;
    }
    uint32_t irq_status = imxdpuv2_be_read(g2d_dpu_descriptor->imx_dpu, BLITIRQ_INTERRUPTSTATUS0);
    if (irq_status & (1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE))
    {
        imxdpuv2_be_write(g2d_dpu_descriptor->imx_dpu, BLITIRQ_INTERRUPTCLEAR0, 1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE);
        asm("dsb sy");
    }

    (void)ReleaseSemaphore(g2d_dpu_descriptor->sem_irq);
    return;
}

Object g2d_dpu_event_handler(Value identification)
{
    struct g2d_dpu_isr_data *dpu_isr_data = (struct g2d_dpu_isr_data*)identification;

    /* Call the IRQ handler */
    DevTree_InterruptImporter_HandleEvent(dpu_isr_data->interrupt_importer);

    return dpu_isr_data->event_object;
}

struct g2d_dpu_descriptor* g2d_dpu_init_ghs(void)
{
    Error E;
    struct DevTree_NodeStruct node = {0};
    const fdt_header *hdr = (fdt_header *)DTB_GetRoDTB();
    const char *nvm_pool_compatible[] = {"nxp,imx95-dpu", "nxp,imx952-dpu", (const char*)NULL};
    const fdt_node *fnode = (fdt_node*)DTB_FindFirstCompatibleNode(hdr, nvm_pool_compatible, NULL);
    Value dpu_version = 0;
    struct g2d_dpu_descriptor *g2d_dpu_descriptor = NULL;

    /* Get g2d_dpu node from devicetree */
    E = DTB_Node_GetNodePath(fnode, hdr, &node.path, NULL, 0);
    if (E != Success)
    {
        printf("g2d_dpu node path wasn't resolved!\n");
        goto Error;
    }

    /* Prepare g2d_dpu_descriptor */
    g2d_dpu_descriptor = malloc(sizeof(struct g2d_dpu_descriptor));
    if (g2d_dpu_descriptor == NULL)
    {
        printf("Could not allocate memory for g2d_dpu_descriptor!\n");
        goto Error;
    }

    g2d_dpu_descriptor->isr_data = NULL;
    g2d_dpu_descriptor->sem_irq = NULL;
    g2d_dpu_descriptor->reg_address_virt = 0U;
    g2d_dpu_descriptor->iod = NULLIODevice;
    g2d_dpu_descriptor->imx_dpu = NULL;

    /* Create semaphore for interrupts handling*/
    E = CreateSemaphore(0, &(g2d_dpu_descriptor->sem_irq));
    if (E != Success)
    {
        printf("Failed to create g2d_dpu irq semaphore!\n");
        goto Error;
    }

    /* Request and store g2d_dpu IOD */
    g2d_dpu_descriptor->iod = (IODevice) TryToResolveResourceByName("g2d_dpu_iod");
    if (g2d_dpu_descriptor->iod == NULLIODevice)
    {
        printf("Failed to read g2d_dpu iod info!\n");
        goto Error;
    }

    /* Import the DevTree Context */
    E = DevTree_Node_ImportContext(&node, &G2dDpuContext, &DevData);
    if (E != Success)
    {
        printf("Failed to import device context!\n");
        goto Error;
    }

    /* The registers were mapped by import */
    g2d_dpu_descriptor->reg_address_virt = DevData.Registers[0].First;

    /* Determine dpuv2 version */
    E = ReadIODeviceRegister(g2d_dpu_descriptor->iod, DPU_GET_VERSION, &dpu_version);
    if (E != Success)
    {
        printf("Failed to determine dpu version!\n");
        goto Error;
    }
    if ((dpu_version != 1) && (dpu_version != 2))
    {
        printf("Unexpected dpu version %d received\n", (int)dpu_version);
        goto Error;
    }
    g2d_dpu_descriptor->dpu_version = (uint16_t)dpu_version;

    /* Enable interrupts */
    g2d_dpu_descriptor->isr_data = malloc(sizeof(struct g2d_dpu_isr_data));
    if (g2d_dpu_descriptor->isr_data == NULL)
    {
        printf("Could not allocate memory for isr data!\n");
        goto Error;
    }

    g2d_dpu_descriptor->isr_data->reserved = 0U;
    g2d_dpu_descriptor->isr_data->interrupt_handler = g2d_dpu_event_handler;
    g2d_dpu_descriptor->isr_data->irq_activity = NULL;
    g2d_dpu_descriptor->isr_data->event_object = NULL;
    g2d_dpu_descriptor->isr_data->interrupt_importer = NULL;
    g2d_dpu_descriptor->isr_data->data_ptr = g2d_dpu_descriptor;
    g2d_dpu_descriptor->isr_data->interrupt_importer = DevData.Interrupts[G2D_DPU_STORE9_SEQCOMPLETE];

    /* Import interrupts */
    E = DevTree_InterruptImporter_Init(g2d_dpu_descriptor->isr_data->interrupt_importer,
                       g2d_dpu_irq_handler, g2d_dpu_descriptor, NULL, &g2d_dpu_descriptor->isr_data->event_object);
    if (E != Success)
    {
        printf("Failed to fetch interrupts!\n");
        goto Error;
    }

    /* Enable the interrupt importer */
    DevTree_InterruptImporter_Enable(g2d_dpu_descriptor->isr_data->interrupt_importer);

    E = CreateActivity(CurrentTask(), G2D_DPU_ACTIVITY_PRIORITY, true, (Value)g2d_dpu_descriptor->isr_data, &g2d_dpu_descriptor->isr_data->irq_activity);
    if (E != Success)
    {
        printf("Could not create interrupt activity task!\n");
        goto Error;
    }

    E = AsynchronousReceive(g2d_dpu_descriptor->isr_data->irq_activity, g2d_dpu_descriptor->isr_data->event_object, NULL);
    if (E != Success)
    {
        printf("Did not start interrupts!\n");
        goto Error;
    }

    g2d_dpu_descriptor->imx_dpu = malloc(sizeof(imxdpuv2_info));
    if (g2d_dpu_descriptor->imx_dpu == NULL)
    {
        printf("Could not allocate memory for imx_dpu data!\n");
        goto Error;
    }

    g2d_dpu_descriptor->imx_dpu->blit_scheduled = false;

    free(node.path);
    return g2d_dpu_descriptor;

Error:
    if (node.path != NULL)
    {
        free(node.path);
    }
    if (g2d_dpu_descriptor == NULL)
    {
        return NULL;
    }
    if (g2d_dpu_descriptor->sem_irq != NULL)
    {
        CloseSemaphore(g2d_dpu_descriptor->sem_irq);
    }
    if (g2d_dpu_descriptor->isr_data != NULL)
    {
        free(g2d_dpu_descriptor->isr_data);
        g2d_dpu_descriptor->isr_data = NULL;
    }
    if (g2d_dpu_descriptor->imx_dpu != NULL)
    {
        free(g2d_dpu_descriptor->imx_dpu);
        g2d_dpu_descriptor->imx_dpu = NULL;
    }
    if (g2d_dpu_descriptor != NULL)
    {
        free(g2d_dpu_descriptor);
        g2d_dpu_descriptor = NULL;
    }

    return NULL;
}
