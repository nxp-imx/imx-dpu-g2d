/*
 * Copyright 2016 Freescale Semiconductor, Inc.
 * Copyright 2017-2020, 2022-2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#if !defined(CORTEX_M7)
#include <sys/ioctl.h>
#endif
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#if defined(OPENDRMDEVICE)
#include <string.h>
#endif

#include "dpu_ioctl.h"
#include "dpu-registers.h"


#define ALIGN_WITH(x, y) (((x) + y -1 ) & ~(y - 1))

#if defined(OPENDRMDEVICE)
#define MAX_DPU_BLIT_COMMAND_NUM	256
#endif

#if defined(OPENDRMDEVICE) || USE_COMMAND_SEQUENCER

/* 3.6.1 Add a command to the command FIFO, pg184.
 *
 * You can do a bulk WRITE when the modified registers are mapped
 * at consecutive addresses.
 */
#define CMD_SEQUENCER_REG_WRITE(data_count) (0x14000000+(data_count))

/* 3.6.3.9 SYNC – Wait for hardware event
 * The id field in the operand can be any from column CmdSeq given in the Command Sequencer Sync Status Map.
 * SYSSTATUS is equivalent to the following signals:
 *   [id 0..85 = Interrupt events]
 *   [id 86..99 = HW status signals]
 *   [id 100..136 = Shadow load status]
 * Operation:
 *   while ((SYSSTATUS[id] != level)
 *     wait
 */
#define CMD_SEQUENCER_STORE9_SHDLOAD    0
#define CMD_SEQUENCER_SYNC(level, id) (0x20000100 | (((level) > 0)?0x100:0) | ((id) & 0xFF))
#endif


/* In case an OS does not provide standard posix functions, it is possible to define
 * a local implementation as a replacement.
 * The OPEN_NAME, CLOSE_NAME and IOCLT_NAME are macros used to initialize handlers
 * during build time.
 */
#if defined(EXTERN_IOCTL)
extern int OPEN_NAME(const char *devname, int reading, ...);
extern int CLOSE_NAME(int fd);
extern int IOCTL_NAME(int fd, unsigned long cmd, ...);

int (*open_handler)(const char *devname, int reading, ...) = OPEN_NAME;
int (*close_handler)(int fd) = CLOSE_NAME;
int (*ioctl_handler)(int fd, unsigned long cmd, ...) = IOCTL_NAME;
#endif

/**
 * Open the imxdpu device and return file descriptor.
 * @return	file descriptor
 */
int dpuOpen(void)
{
	int fd;

#if defined(OPENDRMDEVICE)
	int drm_minor = 128;

	fd = drmOpenRender(drm_minor);


#elif defined(EXTERN_IOCTL)
	fd = open_handler(DPU_DEVICE_NAME, O_RDWR, 0);
#else
	fd = open(DPU_DEVICE_NAME, O_RDWR, 0);
#endif

	return fd;
}

/**
 * Close the imxdpu device.
 * @param	file descriptor
 */
int dpuClose(int fd)
{
	int ret;

#if defined(OPENDRMDEVICE)
	ret = drmClose(fd);
#elif defined(EXTERN_IOCTL)
	ret = close_handler(fd);
#else
	ret = close(fd);
#endif
	return ret;
}


#if defined(OPENDRMDEVICE)
static void set_blit_user_data_with_blitConfig(blitConfigPtr pBlitCfg,
					       blit_user_data *data)
{
	data->dpu_id = pBlitCfg->imxdpuv2_id;
	data->use_dma_fd = pBlitCfg->imxdpuv2_use_dma_fd;
	data->plane_info = pBlitCfg->imxdpuv2_plane_info;
}
#endif


/**
 * Fill command sequencer buffer based on the requested blit engine configuration.
 * @param   pBlitCfg    Requested blit engine configuration
 */
