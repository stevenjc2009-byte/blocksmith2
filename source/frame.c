#include <3ds.h>

#include "achieve_draw.h"
#include "hints.h"
#include "blocktex.h"
#include "crosshair_mesh.h"
#include "dim_banner.h"
#include "fps.h"
#include "frame.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hurtflash.h"

/* Frame pacing, the crosshair and the achievement banner (frame.h), moved
 * out of main.c. */

static MeshVertex *s_cross; /* OPT-6: the crosshair's corners, linear memory, made once */

/* OPT-3: the CPU's overlays for a frame whose list was kept (OVERLAP):
 * drawn when its picture reaches the top screen, a frame later. */
typedef struct {
    float hurt;  /* frame_hurt()'s level */
    bool banner; /* frame_banner() was called */
} Over;

static Over s_next; /* the frame just made */
static Over s_held; /* the frame the GPU draws */
static const Over s_none;

static void draw_banner(void);
static void draw_hurt(float level);

void frame_end(FpsCounter *fps, u64 *paced)
{
    unsigned a = gpu_present(); /* OPT-3: with OVERLAP off only GPU_SWAP_TOP */
    u64 wait, gpu, now;

    if (a & GPU_SHOWN) { /* in the order view_draw() lays them */
        draw_hurt(s_held.hurt);
        if (s_held.banner)
            draw_banner();
    }
    s_held = (a & GPU_SENT) ? s_next : s_none;
    s_next = s_none;
    if (a & GPU_SWAP_TOP)
        gfxSwapBuffers();
    else
        gfxScreenSwapBuffers(GFX_BOTTOM, true); /* the top keeps its picture */
    now = svcGetSystemTick();
    gpu_frame_times(&wait, &gpu);
    fps_work(fps, now - *paced > wait ? now - *paced - wait : 0, gpu); /* PERF-1's C and G */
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
    if (gpu_frame_held())
        s_next.banner = true; /* OPT-3: on its picture, at frame_end() */
    else
        draw_banner();
}

static void draw_banner(void)
{
    u16 fw = 0, fh = 0;
    u8 *fb;
    u32 size;

    if (achieve_live()->banner == ACHIEVE_NONE && !dim_banner_on(dim_banner_live()) &&
        hints_live()->showing == HINTS_NONE)
        return; /* OPT-6: the picture is not touched */
    fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh);
    size = (u32)fw * fh * 3;
    GSPGPU_InvalidateDataCache(fb, size);
    if (achieve_live()->banner != ACHIEVE_NONE)
        achieve_banner_draw_bgr8(fb, fh, fw, achieve_live()); /* row 7-07 */
    dim_banner_draw_bgr8(fb, fh, fw, dim_banner_live()); /* DIM-18: under it */
    hints_draw_bgr8(fb, fh, fw, hints_live()); /* FEAT-1, low on the screen */
    GSPGPU_FlushDataCache(fb, size);
}

void frame_hurt(float level)
{
    if (gpu_frame_held())
        s_next.hurt = level; /* OPT-3: on its picture, at frame_end() */
    else
        draw_hurt(level);
}

static void draw_hurt(float level)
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
