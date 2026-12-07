#include "build.h"

#include <math.h>
#include <string.h>

#include "block.h"

/* BUILD-3: the sphere, hollow sphere, circle and mirror (build.h). */

int build_radius(const int a[3], const int b[3], bool flat)
{
    double dx = (double)b[0] - a[0], dy = flat ? 0.0 : (double)b[1] - a[1], dz = (double)b[2] - a[2];

    return (int)floor(sqrt(dx * dx + dy * dy + dz * dz) + 0.5);
}

/* Within r + 1/2 of the centre: 4 d^2 <= (2 r + 1)^2. */
static bool in_ball(long long x, long long y, long long z, int r)
{
    long long d = 2LL * r + 1;

    return 4 * (x * x + y * y + z * z) <= d * d;
}

bool build_shape_has(const BuildJob *j, const int c[3])
{
    long long x = (long long)c[0] - j->a[0], y = (long long)c[1] - j->a[1], z = (long long)c[2] - j->a[2];

    if (!in_ball(x, y, z, j->r))
        return false;
    if (j->op == BOP_SPHERE)
        return true;
    if (j->op == BOP_CIRCLE) /* y is 0: the ring, a side on the outside */
        return !in_ball(x + 1, 0, z, j->r) || !in_ball(x - 1, 0, z, j->r) || !in_ball(x, 0, z + 1, j->r) ||
               !in_ball(x, 0, z - 1, j->r);
    return !in_ball(x + 1, y, z, j->r) || !in_ball(x - 1, y, z, j->r) || !in_ball(x, y + 1, z, j->r) ||
           !in_ball(x, y - 1, z, j->r) || !in_ball(x, y, z + 1, j->r) || !in_ball(x, y, z - 1, j->r);
}

bool build_shape_start(Build *bd, const World *w, BuildOp op, int held)
{
    BuildJob *j = &bd->job;
    bool flat = op == BOP_CIRCLE;
    int r, lo[3], hi[3], k;

    if (!bd->has_a || !bd->has_b) {
        bd->note = BNOTE_NEED_MARKS;
        bd->note_age = 0.0f;
        return false;
    }
    r = build_radius(bd->a, bd->b, flat);
    for (k = 0; k < 3; k++) {
        int span = flat && k == 1 ? 0 : r;

        lo[k] = bd->a[k] - span;
        hi[k] = bd->a[k] + span;
    }
    if (r > BUILD_MAX_BLOCKS || build_volume(lo, hi) > BUILD_MAX_BLOCKS) {
        bd->note = BNOTE_TOO_BIG;
        bd->note_age = 0.0f;
        return false;
    }
    memset(j, 0, sizeof *j);
    j->op = op;
    memcpy(j->lo, lo, sizeof j->lo);
    memcpy(j->hi, hi, sizeof j->hi);
    memcpy(j->a, bd->a, sizeof j->a);
    j->r = r;
    j->block = held;
    j->total = (int)build_volume(lo, hi);
    build_undo_begin(bd, w, lo, j->total);
    return true;
}

void build_mirror(Build *bd, int axis)
{
    int dx = bd->clip_dim[0], dy = bd->clip_dim[1], dz = bd->clip_dim[2], x, y, z;

    for (z = 0; z < (axis == 2 ? dz / 2 : dz); z++)
        for (x = 0; x < (axis == 2 ? dx : dx / 2); x++)
            for (y = 0; y < dy; y++) {
                int fx = axis == 2 ? x : dx - 1 - x, fz = axis == 2 ? dz - 1 - z : z;
                uint8_t *p = &bd->clip[(z * dx + x) * dy + y], *q = &bd->clip[(fz * dx + fx) * dy + y], t = *p;

                *p = *q;
                *q = t;
            }
}
