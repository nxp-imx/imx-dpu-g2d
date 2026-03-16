/*
 * Copyright 2024-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef IMX95_G2D_DPU_SERVER_H
#define IMX95_G2D_DPU_SERVER_H

#include <imxdpuv2_be.h>
#include <INTEGRITY_types.h>
#include <imx95_g2d_dpu_res_mgr.h>
#include <stdbool.h>

#define G2D_DPU_CONNECTION_NAME_PATTERN "G2D_DPU_%d_Connection"
#define SEMAPHORE_TIMEOUT_SEC           2
#define SERVER_START_DELAY_MS           1000*1000

typedef struct _g2d_dpu_transfer_data
{
    Connection driver_connection;
    Connection customer_connection;
    Activity connection_notification;
    Task g2d_dpu_server_task;
} g2d_dpu_transfer_data_t;

Error create_g2d_dpu_server_task(void);
static Error initialize_g2d_dpu_server(g2d_dpu_transfer_data_t *ipc_data);
static Error initialize_g2d_dpu_registers();
static Error initialize_g2d_dpu_interrupts();
static Error g2d_dpu_server_task(Address data_addr);
Error g2d_dpu_client_connection_open(Address *ipc);
Error g2d_dpu_client_send_data_to_server(void *g2d_command_data, int g2d_command);

Error imxdpuv2_be_init(struct g2d_dpu_descriptor* g2d_dpu_descriptor);
Error imxdpuv2_be_deinit(imxdpuv2_info *imxdpu);


#endif /*IMX95_G2D_DPU_SERVER_H*/
