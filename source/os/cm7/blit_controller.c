/*
*  Copyright 2024-2025 NXP
*
*  SPDX-License-Identifier: BSD-3-Clause
*
*  blit_controller.c
*  handle IRQ, sync events, and drive registers for Blit Engine (Blit configuration A)
*
*/

#if !USE_COMMAND_SEQUENCER

#include <stdlib.h>
#include <stdbool.h>
#include "MIMX9596_cm7.h"
#include "imxdpuv2_be.h"
#include "g2d_macros.h"

#define blit_IRQ_handler DISP_IRQSTEER7_DriverIRQHandler
#define SHADOW_LOAD_INT (1UL << 0U)
#define FRAME_STORE_INT (1UL << 1U)

struct be_blit_cfg;

static void drive_blit_config(struct be_blit_cfg* blitCfg);

static volatile bool shadow_load_complete = true;
static volatile bool frame_store_complete = false;

int check_timeout_blit_eng(int start_ticks, Timeout_type type)
{
    int seconds_passed = (hal_get_current_time() - start_ticks)
                                / CLOCK_TICKS_PER_SEC;

    if (seconds_passed == TIMEOUT_SECONDS)
    {
        switch (type)
        {
            case TIMEOUT_BLIT_SHLD:
                hal_print("Timeout (Blit Engine): waiting for shadow register load\n");
                break;
            case TIMEOUT_BLIT_FRAME_STORE:
                hal_print("Timeout (Blit Engine): waiting for the blit finished\n");
                break;
            default:
                hal_print("%s: unexpected timeout type (%d)\n", __FUNCTION__, type);
                break;
        }
        return -1;
    }
    return 0;
}

int blit_push_configuration(struct be_blit_cfg* blitCfg)
{
    int start = hal_get_current_time();

    // make sure previous operation was executed
    while (shadow_load_complete == false)
    {
        if (check_timeout_blit_eng(start, TIMEOUT_BLIT_SHLD)) {
            return -1;
        }
    }

    // set the engine HW with the user space configuration
    drive_blit_config(blitCfg);

    // prepare Blit Engine interrupts
    shadow_load_complete = false;
    frame_store_complete = false;

    SCB_InvalidateDCache();

    DISPLAY_SEERIS->BLITIRQ_INTERRUPTENABLE0 |= (FRAME_STORE_INT | SHADOW_LOAD_INT);

    // load shadow registers into the active configuration
    DISPLAY_SEERIS->PIXENG_STORE9CFG_STORE9_TRIGGER = 1;

    // trigger blit operation and result storage
    DISPLAY_SEERIS->PIXENG_STORE9_START = 1;

    return 0;
}

// wait for Store unit to store the blit result
int blit_wait_completion(void)
{
    int start = hal_get_current_time();

    while (frame_store_complete == false)
    {
        if (check_timeout_blit_eng(start, TIMEOUT_BLIT_FRAME_STORE)) {
            return -1;
        }
    }

    return 0;
}

// handle Blit Engine interrupts using NVIC
void blit_IRQ_handler(void)
{
    int status = DISPLAY_SEERIS->IRQ_INTERRUPTSTATUS0;

    // check if shadow registers have finished loading
    if (status & SHADOW_LOAD_INT)
    {
        shadow_load_complete = true;
        DISPLAY_SEERIS->BLITIRQ_INTERRUPTCLEAR0 = SHADOW_LOAD_INT;
        DISPLAY_SEERIS->BLITIRQ_INTERRUPTENABLE0 &= ~SHADOW_LOAD_INT;
    }

    // check if Store unit has generated the blit result
    if (status & FRAME_STORE_INT)
    {
        frame_store_complete = true;
        DISPLAY_SEERIS->BLITIRQ_INTERRUPTCLEAR0 = FRAME_STORE_INT;
        DISPLAY_SEERIS->BLITIRQ_INTERRUPTENABLE0 &= ~FRAME_STORE_INT;
    }

    __DSB();
}

