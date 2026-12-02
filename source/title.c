#include <3ds.h>
#include <string.h>

#include "camera.h"
#include "font.h"
#include "gpu.h"
#include "mat4.h"
#include "meshes.h"
#include "skydraw.h"
#include "terrain.h"
#include "title.h"
#include "title_view.h"
#include "update_draw.h"
#include "weather.h"
#include "world_coords.h"

/* The title screen's top screen (title.h, row 7-01). */

#define PI 3.14159265f
#define JOBS 2 /* chunks or meshes made a frame: the start screens do little else */

static World *s_world;
static Weather s_clear; /* all zero: no rain, none coming */
static Mat4 s_proj;
static int s_x, s_z, s_ground; /* the spawn the camera stands over */
static u64 s_start;            /* osGetTime() when it began */
static bool s_making;          /* false once out of memory for a mesh: what is made stays */

void title_begin(World *w)
{
    s_world = w;
    world_release(w);
    world_init(w, TITLE_SEED);
    s_x = s_z = 0;
    terrain_find_spawn(TITLE_SEED, &s_x, &s_z); /* (0, 0) if none */
    s_ground = terrain_height(TITLE_SEED, s_x, s_z);
    memset(&s_clear, 0, sizeof s_clear);
    mat4_persp_tilt(&s_proj, 60.0f * PI / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);
    s_start = osGetTime();
    s_making = true;
}

/* The name over the world, drawn by the CPU once the GPU has copied the
 * frame to the top screen, as frame_banner() draws an achievement's banner. */
static void name(void)
{
    u16 fw = 0, fh = 0;
    u8 *fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh);
    u32 size = (u32)fw * fh * 3;
    int x = title_name_x(fh); /* the picture stands on its side: fh is its width */

    GSPGPU_InvalidateDataCache(fb, size);
    font_draw_bgr8(fb, fh, fw, x + TITLE_SHADOW, TITLE_NAME_Y + TITLE_SHADOW, TITLE_NAME,
                   TITLE_NAME_SCALE, 30, 30, 30);
    font_draw_bgr8(fb, fh, fw, x, TITLE_NAME_Y, TITLE_NAME, TITLE_NAME_SCALE, 255, 255, 255);
    upd_hint_draw_bgr8(fb, fh, fw); /* row 7-14: the version, SELECT CHECK FOR UPDATE */
    GSPGPU_FlushDataCache(fb, size);
}

void title_top(void)
{
    Camera cam;
    Mat4 view, mvp;

    title_view(s_x, s_z, s_ground, (float)(osGetTime() - s_start) / 1000.0f, &cam);
    if (s_making)
        s_making =
            meshes_stream(s_world, block_to_chunk(s_x), block_to_chunk(s_z), TITLE_VIEW, JOBS);
    camera_view(&view, &cam);
    mat4_mul(&mvp, &s_proj, &view);
    gpu_frame_begin();
    skydraw(TITLE_TIME, &s_clear, s_world, &cam, &s_proj, &mvp, TITLE_VIEW);
    meshes_draw(&mvp, cam.x, cam.z); /* OPT-20: nearest first */
    meshes_draw_water(&mvp, cam.x, cam.z); /* overnight 11-30: water: far first */
    gpu_frame_end();
    name();
}

void title_end(void)
{
    meshes_free();
}