#if defined(OPENDRMDEVICE) || USE_COMMAND_SEQUENCER
static void convert_blitConfig_to_cmd_list(dpuCtxPtr pCtx
#if defined(OPENDRMDEVICE)
	,struct drm_imx_dpu_set_cmdlist *blit
#endif
)
{
	uint32_t cmd_nr = 0;
	blitConfigPtr pBlitCfg = &pCtx->blitCfg;
#if defined(OPENDRMDEVICE)
	uint32_t *cmd_list = (uint32_t *)(void *)blit->cmd;
#elif USE_COMMAND_SEQUENCER
	uint32_t *cmd_list = (uint32_t *)pBlitCfg->cmd_list;
#endif

	struct fetch_unit *fetch;
	struct store_unit *store = &pBlitCfg->store;
	struct hscaler_unit *hscaler = &pBlitCfg->hscaler;
	struct vscaler_unit *vscaler = &pBlitCfg->vscaler;
	struct matrix_unit *matrix = &pBlitCfg->matrix;
	struct blitblend_unit *bb = &pBlitCfg->blitblend;
	struct engcfg_unit *engcfg = &pBlitCfg->engcfg;

#if defined(OPENDRMDEVICE)
	blit_user_data *user_data_ptr = (blit_user_data *)(void *)blit->user_data;
#endif
	/* Need to update on i.MX95
	 * Basic command without additional commands for 90/270 rotation workaround is up to 150 commands.
	 * Adding one strip for 90/270 rotation workaround is 24 commands without blending (only fetchpersp and store) or
	 * 35 commands with blending (fetchdecode, fetchpersp and store).
	 * To support 120 strips needed for 1920x1080 display rotation, there needs to be place for 2880 commands in the command buffer.
	 * The total size of the data passed by ioctl cannot exceed 16kB on QNX. So for the command buffer the size 3072 is used.
	 * In case of 1920x1080 display rotation with blending, the blit will support only 80 strips.
	 * If the blit is larger than the limit, it needs to be submitted in pieces.
	 */
	/* fetchdecoder unit */
	fetch = &pBlitCfg->fetch_decode;
	if (fetch->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHDECODE9_CONTROL;
		cmd_list[cmd_nr++] = fetch->control;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHDECODE9_BURSTBUFFERMANAGEMENT;
		cmd_list[cmd_nr++] = fetch->burst_buf;

#if defined(OPENDRMDEVICE)
		if (!pBlitCfg->imxdpuv2_use_dma_fd)
#endif
		{
			cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
			cmd_list[cmd_nr++] = FETCHDECODE9_BASEADDRESS0;
			cmd_list[cmd_nr++] = fetch->buf_address;
			cmd_list[cmd_nr++] = fetch->buf_addressMSB;
		}

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x9);
		cmd_list[cmd_nr++] = FETCHDECODE9_SOURCEBUFFERATTRIBUTES0;
		cmd_list[cmd_nr++] = fetch->buf_attributes;
		cmd_list[cmd_nr++] = fetch->buf_dimension;
		cmd_list[cmd_nr++] = fetch->color_bits;
		cmd_list[cmd_nr++] = fetch->color_shift;
		cmd_list[cmd_nr++] = fetch->layer_offset;
		cmd_list[cmd_nr++] = fetch->clip_offset;
		cmd_list[cmd_nr++] = fetch->clip_dimension;
		cmd_list[cmd_nr++] = fetch->const_color;
		cmd_list[cmd_nr++] = fetch->layer_property;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
		cmd_list[cmd_nr++] = FETCHDECODE9_FRAMEDIMENSIONS;
		cmd_list[cmd_nr++] = fetch->frame_dimension;
		cmd_list[cmd_nr++] = fetch->frame_resample;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHDECODE9_FRAMEPROPERTIES;
		cmd_list[cmd_nr++] = fetch->frame_property;
	}

	/* fetchrot unit */
	fetch = &pBlitCfg->fetch_persp;
	if (fetch->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHROT9_CONTROL;
		cmd_list[cmd_nr++] = fetch->control;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHROT9_BURSTBUFFERMANAGEMENT;
		cmd_list[cmd_nr++] = fetch->burst_buf;

#if defined(OPENDRMDEVICE)
		if (!pBlitCfg->imxdpuv2_use_dma_fd)
#endif
		{
			cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
			cmd_list[cmd_nr++] = FETCHROT9_BASEADDRESS0;
			cmd_list[cmd_nr++] = fetch->buf_address;
			cmd_list[cmd_nr++] = fetch->buf_addressMSB;
		}

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x9);
		cmd_list[cmd_nr++] = FETCHROT9_SOURCEBUFFERATTRIBUTES0;
		cmd_list[cmd_nr++] = fetch->buf_attributes;
		cmd_list[cmd_nr++] = fetch->buf_dimension;
		cmd_list[cmd_nr++] = fetch->color_bits;
		cmd_list[cmd_nr++] = fetch->color_shift;
		cmd_list[cmd_nr++] = fetch->layer_offset;
		cmd_list[cmd_nr++] = fetch->clip_offset;
		cmd_list[cmd_nr++] = fetch->clip_dimension;
		cmd_list[cmd_nr++] = fetch->const_color;
		cmd_list[cmd_nr++] = fetch->layer_property;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x3);
		cmd_list[cmd_nr++] = FETCHROT9_FRAMEDIMENSIONS;
		cmd_list[cmd_nr++] = fetch->frame_dimension;
		cmd_list[cmd_nr++] = fetch->frame_resample;
		cmd_list[cmd_nr++] = fetch->warp_control;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x3);
		cmd_list[cmd_nr++] = FETCHROT9_ArbStartX;
		cmd_list[cmd_nr++] = fetch->arb_start_x;
		cmd_list[cmd_nr++] = fetch->arb_start_y;
		cmd_list[cmd_nr++] = fetch->arb_delta;
	}

	/* fetcheco unit */
	fetch = &pBlitCfg->fetch_eco;
	if (fetch->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHECO9_CONTROL;
		cmd_list[cmd_nr++] = fetch->control;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = FETCHECO9_BURSTBUFFERMANAGEMENT;
		cmd_list[cmd_nr++] = fetch->burst_buf;

#if defined(OPENDRMDEVICE)
		if (!pBlitCfg->imxdpuv2_use_dma_fd)
#endif
		{
			cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
			cmd_list[cmd_nr++] = FETCHECO9_BASEADDRESS0;
			cmd_list[cmd_nr++] = fetch->buf_address;
			cmd_list[cmd_nr++] = fetch->buf_addressMSB;
		}

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x9);
		cmd_list[cmd_nr++] = FETCHECO9_SOURCEBUFFERATTRIBUTES0;
		cmd_list[cmd_nr++] = fetch->buf_attributes;
		cmd_list[cmd_nr++] = fetch->buf_dimension;
		cmd_list[cmd_nr++] = fetch->color_bits;
		cmd_list[cmd_nr++] = fetch->color_shift;
		cmd_list[cmd_nr++] = fetch->layer_offset;
		cmd_list[cmd_nr++] = fetch->clip_offset;
		cmd_list[cmd_nr++] = fetch->clip_dimension;
		cmd_list[cmd_nr++] = fetch->const_color;
		cmd_list[cmd_nr++] = fetch->layer_property;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
		cmd_list[cmd_nr++] = FETCHECO9_FRAMEDIMENSIONS;
		cmd_list[cmd_nr++] = fetch->frame_dimension;
		cmd_list[cmd_nr++] = fetch->frame_resample;
	}

	/* store unit */
	if (store->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = STORE9_CONTROL;
		cmd_list[cmd_nr++] = store->control;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = STORE9_BURSTBUFFERMANAGEMENT;
		cmd_list[cmd_nr++] = store->burst_buf;

#if defined(OPENDRMDEVICE)
		if (!pBlitCfg->imxdpuv2_use_dma_fd)
#endif
		{
			cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
			cmd_list[cmd_nr++] = STORE9_BASEADDRESS0;
			cmd_list[cmd_nr++] = store->buf_address0;
			cmd_list[cmd_nr++] = store->buf_addressMSB0;

			cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
			cmd_list[cmd_nr++] = STORE9_BASEADDRESS1;
			cmd_list[cmd_nr++] = store->buf_address1;
			cmd_list[cmd_nr++] = store->buf_addressMSB1;

			cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
			cmd_list[cmd_nr++] = STORE9_BASEADDRESS2;
			cmd_list[cmd_nr++] = store->buf_address2;
			cmd_list[cmd_nr++] = store->buf_addressMSB2;
		}

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = STORE9_DESTINATIONBUFFERATTRIBUTES0;
		cmd_list[cmd_nr++] = store->buf_attributes0;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = STORE9_DESTINATIONBUFFERATTRIBUTES1;
		cmd_list[cmd_nr++] = store->buf_attributes1;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = STORE9_DESTINATIONBUFFERATTRIBUTES2;
		cmd_list[cmd_nr++] = store->buf_attributes2;

		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x4);
		cmd_list[cmd_nr++] = STORE9_DESTINATIONBUFFERDIMENSION;
		cmd_list[cmd_nr++] = store->buf_dimension;
		cmd_list[cmd_nr++] = store->frame_offset;
		cmd_list[cmd_nr++] = store->color_bits;
		cmd_list[cmd_nr++] = store->color_shift;
	}
	/* matrix unit */
	if (matrix->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x7);
		cmd_list[cmd_nr++] = MATRIX9_CONTROL;
		cmd_list[cmd_nr++] = matrix->control;
		cmd_list[cmd_nr++] = matrix->red0;
		cmd_list[cmd_nr++] = matrix->red1;
		cmd_list[cmd_nr++] = matrix->green0;
		cmd_list[cmd_nr++] = matrix->green1;
		cmd_list[cmd_nr++] = matrix->blue0;
		cmd_list[cmd_nr++] = matrix->blue1;
	}

	/* hscaler unit */
	if (hscaler->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = HSCALER9_CONTROL;
		cmd_list[cmd_nr++] = hscaler->control;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
		cmd_list[cmd_nr++] = HSCALER9_SETUP1;
		cmd_list[cmd_nr++] = hscaler->setup1;
		cmd_list[cmd_nr++] = hscaler->setup2;
	}

	/* vscaler unit */
	if (vscaler->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = VSCALER9_CONTROL;
		cmd_list[cmd_nr++] = vscaler->control;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
		cmd_list[cmd_nr++] = VSCALER9_SETUP1;
		cmd_list[cmd_nr++] = vscaler->setup1;
		cmd_list[cmd_nr++] = vscaler->setup2;
	}

	/* blitblend unit */
	if (bb->in_pipeline) {
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = BLITBLEND9_CONTROL;
		cmd_list[cmd_nr++] = bb->control;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x7);
		cmd_list[cmd_nr++] = BLITBLEND9_CONSTANTCOLOR;
		cmd_list[cmd_nr++] = bb->const_color;
		cmd_list[cmd_nr++] = bb->red_func;
		cmd_list[cmd_nr++] = bb->green_func;
		cmd_list[cmd_nr++] = bb->blue_func;
		cmd_list[cmd_nr++] = bb->alpha_func;
		cmd_list[cmd_nr++] = bb->blend_mode1;
		cmd_list[cmd_nr++] = bb->blend_mode2;
	}

	/* engcfg unit */
	{
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_FETCHROT9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->fetchpersp9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_FETCHDECODE9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->fetchdecode9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_ROP9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->rop9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_MATRIX9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->matrix9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_HSCALER9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->hscaler9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_VSCALER9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->vscaler9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_BLITBLEND9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->blitblend9_dynamic;
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		cmd_list[cmd_nr++] = PIXENGCFG_STORE9_DYNAMIC;
		cmd_list[cmd_nr++] = engcfg->store9_dynamic;
	}

	/* trigger */
	cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
	cmd_list[cmd_nr++] = PIXENGCFG_STORE9_TRIGGER;
	cmd_list[cmd_nr++] = 0x1;

	/* start */
	cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
	cmd_list[cmd_nr++] = STORE9_START;
	cmd_list[cmd_nr++] = 0x1;

	if(pCtx->state.flag & USE_90_270_ROT_WORKAROUND) {
			int numOfTiles = DpuGetRotStripNumber(pCtx);
			int i;

			/* In case of the workaround, the strip with index 0 is already done,
			 * need to do the rest of the strips.
			 */
			for (i = 1; i < numOfTiles; i++) {
				DpuRotStripBlit(pCtx, i);

				/* Use SYNC, Wait for hardware event */
				cmd_list[cmd_nr++] = CMD_SEQUENCER_SYNC(1, CMD_SEQUENCER_STORE9_SHDLOAD);

				/* clear shadow load irq in CMDSEQ domain */
				cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
				if (pCtx->dpu_version == 2) {
					cmd_list[cmd_nr++] = CMDSEQ_INTERRUPTCLEAR0_V2;
				} else {
					cmd_list[cmd_nr++] = CMDSEQ_INTERRUPTCLEAR0;
				}
				cmd_list[cmd_nr++] = 0x1;

				/* fetchdecoder unit */
				fetch = &pBlitCfg->fetch_decode;
				if (fetch->in_pipeline) {
					fetch = &pBlitCfg->fetch_decode;
					if (fetch->in_pipeline) {	/* 14 records */
						cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
						cmd_list[cmd_nr++] = FETCHDECODE9_BASEADDRESS0;
						cmd_list[cmd_nr++] = fetch->buf_address;
						cmd_list[cmd_nr++] = fetch->buf_addressMSB;

						cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x5);
						cmd_list[cmd_nr++] = FETCHDECODE9_LAYEROFFSET0;
						cmd_list[cmd_nr++] = fetch->layer_offset;
						cmd_list[cmd_nr++] = fetch->clip_offset;
						cmd_list[cmd_nr++] = fetch->clip_dimension;
						cmd_list[cmd_nr++] = fetch->const_color;
						cmd_list[cmd_nr++] = fetch->layer_property;

						cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
						cmd_list[cmd_nr++] = FETCHDECODE9_FRAMEDIMENSIONS;
						cmd_list[cmd_nr++] = fetch->frame_dimension;
					}
				}

				/* fetchrot unit */
				fetch = &pBlitCfg->fetch_persp;
				if (fetch->in_pipeline) {  /* 12 records */
					cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
					cmd_list[cmd_nr++] = FETCHROT9_BASEADDRESS0;
					cmd_list[cmd_nr++] = fetch->buf_address;
					cmd_list[cmd_nr++] = fetch->buf_addressMSB;

					cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x3);
					cmd_list[cmd_nr++] = FETCHROT9_LAYEROFFSET0;
					cmd_list[cmd_nr++] = fetch->layer_offset;
					cmd_list[cmd_nr++] = fetch->clip_offset;
					cmd_list[cmd_nr++] = fetch->clip_dimension;

					cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
					cmd_list[cmd_nr++] = FETCHROT9_FRAMEDIMENSIONS;
					cmd_list[cmd_nr++] = fetch->frame_dimension;
				}

				/* store unit */
				if (store->in_pipeline) { /* up to 12 records */
					cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
					cmd_list[cmd_nr++] = STORE9_BASEADDRESS0;
					cmd_list[cmd_nr++] = store->buf_address0;
					cmd_list[cmd_nr++] = store->buf_addressMSB0;

					if (pCtx->dst.plane[1].phyAddr != 0) {
						cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
						cmd_list[cmd_nr++] = STORE9_BASEADDRESS1;
						cmd_list[cmd_nr++] = store->buf_address1;
						cmd_list[cmd_nr++] = store->buf_addressMSB1;
					}

					if (pCtx->dst.plane[2].phyAddr != 0) {
						cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x2);
						cmd_list[cmd_nr++] = STORE9_BASEADDRESS2;
						cmd_list[cmd_nr++] = store->buf_address2;
						cmd_list[cmd_nr++] = store->buf_addressMSB2;
					}

				}

				/* trigger */
				cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
				cmd_list[cmd_nr++] = PIXENGCFG_STORE9_TRIGGER;
				cmd_list[cmd_nr++] = 0x1;

				/* start */
				cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
				cmd_list[cmd_nr++] = STORE9_START;
				cmd_list[cmd_nr++] = 0x1;

			}
		}

