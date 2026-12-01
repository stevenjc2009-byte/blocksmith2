#include <3ds.h>
#include <stdlib.h>

#include "camscan.h"

#define WAIT_NS 1000000000LL /* a second for one picture */
#define PICTURE_BYTES (CAMSCAN_PIC_W * CAMSCAN_PIC_H * 2)

static uint16_t *s_pic;   /* the picture the camera writes into */
static bool s_init;       /* camInit() done */
static bool s_active;     /* CAMU_Activate() done */
static bool s_capturing;  /* CAMU_StartCapture() done */
static s16 s_unit;        /* the transfer size for CAMU_SetReceiving() */

#define TRY(call)                \
    do {                         \
        if (R_FAILED(call)) {    \
            camscan_close();     \
            return false;        \
        }                        \
    } while (0)

bool camscan_open(void)
{
    u32 max_bytes = 0;

    if (s_init)
        return true;
    s_pic = malloc(PICTURE_BYTES);
    if (s_pic == NULL)
        return false;
    if (R_FAILED(camInit())) {
        free(s_pic);
        s_pic = NULL;
        return false;
    }
    s_init = true;
    TRY(CAMU_SetSize(SELECT_OUT1, SIZE_QVGA, CONTEXT_A));
    TRY(CAMU_SetOutputFormat(SELECT_OUT1, OUTPUT_RGB_565, CONTEXT_A));
    TRY(CAMU_SetFrameRate(SELECT_OUT1, FRAME_RATE_30));
    TRY(CAMU_SetNoiseFilter(SELECT_OUT1, true));
    TRY(CAMU_SetAutoExposure(SELECT_OUT1, true));
    TRY(CAMU_SetAutoWhiteBalance(SELECT_OUT1, true));
    TRY(CAMU_SetTrimming(PORT_CAM1, false));
    TRY(CAMU_GetMaxBytes(&max_bytes, CAMSCAN_PIC_W, CAMSCAN_PIC_H));
    s_unit = (s16)max_bytes;
    TRY(CAMU_SetTransferBytes(PORT_CAM1, max_bytes, CAMSCAN_PIC_W, CAMSCAN_PIC_H));
    TRY(CAMU_Activate(SELECT_OUT1));
    s_active = true;
    TRY(CAMU_ClearBuffer(PORT_CAM1));
    TRY(CAMU_StartCapture(PORT_CAM1));
    s_capturing = true;
    return true;
}

const uint16_t *camscan_frame(void)
{
    Handle event = 0;
    bool got;

    if (!s_capturing)
        return NULL;
    if (R_FAILED(CAMU_SetReceiving(&event, s_pic, PORT_CAM1, PICTURE_BYTES, s_unit)))
        return NULL;
    got = R_SUCCEEDED(svcWaitSynchronization(event, WAIT_NS));
    svcCloseHandle(event);
    if (!got) { /* the capture stalled: stop it and start it again */
        CAMU_StopCapture(PORT_CAM1);
        CAMU_ClearBuffer(PORT_CAM1);
        if (R_FAILED(CAMU_StartCapture(PORT_CAM1)))
            s_capturing = false;
        return NULL;
    }
    return s_pic;
}

void camscan_close(void)
{
    if (s_capturing)
        CAMU_StopCapture(PORT_CAM1);
    if (s_active)
        CAMU_Activate(SELECT_NONE);
    if (s_init)
        camExit();
    s_capturing = s_active = s_init = false;
    free(s_pic);
    s_pic = NULL;
}
