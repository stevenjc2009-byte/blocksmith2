#include <3ds.h>
#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "cloud.h"
#include "gpu.h"
#include "gpu_shade.h"
#include "sky.h"
#include "sky_enclosed.h"
#include "skydraw.h"
#include "stars.h"
#include "under.h"
#include "water.h"

/* The sun and moon squares, in linear memory for the GPU. Written each
 * frame before any draw: the last frame's gpu_frame_end() has waited for
 * the GPU, so it is no longer reading them. Made on first use; if there is
 * no memory for them the sky's colour and the light still change. */
static MeshVertex *s_quads;
static MeshVertex *s_clouds; /* CLOUD_VERTS_MAX (row 3-04), the same way, but */
static CloudCells s_cells;   /* written only when these cells or this grey */
static float s_grey = -1.0f; /* change (fix batch, problem 9; -1: never) */
static int s_cloud_n;
static MeshVertex *s_stars;  /* LIGHT-4: STARS_VERTS_MAX, the same way */
static MeshVertex *s_drops;  /* WEATHER_VERTS_MAX, the same way (row 3-06) */

void skydraw(float t, const Weather *weather, const World *world, const Camera *cam,
             const Mat4 *proj, const Mat4 *mvp, int view)
{
    UnderSky plan; /* und-: the underworld's red haze has no sky, clouds or rain */
    SkyLook look;
    Camera turn = *cam;
    Mat4 turned, sky;
    float start, end, grey;
    bool under = water_eye_under(world, cam->x, cam->y, cam->z); /* row 4-01 */
    float dim = 1.0f; /* overnight 11-30: water: darker the deeper the eye */
    int n, i;

    bool shut; /* PERF-3: walled in all round: no sun, moon, cloud or rain to see */

    under_sky(world->dim, t, weather->strength, &plan);
    look = plan.look;
    shut = !under && (plan.sky || plan.clouds || plan.rain) && sky_enclosed(world, cam->x, cam->y, cam->z);
    if (under) {
        dim = water_under_dim(water_eye_depth(world, cam->x, cam->y, cam->z));
        look.clear = water_fog_color(look.light * dim);
    }
    gpu_set_clear(look.clear);
    gpu_set_look(shade_flicker((float)(osGetTime() % 100000u) * 0.001f),
                 world->dim == UNDER_BELOW ? 0.0f : shade_deep(cam->y)); /* LIGHT-2, LIGHT-7 */
    gpu_set_fog_color(look.clear);
    if (!s_quads)
        s_quads = linearAlloc(SKY_QUADS_MAX * sizeof *s_quads);
    if (s_quads && !under && !shut && plan.sky) {
        turn.x = turn.y = turn.z = 0.0f;
        camera_view(&turned, &turn);
        mat4_mul(&sky, proj, &turned);
        if (!s_stars)
            s_stars = linearAlloc(STARS_VERTS_MAX * sizeof *s_stars);
        if (s_stars) { /* LIGHT-4: stars, behind the sun and moon, night only */
            float fade = stars_fade(look.sun[1], weather->strength), uv[4];

            blocktex_sky_uv(BLOCKTEX_SKY_SUN, uv);
            n = stars_build(6.2831853f * (t - floorf(t)), fade, look.clear, uv, s_stars);
            if (n > 0) {
                GSPGPU_FlushDataCache(s_stars, n * sizeof *s_stars);
                gpu_draw_sky(s_stars, n, &sky);
            }
        }
        n = sky_quads(&look, s_quads);
        GSPGPU_FlushDataCache(s_quads, SKY_QUADS_MAX * sizeof *s_quads);
        gpu_draw_sky(s_quads, n, &sky); /* no fog yet: gpu_frame_begin() */
    }
    if (under) /* overnight 11-30: water: blue-green, dimmed by the depth */
        gpu_set_light_rgb(look.light_rgb[0] * dim * WATER_TINT_R,
                          look.light_rgb[1] * dim * WATER_TINT_G,
                          look.light_rgb[2] * dim * WATER_TINT_B);
    else /* overnight 11-30: lighting: the moon's tint at night */
        gpu_set_light_rgb(look.light_rgb[0], look.light_rgb[1], look.light_rgb[2]);
    if (!s_clouds)
        s_clouds = linearAlloc(CLOUD_VERTS_MAX * sizeof *s_clouds);
    if (s_clouds && !under && !shut && plan.clouds) {
        /* Built in the pattern, before the drift; the matrix moves them
         * on, and the fog is measured from the eye in the pattern too. */
        float shift = cloud_shift(t), px = cam->x - shift;
        CloudCells cells;
        Mat4 move, moved;

        cloud_cells(px, cam->z, &cells);
        grey = 1.0f - WEATHER_CLOUD_GREY * weather->strength;
        if (grey != s_grey || memcmp(&cells, &s_cells, sizeof cells) != 0) {
            n = s_cloud_n = cloud_build(px, cam->z, 0.0f, s_clouds);
            for (i = 0; i < n; i++) {
                s_clouds[i].r *= grey;
                s_clouds[i].g *= grey;
                s_clouds[i].b *= grey;
            }
            GSPGPU_FlushDataCache(s_clouds, n * sizeof *s_clouds);
            s_cells = cells;
            s_grey = grey;
        }
        if (s_cloud_n > 0) {
            mat4_translate(&move, shift, 0.0f, 0.0f);
            mat4_mul(&moved, mvp, &move);
            gpu_set_fog(px, cam->z, CLOUD_FOG_START, CLOUD_RADIUS);
            gpu_draw(s_clouds, s_cloud_n, &moved);
        }
    }
    sky_fog(view, &start, &end);
    start = plan.fog * end;
    if (under) /* overnight 11-30: water: measured up and down too */
        gpu_set_fog_under(cam->x, cam->y, cam->z, WATER_FOG_START, WATER_FOG_END);
    else
        gpu_set_fog(cam->x, cam->z, start, end);
    if (!s_drops)
        s_drops = linearAlloc(WEATHER_VERTS_MAX * sizeof *s_drops);
    if (s_drops && !under && !shut && plan.rain) { /* the rain stops at the water: none to see */
        n = weather_build(weather, world, cam, s_drops);
        if (n > 0) {
            GSPGPU_FlushDataCache(s_drops, n * sizeof *s_drops);
            gpu_draw(s_drops, n, mvp);
        }
    }
}

void skydraw_exit(void)
{
    if (s_quads)
        linearFree(s_quads);
    if (s_clouds)
        linearFree(s_clouds);
    if (s_drops)
        linearFree(s_drops);
    if (s_stars)
        linearFree(s_stars);
    s_quads = s_clouds = s_drops = s_stars = NULL;
    s_grey = -1.0f;
    sky_enclosed_reset();
}
