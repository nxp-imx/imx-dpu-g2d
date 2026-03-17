/*
 * Copyright 2024-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <devtree.h>
#include <dtb_user.h>
#include <devtree_user_import.h>

#include <imx95_g2d_dpu_server.h>
#include <imxdpuv2_be_ghs.h>
#include <imx95_g2d_dpu_res_mgr.h>
#include <INTEGRITY.h>

g2d_dpu_transfer_data_t transfer_data = {0};

RESOURCE_AUTO_INT_INCLUDE(G2dDpuConn) =
    "Object                                                \n"
    "    Connection             SELF                       \n"
    "    Name                   G2D_DPU_0_Connection       \n"
    "    OtherObjectName        G2D_DPU_0_ServerConnection \n"
    "EndObject                                             \n"
    "Object                                                \n"
    "    Connection             SELF                       \n"
    "    Name                   G2D_DPU_0_ServerConnection \n"
    "    OtherObjectName        G2D_DPU_0_Connection       \n"
    "EndObject                                             \n"
    "";

RESOURCE_EXPORT(G2dDpu0ConnHandle_Server, "G2D_DPU_0_Connection");
RESOURCE_EXPORT(G2dDpuServerConnHandle, "G2D_DPU_0_ServerConnection");

Error create_g2d_dpu_server_task()
{
    Error E = Success;

    E = initialize_g2d_dpu_server(&transfer_data);
    if (E == Success)
    {
        E = CreateANSICTaskWithArgument(128, (TASKENTRYPOINT)g2d_dpu_server_task, (Address)&transfer_data, 0x3000, "g2d_dpu_server_task", &(transfer_data.g2d_dpu_server_task));
    }
    if (E == Success)
    {
        RunTask(transfer_data.g2d_dpu_server_task);
    }
    return E;
}

static Error initialize_g2d_dpu_server(g2d_dpu_transfer_data_t *ipc_data)
{
    Error E = Success;

    ipc_data->driver_connection = (Connection)TryToResolveResource(&G2dDpuServerConnHandle);
    if (ipc_data->driver_connection == NULLConnection)
    {
	    E = ResourceNotAvailable;
    }
    return E;
}

static Error g2d_dpu_server_task(Address data_addr)
{
    Error E = Success;
    Value id;
    Buffer connection_buffer[3] = {0};
    g2d_dpu_transfer_data_t *transfer_data = (g2d_dpu_transfer_data_t *)data_addr;

    struct g2d_dpu_descriptor* g2d_dpu_descriptor = g2d_dpu_init_ghs();
    if (g2d_dpu_descriptor == NULL)
    {
        printf("Could not initialize g2d_dpu_descriptor\n");
        return Failure;
    }

    E = imxdpuv2_be_init(g2d_dpu_descriptor);
    if (E != Success)
    {
       printf("Could not initialize imxdpuv2 blit engine %s:%d!\n", __FILE__, __LINE__);
       free((void *)g2d_dpu_descriptor);
       return E;
    }

    E = CreateActivity(CurrentTask(), 1, false, 1, &(transfer_data->connection_notification));
    if (E != Success)
    {
       printf("Could not create activity in %s:%d!\n", __FILE__, __LINE__);
       imxdpuv2_be_deinit(g2d_dpu_descriptor->imx_dpu);
       free((void *)g2d_dpu_descriptor);
       return E;
    }

    connection_buffer[0].BufferType = DataBuffer;
    connection_buffer[0].Length = sizeof(struct be_blit_cfg);
    connection_buffer[0].TheAddress = (Address)malloc(sizeof(struct be_blit_cfg));
    if (connection_buffer[0].TheAddress == 0)
    {
        printf("Could not allocate buffer %s:%d!\n", __FILE__, __LINE__);
        imxdpuv2_be_deinit(g2d_dpu_descriptor->imx_dpu);
        free((void *)g2d_dpu_descriptor);
        return MemoryAllocationFailed;
    }
    connection_buffer[1].BufferType = DataImmediate | LastBuffer;
    connection_buffer[1].Length = sizeof(int);
    connection_buffer[1].TheAddress = 0;

    connection_buffer[2].BufferType = DataImmediate | LastBuffer;
    connection_buffer[2].Length = sizeof(uint8_t);
    connection_buffer[2].TheAddress = 0;

    while(1)
    {
        connection_buffer[0].Transferred = connection_buffer[1].Transferred = connection_buffer[2].Transferred = 0;
        E = AsynchronousReceive(transfer_data->connection_notification, (Object)transfer_data->driver_connection, connection_buffer);
        if (E == Success)
        {
            WaitForActivityAndReturnStatus(&id, &E);
        }
        if (E != Success && E != WaitingForAReply)
        {
            E = ResetActivity(transfer_data->connection_notification);
        }
        if (E != Success && E != WaitingForAReply)
        {
            imxdpuv2_be_deinit(g2d_dpu_descriptor->imx_dpu);
            free((void *)g2d_dpu_descriptor);
            free((void *)connection_buffer[0].TheAddress);
            return E;
        }
        if (!connection_buffer[0].Transferred)
        {
            continue;
        }
        void *g2d_command_data = (void *)connection_buffer[0].TheAddress;
        int g2d_command = (int)connection_buffer[1].TheAddress;
        switch (g2d_command)
        {
            case IMXDPUV2_IOC_WAIT:
            {
                if (g2d_dpu_descriptor->imx_dpu->blit_scheduled)
                {
                    E = (Error)imxdpuv2_be_wait(g2d_dpu_descriptor->imx_dpu);
                    if (E != Success)
                    {
                        printf("DPU failure:  IMXDPUV2_IOC_WAIT\n");
                    }

                    E = TimedWaitForSemaphore(g2d_dpu_descriptor->sem_irq, &((Time){.Seconds = SEMAPHORE_TIMEOUT_SEC}));
                    if (E != Success)
                    {
                        printf("G2D DPU semaphore timeout error: %d!\n", E);
                        (void)ReleaseSemaphore(g2d_dpu_descriptor->sem_irq);
                    }
                }

                E = ContinueActivity(transfer_data->connection_notification);
                if (E != Success)
                {
                    printf("Wrong activity %s:%d!\n", __FILE__, __LINE__);
                    imxdpuv2_be_deinit(g2d_dpu_descriptor->imx_dpu);
                    free((void *)g2d_dpu_descriptor);
                    free((void *)connection_buffer[0].TheAddress);
                    return E;
                }
                break;
            }
            case IMXDPUV2_IOC_BLIT:
            {
                struct be_blit_cfg *data = (struct be_blit_cfg *)g2d_command_data;
                E = (Error)imxdpuv2_be_load(g2d_dpu_descriptor->imx_dpu, data);
                if (E != Success)
                {
                    printf("Blit error %s:%d!\n", __FILE__, __LINE__);
                    imxdpuv2_be_deinit(g2d_dpu_descriptor->imx_dpu);
                    free((void *)g2d_dpu_descriptor);
                    free((void *)connection_buffer[0].TheAddress);
                    return E;
                }
                E = ContinueActivity(transfer_data->connection_notification);
                break;
            }
            case IMXDPUV2_IOC_GET_PARAM:
            {
                connection_buffer[2].TheAddress = (Address)g2d_dpu_descriptor->dpu_version;

                E = ContinueActivity(transfer_data->connection_notification);
                break;
            }
            default:
            {
                printf("Wrong command transferred to server %s:%d!\n", __FILE__, __LINE__);
                break;
            }
        }
    }
}

Error g2d_dpu_client_connection_open(Address *ipc)
{
    /* holds connection name */
    char connection_name[32];
    if (sprintf(connection_name, G2D_DPU_CONNECTION_NAME_PATTERN, 0) <= 0)
    {
        printf("Failed to create connection_name string!\n");
        return Failure;
    }

    /* Returns connection to handle */
    *ipc = (Address)TryToResolveResourceByName(connection_name);
    if (*ipc == (Address)NULL)
    {
        return Failure;
    }

    return Success;
}