#if defined(OPENDRMDEVICE)
	set_blit_user_data_with_blitConfig(pBlitCfg, user_data_ptr);

	if (user_data_ptr) {
#endif
		/* Use SYNC, Wait for hardware event */
		cmd_list[cmd_nr++] = CMD_SEQUENCER_SYNC(1, CMD_SEQUENCER_STORE9_SHDLOAD);

		/* clear shadow load irq in CMDSEQ domain */
		cmd_list[cmd_nr++] = CMD_SEQUENCER_REG_WRITE(0x1);
		if (pCtx->dpu_version == 2) {
			cmd_list[cmd_nr++] = CMDSEQ_INTERRUPTCLEAR0_V2;
		} else {
			cmd_list[cmd_nr++] = CMDSEQ_INTERRUPTCLEAR0;
		}
		cmd_list[cmd_nr++] = 0x1;
#if defined(OPENDRMDEVICE)
	}
	blit->cmd_nr = cmd_nr;
#elif USE_COMMAND_SEQUENCER
	pBlitCfg->cmd_count = cmd_nr;
#endif
}
#endif

/**
 * Push new configuration to the blit engine hw.
 * @param   fd	Handle to the imxdpu device.
 * @param   pBlitCfg    Requested blit engine configuration
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int dpuIoctlBlit(int fd, dpuCtxPtr pCtx)
{
	int ret;

#if defined(OPENDRMDEVICE)
	struct drm_imx_dpu_set_cmdlist blit;
	uint32_t cmd_list[MAX_DPU_BLIT_COMMAND_NUM];
	blit_user_data user_data;

	blit.cmd = (uint64_t)(uintptr_t)&cmd_list[0];
	blit.user_data = (uint64_t)(uintptr_t)&user_data;

	convert_blitConfig_to_cmd_list(pCtx, &blit);

	ret = drmIoctl(fd, DRM_IOCTL_IMX_DPU_SET_CMDLIST, &blit);
#else
	blitConfigPtr pBlitCfg = &pCtx->blitCfg;

	do {
#if USE_COMMAND_SEQUENCER
		convert_blitConfig_to_cmd_list(pCtx);
#endif

#if defined(EXTERN_IOCTL)
		ret = ioctl_handler(fd, IMXDPUV1_IOC_BLIT, pBlitCfg);
#else
		ret = ioctl(fd, IMXDPUV1_IOC_BLIT, pBlitCfg);
#endif
	} while (ret == -1 && (errno == EINTR || errno == EAGAIN));
#endif
	return ret;
}

/**
 * Wait till the blit engine hardware is idle.
 * @param   fd	Handle to the imxdpu device.
 * @param   dpu_id  Index of the dpu device to test.
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int dpuIoctlWait(int fd, int dpu_id)
{
	int ret;
#if defined(OPENDRMDEVICE)
	struct drm_imx_dpu_wait wait;

	wait.user_data = (uint64_t)(uintptr_t)&dpu_id;
	ret = drmIoctl(fd, DRM_IOCTL_IMX_DPU_WAIT, &wait);
#else
	int val = dpu_id;
	do {
#if defined(EXTERN_IOCTL)
		ret = ioctl_handler(fd, IMXDPUV1_IOC_WAIT, &val);
#else
		ret = ioctl(fd, IMXDPUV1_IOC_WAIT, &val);
#endif
	} while (ret == -1 && (errno == EINTR || errno == EAGAIN));
#endif
	return ret;
}

/**
 * Returns number of available dpu blit engines.
 * @param   fd	Handle to the imxdpu device.
 * @return  Number of available dpu blit engines.
 */
