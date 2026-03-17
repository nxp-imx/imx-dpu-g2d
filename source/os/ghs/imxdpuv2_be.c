/*
 * Copyright 2024, 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "INTEGRITY.h"
#include "bsp_export.h"
#include <errno.h>
#include <g2dExt.h>
#include <imxdpuv2_be.h>
#include <dpu-registers.h>
#include <imxdpuv2_be_ghs.h>
#include <imx95_g2d_dpu_res_mgr.h>
#include <imx95_g2d_dpu_server.h>
#include <DISPLAY_BLITTER.h>

RESOURCE_IMPORT(G2dDpu0ConnHandle_User, "G2D_DPU_0_Connection");

/**
 * Loads configuration into command sequencer fifo
 * @param imxdpu Pointer to the structure of target dpu unit
 * @param cfg config data for command sequencer
 * @return returns 0 if function ends correctly, otherwise returns error code
 */
int imxdpuv2_be_cs_blit(imxdpuv2_info *imxdpu, struct be_blit_cfg *cfg)
 {
 	uint32_t *cmd_list = cfg->cmd_list;
 	uint16_t cmd_count = cfg->cmd_count;
 	int i;

 	if (cmd_count > MAX_DPU_BLIT_COMMAND_NUM)
    {
 		printf("%s: dpu blit too many commands for CMD SEQ\n",__FUNCTION__);
 		return -1;
 	}

    imxdpu->blit_scheduled = true;

    for (i = 0; i < cmd_count; i++)
    {
        imxdpuv2_be_write(imxdpu, CMDSEQ_HIF, cmd_list[i]);
    }
 	return 0;
 }

/**
 * Wait for blit sequence complete notification
 * @param imxdpu Pointer to the structure of target dpu unit
 * @return returns 0 if function ends correctly, otherwise returns error code
 */
int imxdpuv2_be_wait_complete(imxdpuv2_info *imxdpu)
{

    if (imxdpuv2_cs_wait_idle(imxdpu, 4) != 0)
    {
        /* Timeout detected */
        return -1;
    }

    imxdpuv2_be_write(imxdpu, CMDSEQ_HIF0, CMD_SEQUENCER_REG_WRITE(1));
    imxdpuv2_be_write(imxdpu, CMDSEQ_HIF0, PIXENG_STORE9CFG_STORE9_TRIGGER);
    imxdpuv2_be_write(imxdpu, CMDSEQ_HIF0, 0x10);

#if defined(G2D_DPU_POLLING)
    while(1)
    {
        /* Test the interrupt flag */
        if (imxdpuv2_be_read(imxdpu, BLITIRQ_INTERRUPTSTATUS0) & (1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE))
        {
            imxdpuv2_be_write(imxdpu, BLITIRQ_INTERRUPTCLEAR0, 1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE);
            /* In case we have detected the interrupt, break the loop */
            break;
        }
    }
#endif
    return 0;
}

/**
 * Locks DPU and configures blit engine and starts it.
 * @param imxdpu Pointer to the structure of target dpu unit.
 * @param cfg config data for command sequencer
 * @return returns 0 (Success)
 */
int imxdpuv2_be_load(imxdpuv2_info *imxdpu, struct be_blit_cfg *blit)
{
    int ret = 0;
    if (imxdpuv2_cs_wait_idle(imxdpu, blit->cmd_count) != 0)
    {
        /* Timeout detected */
        return -1;
    }

    ret = imxdpuv2_be_cs_blit(imxdpu, blit);

    return ret;
}

/**
 * Locks DPU and wait for blit operation completition
 * @param imxdpu Pointer to the structure of target dpu unit
 * @return returns 0 if function ends correctly, otherwise returns error code
 */
int imxdpuv2_be_wait(imxdpuv2_info *imxdpu)
{
    int ret = 0;

    if (imxdpu->blit_scheduled)
    {
        ret = imxdpuv2_be_wait_complete(imxdpu);
        if (ret == 0)
        {
            imxdpu->blit_scheduled = false;
        }
    }

    return ret;
}

/**
 * This function returns the number of dpu units available.
 * For GHS, it always returns 1.
 * @return  Number of available units
 */
int imxdpuv2_be_get_max_dpus(void)
{
    return 1;
}

/*************************************** INTERFACE ***********************************/
/**
 * Open BE driver - initialize g2d dpu server and setup structures
 * @return returns 0 (Success)
 * @return returns -1 (Error)
 */
