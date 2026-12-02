#include "view_cull.h"

/* OPT-1 / OPT-20 (12-02): the chunks the camera can see, and their order
 * (view_cull.h). */

#define PLANES 6

/* The view's planes from mvp's rows (r0 clip x, r1 clip y, r2 clip z,
 * r3 w): a point p is inside plane k when pl[k] . (p, 1) >= 0. Across and
 * up: -w <= x, y <= w; deep: -w <= z (near) and z <= 0 (far: mat4.h). */
static void planes(const Mat4 *mvp, float pl[PLANES][4])
{
    const float (*m)[4] = mvp->m;
    int c;

    for (c = 0; c < 4; c++) {
        pl[0][c] = m[3][c] + m[0][c];
        pl[1][c] = m[3][c] - m[0][c];
        pl[2][c] = m[3][c] + m[1][c];
        pl[3][c] = m[3][c] - m[1][c];
        pl[4][c] = m[3][c] + m[2][c];
        pl[5][c] = -m[2][c];
    }
}

/* Is any of the box lo..hi inside every plane? Each plane is tried at the
 * box's corner farthest along it: if even that is outside, all of it is. */
static bool box_in(const float pl[PLANES][4], const float lo[3], const float hi[3])
{
    int k, c;

    for (k = 0; k < PLANES; k++) {
        float d = pl[k][3];

        for (c = 0; c < 3; c++)
            d += pl[k][c] * (pl[k][c] >= 0.0f ? hi[c] : lo[c]);
        if (d < 0.0f)
            return false;
    }
    return true;
}

static void chunk_box(int cx, int cz, float lo[3], float hi[3])
{
    lo[0] = (float)(cx * CHUNK_SIZE) - VIEW_CULL_MARGIN;
    lo[1] = -VIEW_CULL_MARGIN;
    lo[2] = (float)(cz * CHUNK_SIZE) - VIEW_CULL_MARGIN;
    hi[0] = (float)((cx + 1) * CHUNK_SIZE) + VIEW_CULL_MARGIN;
    hi[1] = (float)WORLD_HEIGHT + VIEW_CULL_MARGIN;
    hi[2] = (float)((cz + 1) * CHUNK_SIZE) + VIEW_CULL_MARGIN;
}

bool view_cull_box_seen(const Mat4 *mvp, const float lo[3], const float hi[3])
{
    float pl[PLANES][4];

    planes(mvp, pl);
    return box_in(pl, lo, hi);
}

bool view_cull_chunk_seen(const Mat4 *mvp, int cx, int cz)
{
    float lo[3], hi[3];

    chunk_box(cx, cz, lo, hi);
    return view_cull_box_seen(mvp, lo, hi);
}

int view_cull_order(const Mat4 *mvp, const int at[][2], int n, float ex, float ez, bool far_first,
                    int order[])
{
    static float d[VIEW_CULL_MAX];
    float pl[PLANES][4], lo[3], hi[3];
    int k, j, m = 0;

    if (n > VIEW_CULL_MAX)
        n = VIEW_CULL_MAX;
    planes(mvp, pl);
    for (k = 0; k < n; k++) {
        float dx, dz, dk;

        chunk_box(at[k][0], at[k][1], lo, hi);
        if (!box_in(pl, lo, hi))
            continue;
        dx = ((float)at[k][0] + 0.5f) * (float)CHUNK_SIZE - ex;
        dz = ((float)at[k][1] + 0.5f) * (float)CHUNK_SIZE - ez;
        dk = far_first ? -(dx * dx + dz * dz) : dx * dx + dz * dz;
        /* Insertion sort, smallest dk first: a few hundred at most. */
        for (j = m; j > 0 && d[j - 1] > dk; j--) {
            d[j] = d[j - 1];
            order[j] = order[j - 1];
        }
        d[j] = dk;
        order[j] = k;
        m++;
    }
    return m;
}
