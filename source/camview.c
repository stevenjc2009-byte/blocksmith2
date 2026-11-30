#include <math.h>

#include "camview.h"
#include "player.h"

/* Where the top screen looks from (camview.h), row 7-08. */

#define PI 3.14159265f
#define FAR 1e30f /* "never": an axis the ray does not move along */

int camview_next(int mode)
{
    return mode >= 0 && mode < CAMVIEW_MODES - 1 ? mode + 1 : CAMVIEW_FIRST;
}

bool camview_third(int mode)
{
    return mode == CAMVIEW_BEHIND || mode == CAMVIEW_FRONT;
}

bool camview_crosshair(int mode)
{
    return mode != CAMVIEW_FRONT;
}

bool camview_figure(int mode, float dist)
{
    return camview_third(mode) && dist >= CAMVIEW_HIDE;
}

/* One axis of the walk, as raycast.c's: which way it steps, how far along
 * the ray the next block boundary is, and how far apart they are. */
static void axis(float o, float d, int cell, int *step, float *next, float *gap)
{
    if (d > 0.0f) {
        *step = 1;
        *next = ((float)(cell + 1) - o) / d;
        *gap = 1.0f / d;
    } else if (d < 0.0f) {
        *step = -1;
        *next = (o - (float)cell) / -d;
        *gap = -1.0f / d;
    } else {
        *step = 0;
        *next = FAR;
        *gap = FAR;
    }
}

/* How far one ray from (ox, oy, oz) along unit d goes, up to want, before
 * it enters a block that stops the player. The block it starts in is not
 * looked at: the eye's own box corner may poke into a ceiling. */
static float ray(const World *w, float ox, float oy, float oz, const float d[3], float want)
{
    int x = (int)floorf(ox), y = (int)floorf(oy), z = (int)floorf(oz), sx, sy, sz;
    float nx, ny, nz, gx, gy, gz, t;

    axis(ox, d[0], x, &sx, &nx, &gx);
    axis(oy, d[1], y, &sy, &ny, &gy);
    axis(oz, d[2], z, &sz, &nz, &gz);
    for (;;) {
        if (nx <= ny && nx <= nz) {
            t = nx;
            x += sx;
            nx += gx;
        } else if (ny <= nz) {
            t = ny;
            y += sy;
            ny += gy;
        } else {
            t = nz;
            z += sz;
            nz += gz;
        }
        if (t >= want)
            return want;
        if (player_solid(w, x, y, z))
            return t;
    }
}

float camview_reach(const World *w, float x, float y, float z, const float d[3], float want)
{
    int k;

    for (k = 0; k < CAMVIEW_RAYS; k++) {
        float t = ray(w, x + (k & 1 ? CAMVIEW_GAP : -CAMVIEW_GAP), y + (k & 2 ? CAMVIEW_GAP : -CAMVIEW_GAP),
                      z + (k & 4 ? CAMVIEW_GAP : -CAMVIEW_GAP), d, want);

        if (t < want)
            want = t;
    }
    return want;
}

float camview_place(const World *w, const Camera *eye, int mode, Camera *out)
{
    float f[3], dist;

    *out = *eye;
    if (!camview_third(mode))
        return 0.0f;
    camera_forward(eye, f);
    if (mode == CAMVIEW_BEHIND) {
        f[0] = -f[0];
        f[1] = -f[1];
        f[2] = -f[2];
    } else {
        camera_turn(out, PI, -2.0f * eye->pitch); /* turned round to face the eye */
    }
    dist = camview_reach(w, eye->x, eye->y, eye->z, f, CAMVIEW_BACK);
    out->x = eye->x + f[0] * dist;
    out->y = eye->y + f[1] * dist;
    out->z = eye->z + f[2] * dist;
    return dist;
}