int imxdpuv2_be_open(const char *devname, int reading, ...)
{
    static Address ipc = 0U;
    Error E;

    /* Holds connection name */
    char connection_name[32];
    if (sprintf(connection_name, G2D_DPU_CONNECTION_NAME_PATTERN, 0) <= 0)
    {
        printf("Failed to create connection_name string!\n");
        return Failure;
    }

    /* Attempt to acquire an existing connection from the resource manager */
    if ((ipc == (Address)NULL) && ((ipc = (Address)TryToResolveResourceByName(connection_name)) != (Address)NULL))
    {
        /* Connection not found, attempt to create the server */
        E = create_g2d_dpu_server_task();
        /* If the server is already registered, wait and try to get the connection again */
        if (E == AlreadyRegistered)
        {
            usleep(SERVER_START_DELAY_MS);
            ipc = (Address)TryToResolveResourceByName(connection_name);
            if (ipc == (Address)NULL)
            {
                /* If not successful after the wait time, it is an error */
                printf("Connection to existing server failed!\n");
                return -1;
            }
        }
        /* Failure to create a server task is an error */
        else if (E != Success)
        {
            printf("Did not start g2d dpu server!\n");
            return -1;
        }
    }

    return 0;
}

/**
 * Close BE driver
 * @return returns 0 if function ends correctly
 */
int imxdpuv2_be_close(int fd)
{
    (void) fd;
    return 0;
}

/**
 * IOCTL to BE driver - main interface to upper layers
 * @return returns 0 if function ends correctly, otherwise returns error code
 */
int imxdpuv2_be_ioctl(int fd, unsigned long cmd, ...)
{
    int ret = 0;
    va_list valist;

    va_start(valist, cmd);

    switch (cmd)
    {
        case IMXDPUV2_IOC_BLIT:
        {
            struct be_blit_cfg *data;
            data = va_arg(valist, struct be_blit_cfg *);
            if (data == NULL)
            {
                return -EINVAL;
            }
            ret = g2d_dpu_client_send_data_to_server((void *)data, IMXDPUV2_IOC_BLIT);
            break;
        }
        case IMXDPUV2_IOC_WAIT:
        {
            int *value;
            value = va_arg(valist, int *);
            if (value == NULL)
            {
                return -EINVAL;
            }
            if ((*value >= 0) && (*value < IMXDPUV2_MAX_NUM))
            {
                ret = g2d_dpu_client_send_data_to_server((void *)value, IMXDPUV2_IOC_WAIT);
                if (ret != 0)
                {
                    printf("Connection to server error!\n");
                    ret = -ETIMEDOUT;
                }
            }
            else
            {
                printf("DPU failure: Incorrect dpu device index %d received for IMXDPUV2_IOC_WAIT!", *value);
                return -ENOSYS;
            }
            break;
        }
        case IMXDPUV2_IOC_GET_PARAM:
        {
            enum imxdpuv1_dpu_param *dpu_param;
            dpu_param = va_arg(valist, enum imxdpuv1_dpu_param *);
            if (dpu_param == NULL)
            {
                return -EINVAL;
            }
            switch (*dpu_param)
            {
                case IMXDPUV1_MAX_DPUS:
                {
                    ret = imxdpuv2_be_get_max_dpus();
                    break;
                }
                case IMXDPUV2_GET_VERSION:
                {
                    uint8_t dpu_version = 0;
                    ret = g2d_dpu_client_send_data_to_server((void *)&dpu_version, IMXDPUV2_IOC_GET_PARAM);
                    if (ret != 0)
                    {
                        printf("Connection to server error!\n");
                        ret = -ETIMEDOUT;
                    }
                    else
                    {
                        ret = dpu_version;
                    }
                    break;
                }
                default:
                    return (-ENOSYS);
            }
            break;
        }
        default:
            return -EINVAL;
    }

    return ret;
}

/*************************************** INTERFACE ***********************************/
/**
 * Configure command sequencer
 * @param imxdpu Pointer to the structure of target dpu unit
 * @return returns 0 (Success)
 */