int dpuIoctlGetDeviceNum(int fd)
{
	int ret;
#if defined(OPENDRMDEVICE)
	enum drm_imx_dpu_param param = DRM_IMX_MAX_DPUS;
	ret = drmIoctl(fd, DRM_IOCTL_IMX_DPU_GET_PARAM, &param);
	if (ret < 0 || ret > 2) {
		ret = 0;
	}
#else
    enum imxdpuv1_dpu_param param = IMXDPUV1_MAX_DPUS;
#if defined(EXTERN_IOCTL)
    ret = ioctl_handler(fd, IMXDPUV1_IOC_GET_PARAM, &param);
#else
    ret = ioctl(fd, IMXDPUV1_IOC_GET_PARAM, &param);
#endif
	if (ret < 0 || ret > 2) {
		ret = 0;
	}
#endif
	return ret;
}

/**
 * Returns version of available dpu blit engines.
 * @param   fd	Handle to the imxdpu device.
 * @return  Version of available dpu blit engines.
 */
int dpuIoctlGetDeviceVersion(int fd)
{
	int ret = -1;
#if defined(OPENDRMDEVICE)
	enum drm_imx_dpu_param param = DRM_IMX_DPU_VERSION;
	ret = drmIoctl(fd, DRM_IOCTL_IMX_DPU_GET_PARAM, &param);
#elif defined(INTEGRITY)
	enum imxdpuv1_dpu_param param = IMXDPUV2_GET_VERSION;
	ret = ioctl_handler(fd, IMXDPUV1_IOC_GET_PARAM, &param);
#else
        (void) fd;
#endif
	return ret;
}