// set HW registers using the blit config created by G2D library
static void drive_blit_config(struct be_blit_cfg* blitCfg)
{
    // BlitBlend9
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_CONTROL                 = blitCfg->blitblend.control;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_CONSTANTCOLOR           = blitCfg->blitblend.const_color;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_COLORREDBLENDFUNCTION   = blitCfg->blitblend.red_func;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_COLORGREENBLENDFUNCTION = blitCfg->blitblend.green_func;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_COLORBLUEBLENDFUNCTION  = blitCfg->blitblend.blue_func;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_ALPHABLENDFUNCTION      = blitCfg->blitblend.alpha_func;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_BLENDMODE1              = blitCfg->blitblend.blend_mode1;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9_BLENDMODE2              = blitCfg->blitblend.blend_mode2;

    // FetchDecode9
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_CONTROL                 = blitCfg->fetch_decode.control;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_BURSTBUFFERMANAGEMENT   = blitCfg->fetch_decode.burst_buf;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_BASEADDRESS0            = blitCfg->fetch_decode.buf_address;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_BASEADDRESSMSB0         = blitCfg->fetch_decode.buf_addressMSB;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_SOURCEBUFFERATTRIBUTES0 = blitCfg->fetch_decode.buf_attributes;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_SOURCEBUFFERDIMENSION0  = blitCfg->fetch_decode.buf_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_COLORCOMPONENTBITS0     = blitCfg->fetch_decode.color_bits;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_COLORCOMPONENTSHIFT0    = blitCfg->fetch_decode.color_shift;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_LAYEROFFSET0            = blitCfg->fetch_decode.layer_offset;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_CLIPWINDOWOFFSET0       = blitCfg->fetch_decode.clip_offset;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_CLIPWINDOWDIMENSIONS0   = blitCfg->fetch_decode.clip_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_CONSTANTCOLOR0          = blitCfg->fetch_decode.const_color;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_LAYERPROPERTY0          = blitCfg->fetch_decode.layer_property;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_FRAMEDIMENSIONS         = blitCfg->fetch_decode.frame_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_FRAMERESAMPLING         = blitCfg->fetch_decode.frame_resample;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9_FRAMEPROPERTIES0        = blitCfg->fetch_decode.frame_property;

    // FetchRot9
    DISPLAY_SEERIS->PIXENG_FETCHROT9_CONTROL                 = blitCfg->fetch_persp.control;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_BURSTBUFFERMANAGEMENT   = blitCfg->fetch_persp.burst_buf;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_BASEADDRESS0            = blitCfg->fetch_persp.buf_address;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_BASEADDRESSMSB0         = blitCfg->fetch_persp.buf_addressMSB;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_SOURCEBUFFERATTRIBUTES0 = blitCfg->fetch_persp.buf_attributes;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_SOURCEBUFFERDIMENSION0  = blitCfg->fetch_persp.buf_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_COLORCOMPONENTBITS0     = blitCfg->fetch_persp.color_bits;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_COLORCOMPONENTSHIFT0    = blitCfg->fetch_persp.color_shift;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_LAYEROFFSET0            = blitCfg->fetch_persp.layer_offset;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_CLIPWINDOWOFFSET0       = blitCfg->fetch_persp.clip_offset;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_CLIPWINDOWDIMENSIONS0   = blitCfg->fetch_persp.clip_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_CONSTANTCOLOR0          = blitCfg->fetch_persp.const_color;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_LAYERPROPERTY0          = blitCfg->fetch_persp.layer_property;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_FRAMEDIMENSIONS         = blitCfg->fetch_persp.frame_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHROT9_FRAMERESAMPLING         = blitCfg->fetch_persp.frame_resample;

    // FetchEco9
    DISPLAY_SEERIS->PIXENG_FETCHECO9_CONTROL                 = blitCfg->fetch_eco.control;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_BURSTBUFFERMANAGEMENT   = blitCfg->fetch_eco.burst_buf;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_BASEADDRESS0            = blitCfg->fetch_eco.buf_address;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_BASEADDRESSMSB0         = blitCfg->fetch_eco.buf_addressMSB;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_SOURCEBUFFERATTRIBUTES0 = blitCfg->fetch_eco.buf_attributes;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_SOURCEBUFFERDIMENSION0  = blitCfg->fetch_eco.buf_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_COLORCOMPONENTBITS0     = blitCfg->fetch_eco.color_bits;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_COLORCOMPONENTSHIFT0    = blitCfg->fetch_eco.color_shift;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_LAYEROFFSET0            = blitCfg->fetch_eco.layer_offset;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_CLIPWINDOWOFFSET0       = blitCfg->fetch_eco.clip_offset;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_CLIPWINDOWDIMENSIONS0   = blitCfg->fetch_eco.clip_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_CONSTANTCOLOR0          = blitCfg->fetch_eco.const_color;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_LAYERPROPERTY0          = blitCfg->fetch_eco.layer_property;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_FRAMEDIMENSIONS         = blitCfg->fetch_eco.frame_dimension;
    DISPLAY_SEERIS->PIXENG_FETCHECO9_FRAMERESAMPLING         = blitCfg->fetch_eco.frame_resample;

    // Store9
    DISPLAY_SEERIS->PIXENG_STORE9_CONTROL                      = blitCfg->store.control;
    DISPLAY_SEERIS->PIXENG_STORE9_BURSTBUFFERMANAGEMENT        = blitCfg->store.burst_buf;
    DISPLAY_SEERIS->PIXENG_STORE9_BASEADDRESS0                 = blitCfg->store.buf_address0;
    DISPLAY_SEERIS->PIXENG_STORE9_BASEADDRESSMSB0              = blitCfg->store.buf_addressMSB0;
    DISPLAY_SEERIS->PIXENG_STORE9_DESTINATIONBUFFERATTRIBUTES0 = blitCfg->store.buf_attributes0;
    DISPLAY_SEERIS->PIXENG_STORE9_BASEADDRESS1                 = blitCfg->store.buf_address1;
    DISPLAY_SEERIS->PIXENG_STORE9_BASEADDRESSMSB1              = blitCfg->store.buf_addressMSB1;
    DISPLAY_SEERIS->PIXENG_STORE9_DESTINATIONBUFFERATTRIBUTES1 = blitCfg->store.buf_attributes1;
    DISPLAY_SEERIS->PIXENG_STORE9_BASEADDRESS2                 = blitCfg->store.buf_address2;
    DISPLAY_SEERIS->PIXENG_STORE9_BASEADDRESSMSB2              = blitCfg->store.buf_addressMSB2;
    DISPLAY_SEERIS->PIXENG_STORE9_DESTINATIONBUFFERATTRIBUTES2 = blitCfg->store.buf_attributes2;
    DISPLAY_SEERIS->PIXENG_STORE9_DESTINATIONBUFFERDIMENSION   = blitCfg->store.buf_dimension;
    DISPLAY_SEERIS->PIXENG_STORE9_FRAMEOFFSET                  = blitCfg->store.frame_offset;
    DISPLAY_SEERIS->PIXENG_STORE9_COLORCOMPONENTBITS           = blitCfg->store.color_bits;
    DISPLAY_SEERIS->PIXENG_STORE9_COLORCOMPONENTSHIFT          = blitCfg->store.color_shift;
    DISPLAY_SEERIS->PIXENG_STORE9_STATICCONTROL                = blitCfg->store.encode_control;

    // Rop9
    DISPLAY_SEERIS->PIXENG_ROP9_CONTROL = blitCfg->rop.control;

    // Matrix9
    DISPLAY_SEERIS->PIXENG_MATRIX9_CONTROL = blitCfg->matrix.control;

    // HScaler9
    DISPLAY_SEERIS->PIXENG_HSCALER9_CONTROL = blitCfg->hscaler.control;
    DISPLAY_SEERIS->PIXENG_HSCALER9_SETUP1  = blitCfg->hscaler.setup1;

    // VScaler9
    DISPLAY_SEERIS->PIXENG_VSCALER9_CONTROL = blitCfg->vscaler.control;

    // EngCfg
    DISPLAY_SEERIS->PIXENG_FETCHROT9CFG_FETCHROT9_DYNAMIC       = blitCfg->engcfg.fetchpersp9_dynamic;
    DISPLAY_SEERIS->PIXENG_FETCHDECODE9CFG_FETCHDECODE9_DYNAMIC = blitCfg->engcfg.fetchdecode9_dynamic;
    DISPLAY_SEERIS->PIXENG_ROP9CFG_ROP9_DYNAMIC                 = blitCfg->engcfg.rop9_dynamic;
    DISPLAY_SEERIS->PIXENG_MATRIX9CFG_MATRIX9_DYNAMIC           = blitCfg->engcfg.matrix9_dynamic;
    DISPLAY_SEERIS->PIXENG_HSCALER9CFG_HSCALER9_DYNAMIC         = blitCfg->engcfg.hscaler9_dynamic;
    DISPLAY_SEERIS->PIXENG_VSCALER9CFG_VSCALER9_DYNAMIC         = blitCfg->engcfg.vscaler9_dynamic;
    DISPLAY_SEERIS->PIXENG_BLITBLEND9CFG_BLITBLEND9_DYNAMIC     = blitCfg->engcfg.blitblend9_dynamic;
    DISPLAY_SEERIS->PIXENG_STORE9CFG_STORE9_DYNAMIC             = blitCfg->engcfg.store9_dynamic;
}

#endif