int imxdpuv2_cs_static_setup(imxdpuv2_info *imxdpu, uint16_t dpu_version)
{
    IMXDPUV2_BE_TRACE("%s:%d\n", __FUNCTION__, __LINE__);

    imxdpuv2_be_write(imxdpu, CMDSEQ_LOCKUNLOCKHIF, CMDSEQ_LOCKUNLOCKHIF_UNLOCK_KEY);
    imxdpuv2_be_write(imxdpu, CMDSEQ_LOCKUNLOCK, CMDSEQ_LOCKUNLOCK_UNLOCK_KEY);

    /* Control */
    imxdpuv2_be_write(imxdpu, CMDSEQ_CONTROL, 1 << CMDSEQ_CLEAR_SHIFT);

    /* BufferAddress and BufferSize */
    if (dpu_version == 1)
    {
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERADDRESS, 0x300000);
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERADDRESSMSB, 0);
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERSIZE, 16384 / WORD_SIZE);
    }
    else if (dpu_version == 2)
    {
        struct g2d_buf *imx952buff = g2d_alloc(CMDSEQ_BUFFER_SIZE, 0);
        if (imx952buff == NULL)
        {
            printf("%s: Cannot alocate 64kB for CMDSEQ.\n",__FUNCTION__);
            return -1;
        }
        g2d_phys_addr_t cmdseq_phys_buffer_address = imx952buff->buf_paddr;
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERADDRESS, (uint32_t)(cmdseq_phys_buffer_address & 0xfffffffful));
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERADDRESSMSB, (uint32_t)((cmdseq_phys_buffer_address >> 32) & 0xfffffffful));
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERSIZE, CMDSEQ_BUFFER_SIZE / WORD_SIZE);
    }
    else
    {
        printf("%s: Unsupported DPU version.\n",__FUNCTION__);
        return -1;
    }

    return 0;
}

/**
 * Wait for command sequencer to be idle
 * @param imxdpu Pointer to the structure of target dpu unit
 * @param fifospace
 * @return returns 0 (Success)
 */
int imxdpuv2_cs_wait_idle(imxdpuv2_info *imxdpu, uint16_t fifospace)
{
    int max_retry = 1000;
    IMXDPUV2_BE_TRACE("%s:%d\n", __FUNCTION__, __LINE__);

    while (((imxdpuv2_be_read(imxdpu, CMDSEQ_STATUS) & CMDSEQ_FIFOSPACE_MASK) < fifospace) && (--max_retry > 0))
    {
        usleep(1000);
    }

    if (max_retry == 0)
    {
        /* Timeout detected */
        printf("%s: blit engine has stopped working, %0xu\n",__FUNCTION__, imxdpuv2_be_read(imxdpu, CMDSEQ_STATUS));
        return -1;
    }
    return 0;
}

/**
 * Blit Engine units setup
 * @param imxdpu Pointer to the structure of target dpu unit
 */
void imxdpuv2_be_init_units_setup(imxdpuv2_info *imxdpu)
{
    imxdpuv2_be_write(imxdpu, PIXENG_FETCHDECODE9_STATICCONTROL, PIXENG_FETCHDECODE9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_FETCHROT9_STATICCONTROL, PIXENG_FETCHROT9_SHDEN_VAL(1) |
                      PIXENG_FETCHROT9_BASEADDRESSSELECT_VAL(PIXENG_FETCHROT9_BASEADDRESSSELECT_FETCH));
    imxdpuv2_be_write(imxdpu, PIXENG_FETCHECO9_STATICCONTROL, PIXENG_FETCHECO9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_HSCALER9_STATICCONTROL, PIXENG_HSCALER9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_VSCALER9_STATICCONTROL, PIXENG_VSCALER9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_ROP9_STATICCONTROL, PIXENG_ROP9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_MATRIX9_STATICCONTROL, PIXENG_MATRIX9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_BLITBLEND9_STATICCONTROL, PIXENG_BLITBLEND9_SHDEN_VAL(1));
    imxdpuv2_be_write(imxdpu, PIXENG_STORE9_STATICCONTROL, PIXENG_STORE9_SHDEN_VAL(1) |
                      PIXENG_STORE9_BASEADDRESSAUTOUPDATE_VAL(0));

    imxdpuv2_be_write(imxdpu, PIXENG_FETCHDECODE9CFG_FETCHDECODE9_DYNAMIC, 0);
    imxdpuv2_be_write(imxdpu, PIXENG_FETCHROT9CFG_FETCHROT9_DYNAMIC, 0);
    imxdpuv2_be_write(imxdpu, PIXENG_ROP9CFG_ROP9_DYNAMIC, PIXENG_ROP9CFG_ROP9_CLKEN_VAL(PIXENG_ROP9CFG_ROP9_CLKEN_AUTOMATIC));
    imxdpuv2_be_write(imxdpu, PIXENG_MATRIX9CFG_MATRIX9_DYNAMIC, PIXENG_MATRIX9CFG_MATRIX9_CLKEN_VAL(PIXENG_MATRIX9CFG_MATRIX9_CLKEN_AUTOMATIC));
    imxdpuv2_be_write(imxdpu, PIXENG_HSCALER9CFG_HSCALER9_DYNAMIC, PIXENG_HSCALER9CFG_HSCALER9_CLKEN_VAL(PIXENG_HSCALER9CFG_HSCALER9_CLKEN_AUTOMATIC));
    imxdpuv2_be_write(imxdpu, PIXENG_VSCALER9CFG_VSCALER9_DYNAMIC, PIXENG_VSCALER9CFG_VSCALER9_CLKEN_VAL(PIXENG_VSCALER9CFG_VSCALER9_CLKEN_AUTOMATIC));
    imxdpuv2_be_write(imxdpu, PIXENG_BLITBLEND9CFG_BLITBLEND9_DYNAMIC, PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN_VAL(PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN_AUTOMATIC));

    imxdpuv2_be_write(imxdpu, PIXENG_BLITBLEND9CFG_BLITBLEND9_DYNAMIC, PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN_VAL(PIXENG_BLITBLEND9CFG_BLITBLEND9_CLKEN_AUTOMATIC));

    imxdpuv2_be_write(imxdpu, PIXENG_STORE9CFG_STORE9_STATIC, PIXENG_STORE9CFG_STORE9_DIV_VAL(0x80) |
                      PIXENG_STORE9CFG_STORE9_SYNC_MODE_VAL(PIXENG_STORE9CFG_STORE9_SYNC_MODE_SINGLE) |
                      PIXENG_STORE9CFG_STORE9_POWERDOWN_VAL(0) | PIXENG_STORE9CFG_STORE9_SHDEN_VAL(1));
}

