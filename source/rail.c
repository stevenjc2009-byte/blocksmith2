#include "rail.h"

#include <math.h>

/* Each shape's two ends, in RAIL_* order. */
static const signed char k_end[RAIL_SHAPES][2] = {
    { FACE_NEG_Z, FACE_POS_Z }, { FACE_NEG_X, FACE_POS_X },
    { FACE_POS_X, FACE_POS_Z }, { FACE_NEG_X, FACE_POS_Z },
    { FACE_NEG_X, FACE_NEG_Z }, { FACE_POS_X, FACE_NEG_Z },
    { FACE_NEG_X, FACE_POS_X }, { FACE_POS_X, FACE_NEG_X },
    { FACE_NEG_Z, FACE_POS_Z }, { FACE_POS_Z, FACE_NEG_Z },
};

/* The four sides, in the order they are tried. */
static const int k_side[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };

int rail_end(int b, int k)
{
    if (!block_is_rail(b) || k < 0 || k > 1)
        return -1;
    return k_end[b - BLOCK_RAIL][k];
}

bool rail_has_end(int b, int f)
{
    return block_is_rail(b) && (k_end[b - BLOCK_RAIL][0] == f || k_end[b - BLOCK_RAIL][1] == f);
}

int rail_rise(int b)
{
    if (!block_is_rail(b) || b - BLOCK_RAIL < RAIL_UP_PX)
        return -1;
    return k_end[b - BLOCK_RAIL][1]; /* an ascending rail's second end is its high one */
}

bool rail_link(const World *w, int x, int y, int z, int f, int *nx, int *ny, int *nz)
{
    int b = world_get(w, x, y, z), back = f ^ 1, c; /* FACE_* pairs: f ^ 1 the other way */

    if (!rail_has_end(b, f))
        return false;
    x += block_face_dx(f);
    z += block_face_dz(f);
    if (rail_rise(b) == f) /* up past its high end, onto a rail's low end */
        y++;
    c = world_get(w, x, y, z);
    if (!block_is_rail(c) && rail_rise(b) != f) { /* nothing level: down onto a rail's high end */
        c = world_get(w, x, y - 1, z);
        if (!rail_has_end(c, back) || rail_rise(c) != back)
            return false;
        y--;
    } else if (!rail_has_end(c, back) || rail_rise(c) == back) {
        return false;
    }
    *nx = x;
    *ny = y;
    *nz = z;
    return true;
}

int rail_links(const World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), k, n = 0, nx, ny, nz;

    for (k = 0; k < 2; k++)
        n += rail_end(b, k) >= 0 && rail_link(w, x, y, z, rail_end(b, k), &nx, &ny, &nz);
    return n;
}

/* Would the rail at (x, y, z), if there is one, join a rail on its side
 * `toward`: does it already face that way, or have an end free? */
static bool takes(const World *w, int x, int y, int z, int toward)
{
    int b = world_get(w, x, y, z);

    return block_is_rail(b) && (rail_has_end(b, toward) || rail_links(w, x, y, z) < 2);
}

int rail_shape(const World *w, int x, int y, int z, int alone)
{
    bool flat[4];
    int k, xs, zs;

    for (k = 0; k < 4; k++) {
        int f = k_side[k], ax = x + block_face_dx(f), az = z + block_face_dz(f), b = world_get(w, ax, y + 1, az);

        /* A rail a block up, with its low end this way: climb to it. */
        if (takes(w, ax, y + 1, az, f ^ 1) && rail_rise(b) != (f ^ 1))
            return BLOCK_RAIL + (f == FACE_POS_X ? RAIL_UP_PX : f == FACE_NEG_X ? RAIL_UP_NX
                                 : f == FACE_POS_Z ? RAIL_UP_PZ : RAIL_UP_NZ);
        flat[k] = takes(w, ax, y, az, f ^ 1) || takes(w, ax, y - 1, az, f ^ 1);
    }
    xs = flat[0] + flat[1];
    zs = flat[2] + flat[3];
    if (xs == 2 && zs != 2)
        return BLOCK_RAIL + RAIL_X;
    if (zs == 2 && xs != 2)
        return BLOCK_RAIL + RAIL_Z;
    if (xs == 1 && zs == 1) /* a corner */
        return BLOCK_RAIL + (flat[0] ? (flat[2] ? RAIL_PX_PZ : RAIL_PX_NZ) : (flat[2] ? RAIL_NX_PZ : RAIL_NX_NZ));
    if (xs == 1)
        return BLOCK_RAIL + RAIL_X;
    if (zs == 1)
        return BLOCK_RAIL + RAIL_Z;
    return alone;
}

/* Does an end of the rail at (x, y, z) lead to (px, py, pz)? */
static bool leads_to(const World *w, int x, int y, int z, int px, int py, int pz)
{
    int b = world_get(w, x, y, z), k, nx, ny, nz;

    for (k = 0; k < 2; k++)
        if (rail_link(w, x, y, z, rail_end(b, k), &nx, &ny, &nz) && nx == px && ny == py && nz == pz)
            return true;
    return false;
}

void rail_lay(World *w, int x, int y, int z, float yaw)
{
    /* Alone, along the way the player looks (camera.h: yaw 0 looks along -z). */
    int alone = BLOCK_RAIL + (fabsf(sinf(yaw)) > fabsf(cosf(yaw)) ? RAIL_X : RAIL_Z), k, dy;

    world_set(w, x, y, z, rail_shape(w, x, y, z, alone));
    for (k = 0; k < 4; k++)
        for (dy = -1; dy <= 1; dy++) {
            int f = k_side[k], ax = x + block_face_dx(f), ay = y + dy, az = z + block_face_dz(f);
            int b = world_get(w, ax, ay, az);

            if (block_is_rail(b) && !leads_to(w, ax, ay, az, x, y, z) && rail_links(w, ax, ay, az) < 2)
                world_set(w, ax, ay, az, rail_shape(w, ax, ay, az, b));
        }
}
