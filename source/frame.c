#include <3ds.h>

#include "achieve_draw.h"
#include "blocktex.h"
#include "crosshair_mesh.h"
#include "fps.h"
#include "frame.h"
#include "gpu.h"
#include "hurtflash.h"

/* Frame pacing, the crosshair and the achievement banner (frame.h), moved
 * out of main.c. */

static MeshVertex *s_cross; /* OPT-6: the crosshair's corners, linear memory, made once */

void frame_end(FpsCounter *fps, u64 *paced)
{
    gfxSwapBuffers();
    do
        gspWaitForVBlank();
    while (!fps_pace_done(*paced, svcGetSystemTick()));
    *paced = svcGetSystemTick();
    fps_frame(fps, *paced);
}

void frame_crosshair(void)
{
    Mat4 m;

    if (!s_cross) {
        float uv[4];

        s_cross = linearAlloc(CROSSHAIR_VERTS * sizeof *s_cross);
        if (!s_cross)
            return; /* no memory: no crosshair, the game goes on */
        blocktex_tile_uv(TILE_CLOUD, uv); /* plain white */
        crosshair_mesh(s_cross, (uv[0] + uv[2]) * 0.5f, (uv[1] + uv[3]) * 0.5f);
        GSPGPU_FlushDataCache(s_cross, CROSSHAIR_VERTS * sizeof *s_cross);
    }
    crosshair_mvp(&m);
    gpu_set_light(1.0f);
    gpu_set_fog(0.0f, 0.0f, 0.0f, 0.0f);
    gpu_draw_front(s_cross, CROSSHAIR_VERTS, &m);
}

void frame_banner(void)
{
    u16 fw = 0, fh = 0;
    u8 *fb;
    u32 size;

    if (achieve_live()->banner == ACHIEVE_NONE)
        return; /* OPT-6: the picture is not touched */
    fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh);
    size = (u32)fw * fh * 3;
    GSPGPU_InvalidateDataCache(fb, size);
    achieve_banner_draw_bgr8(fb, fh, fw, achieve_live()); /* row 7-07 */
    GSPGPU_FlushDataCache(fb, size);
}

void frame_hurt(float level)
{
    u16 fw = 0, fh = 0;
    u8 *fb;
    u32 size;

    if (level <= 0.0f)
        return; /* the picture is not touched */
    fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh);
    size = (u32)fw * fh * 3;
    GSPGPU_InvalidateDataCache(fb, size);
    hurtflash_draw_bgr8(fb, fh, fw, level);
    GSPGPU_FlushDataCache(fb, size);
}

void frame_exit(void)
{
    if (s_cross)
        linearFree(s_cross);
    s_cross = NULL;
}