Error g2d_dpu_client_send_data_to_server(void *g2d_command_data, int g2d_command)
{
    Error E = Success;
    static Address ipc = 0U;

    if (ipc == 0U)
    {
        E = g2d_dpu_client_connection_open(&ipc);
    }
    if (ipc == 0U || E != Success)
    {
        printf("Could not open connection in %s:%d!\n", __FILE__, __LINE__);
        return E;
    }
    if ((g2d_command != IMXDPUV2_IOC_BLIT) && (g2d_command != IMXDPUV2_IOC_WAIT) && (g2d_command != IMXDPUV2_IOC_GET_PARAM))
    {
        printf("Wrong g2d_command %s:%d!\n", __FILE__, __LINE__);
        return Failure;
    }
    if (g2d_command_data == NULL)
    {
        printf("Wrong g2d_command_data %s:%d!\n", __FILE__, __LINE__);
        return Failure;
    }

    Connection connection_to_g2d_server = (Connection)ipc;
    Buffer buffer_to_send[3] = {0};

    buffer_to_send[0].BufferType = DataBuffer;
    buffer_to_send[0].Transferred = 0;
    buffer_to_send[0].TheAddress = (Address)g2d_command_data;

    buffer_to_send[1].BufferType = DataImmediate | WaitForReply;
    buffer_to_send[1].Transferred = 0;
    buffer_to_send[1].TheAddress = (Address)g2d_command;
    buffer_to_send[1].Length = sizeof(g2d_command);

    buffer_to_send[2].BufferType = DataImmediate | LastBuffer;
    buffer_to_send[2].Transferred = 0;
    buffer_to_send[2].TheAddress = 0;
    buffer_to_send[2].Length = 0;

    switch (g2d_command)
    {
        case IMXDPUV2_IOC_BLIT:
            buffer_to_send[0].Length = sizeof(struct be_blit_cfg);
            break;
        case IMXDPUV2_IOC_WAIT:
            buffer_to_send[0].Length = sizeof(int *);
            break;
        case IMXDPUV2_IOC_GET_PARAM:
            buffer_to_send[0].Length = sizeof(uint8_t *);
            break;
    }

    E = SynchronousSend(connection_to_g2d_server, buffer_to_send);

    // Return response
    if ((g2d_command_data != NULL) && (buffer_to_send[2].TheAddress != 0) && (g2d_command == IMXDPUV2_IOC_GET_PARAM))
    {
        *(uint8_t *)g2d_command_data = (buffer_to_send[2].TheAddress & 0xffu);
    }

    return E;
}
