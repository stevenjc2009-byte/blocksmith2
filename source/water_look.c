#include <math.h>

#include "water_look.h"

/* Overnight 11-30: water (water_look.h). */

/* Each way's step, going round from +z. */
static const signed char k_step[WATER_DIRS][2] = {
    { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 },
};

#define FLAT 1e-4f       /* a slope under this is flat */
#define TAN_EIGHTH 0.41421356f /* tan 22.5 degrees: halfway to the next way */

/* -1, 0 or 1: a's sign, 0 when it is small beside b. */
static int snap(float a, float b)
{
    if (fabsf(a) <= fabsf(b) * TAN_EIGHTH)
        return 0;
    return a > 0.0f ? 1 : -1;
}

int water_top_dir(const float h[4])
{
    /* Downhill: against the slope across x and across z. */
    float dx = (h[0] + h[2] - h[1] - h[3]) * 0.5f;
    float dz = (h[0] + h[1] - h[2] - h[3]) * 0.5f;
    int sx, sz, i;

    if (fabsf(dx) < FLAT && fabsf(dz) < FLAT)
        return WATER_DIR_NONE;
    sx = snap(dx, dz);
    sz = snap(dz, dx);
    for (i = 0; i < WATER_DIRS; i++)
        if (k_step[i][0] == sx && k_step[i][1] == sz)
            return i;
    return WATER_DIR_NONE; /* not reached: one of sx, sz is not 0 */
}

void water_dir_step(int dir, int *dx, int *dz)
{
    if (dir < 0 || dir >= WATER_DIRS) {
        *dx = *dz = 0;
        return;
    }
    *dx = k_step[dir][0];
    *dz = k_step[dir][1];
}

void water_top_uv(int dir, int cx, int cz, const float uv[4], float out[2])
{
    float ox = (float)cx - 0.5f, oz = (float)cz - 0.5f, k, s, t;
    int dx, dz;

    water_dir_step(dir, &dx, &dz);
    if (dx == 0 && dz == 0)
        dz = 1; /* upright */
    /* Down the tile is the way (dx, dz), across it (dz, -dx): a turn, not
     * a mirror. Across a corner the way is sqrt 2 long and the square that
     * fits is 1 / sqrt 2 across, so both come to a half. */
    k = dx != 0 && dz != 0 ? 0.5f : 1.0f;
    s = 0.5f + k * (ox * (float)dz - oz * (float)dx);
    t = 0.5f + k * (ox * (float)dx + oz * (float)dz);
    out[0] = uv[0] + s * (uv[2] - uv[0]);
    out[1] = uv[3] - t * (uv[3] - uv[1]);
}

void water_order_far_first(const float x[], const float z[], int n, float ex, float ez,
                           int order[])
{
    float d[WATER_ORDER_MAX];
    int i, j;

    if (n > WATER_ORDER_MAX)
        n = WATER_ORDER_MAX;
    for (i = 0; i < n; i++) { /* insertion sort: a few hundred at most, nearly sorted */
        float dx = x[i] - ex, dz = z[i] - ez, di = dx * dx + dz * dz;

        for (j = i; j > 0 && d[j - 1] < di; j--) {
            d[j] = d[j - 1];
            order[j] = order[j - 1];
        }
        d[j] = di;
        order[j] = i;
    }
}