/**
 * Returns one fence FD to sync all devices
 * @param   fd	Handle to the imxdpu device.
 * @return  fence FD.
 */
int dpuIoctlGetFenceFD(int fd)
{
	int ret = -1;
#if defined(OPENDRMDEVICE)
	enum drm_imx_dpu_param param = DRM_IMX_GET_FENCE;
	ret = drmIoctl(fd, DRM_IOCTL_IMX_DPU_GET_PARAM, &param);
#else
	(void)fd;                  /* Parameter not used */
#endif
	return ret;
}

/**
 * Handles cache coherency for a dmabuf.
 * @param   fd	      Handle to the imxdpu device.
 * @param   buf_fd    Buffer file descriptor.
 * @param   direction Cache sync operation
 * @return  Execution status.
 * @retval  -1  Fail.
 * @retval  0   Success.
 */
int dpuIoctlSyncBuf(int fd, int buf_fd, int direction)
{
	int ret = -1;
#if defined(OPENDRMDEVICE)
	struct drm_imx_dpu_sync_dmabuf sync;
	int dir;

	sync.dmabuf_fd = buf_fd;

	if (direction == DPU_BUF_SYNC_TO_CPU)
		dir = IMX_DPU_SYNC_TO_CPU;
	else if (direction == DPU_BUF_SYNC_TO_DEVICE)
		dir = IMX_DPU_SYNC_TO_DEVICE;
	else if (direction == DPU_BUF_SYNC_TO_BOTH)
		dir = IMX_DPU_SYNC_TO_BOTH;
	else
		return -1;
	sync.direction = dir;

	ret = drmIoctl(fd, DRM_IOCTL_IMX_DPU_SYNC_DMABUF, &sync);
#else
	(void)fd;                  /* Parameter not used */
	(void)buf_fd;              /* Parameter not used */
	(void)direction;           /* Parameter not used */
#endif
	return ret;
}