/**
 * Blit Engine initialization
 * @param g2d_dpu_descriptor Pointer to the g2d_dpu_descriptor structure
 * @return returns 0 if function ends correctly, otherwise returns error code
 */
Error imxdpuv2_be_init(struct g2d_dpu_descriptor* g2d_dpu_descriptor)
{
    for(int8_t imxdpuv2_id = 0; imxdpuv2_id < IMXDPUV2_MAX_NUM; imxdpuv2_id++)
    {
        if (g2d_dpu_descriptor->imx_dpu == NULL)
        {
            printf("%s(): invalid imx_dpu \n", __func__);
            return Failure;
        }
        g2d_dpu_descriptor->imx_dpu->regs_base = (void*)g2d_dpu_descriptor->reg_address_virt;
        if (g2d_dpu_descriptor->imx_dpu->regs_base == NULL)
        {
            printf("%s(): invalid imxdpuv2_base \n", __func__);
            return Failure;
        }

        IMXDPUV2_BE_TRACE("%s:%d\n", __FUNCTION__, __LINE__);

        /* Initial register setup */
        imxdpuv2_be_init_units_setup(g2d_dpu_descriptor->imx_dpu);

        /* Command sequencer static setup */
        imxdpuv2_cs_static_setup(g2d_dpu_descriptor->imx_dpu, g2d_dpu_descriptor->dpu_version);

        /* Enable IRQ */
        imxdpuv2_be_write(g2d_dpu_descriptor->imx_dpu, BLITIRQ_INTERRUPTCLEAR0, 1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE);
        imxdpuv2_be_write(g2d_dpu_descriptor->imx_dpu, BLITIRQ_INTERRUPTENABLE0, 1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE);
    }
    return Success;
}

/**
 * Blit Engine deinitialization
 * @return returns 0 if function ends correctly, otherwise returns error code
 */
Error imxdpuv2_be_deinit(imxdpuv2_info *imxdpu)
{
    for(int8_t imxdpuv2_id = 0; imxdpuv2_id < IMXDPUV2_MAX_NUM; imxdpuv2_id++)
    {
        if (!imxdpu->regs_base)
        {
            printf("%s(): invalid imxdpuv2_base \n", __func__);
            return Failure;
        }

        /* Command sequencer disable */
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERADDRESS, 0);
        imxdpuv2_be_write(imxdpu, CMDSEQ_BUFFERSIZE, 0);
        imxdpuv2_be_write(imxdpu, CMDSEQ_CONTROL, 1<<CMDSEQ_CLEAR_SHIFT);

        imxdpuv2_be_write(imxdpu, CMDSEQ_LOCKUNLOCKHIF, CMDSEQ_LOCKUNLOCKHIF_LOCK_KEY);
        imxdpuv2_be_write(imxdpu, CMDSEQ_LOCKUNLOCK, CMDSEQ_LOCKUNLOCK_LOCK_KEY);

        /* Disable IRQs */
        imxdpuv2_be_write(imxdpu, BLITIRQ_INTERRUPTENABLE0, 0);
        imxdpuv2_be_write(imxdpu, BLITIRQ_INTERRUPTCLEAR0, 1 << CMD_SEQUENCER_STORE9_SEQCOMPLETE);
    }
    return Success;
}
