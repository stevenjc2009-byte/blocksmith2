#include <math.h>

#include "block.h"
#include "raycast.h"
#include "shape.h"
#include "shape_world.h"

#define FAR 1e30f /* "never": an axis the ray does not move along */

/* One axis of the walk: which way it steps, how far along the ray the next
 * block boundary is, and how far apart the boundaries are. */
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

/* fxs-: the ray from o along d (unit) against the drawn boxes
 * (shape_parts()) of shaped block b at (x, y, z): true, with the face it
 * came in by and how far along, where it meets the nearest within reach;
 * false where it goes through the cell's empty part (a slab's other half,
 * past a fence's post or a pane), on to what is behind. */
static bool shape_hit(const World *w, int b, int x, int y, int z, const float o[3], const float d[3],
                      float reach, int *face, float *dist)
{
    static const int k_in[3][2] = { { FACE_NEG_X, FACE_POS_X }, { FACE_NEG_Y, FACE_POS_Y },
                                    { FACE_NEG_Z, FACE_POS_Z } }; /* entered going + or - */
    ShapeBox box[SHAPE_BOXES_MAX];
    float at[3] = { (float)x, (float)y, (float)z };
    int n = shape_parts(b, world_shape_state(w, x, y, z), world_shape_links(w, x, y, z), box), m, a;
    bool hit = false;

    for (m = 0; m < n; m++) {
        float t0 = -FAR, t1 = FAR;
        int f = FACE_POS_Y;

        for (a = 0; a < 3; a++) {
            float lo = at[a] + box[m].lo[a], hi = at[a] + box[m].hi[a], ta, tb;

            if (d[a] == 0.0f) {
                if (o[a] < lo || o[a] > hi)
                    break;
                continue;
            }
            ta = (lo - o[a]) / d[a];
            tb = (hi - o[a]) / d[a];
            if (ta > tb) {
                float s = ta;

                ta = tb;
                tb = s;
            }
            if (ta > t0) {
                t0 = ta;
                f = k_in[a][d[a] < 0.0f];
            }
            if (tb < t1)
                t1 = tb;
        }
        if (a < 3 || t0 > t1 || t0 < 0.0f || t0 > reach || (hit && t0 >= *dist))
            continue;
        *dist = t0;
        *face = f;
        hit = true;
    }
    return hit;
}

/* bkt- group: does block b stop a ray of this mode (raycast_fluid())? */
static bool stops(int b, int mode)
{
    if (b == BLOCK_AIR || b == BLOCK_RIFT) /* und-: a ray goes through a rift, to its frame */
        return false;
    if (mode == RAY_SOURCES && (block_is_water(b) || block_is_lava(b)))
        return b == BLOCK_WATER || b == BLOCK_LAVA; /* past flowing, at a source */
    if (mode == RAY_PAST_LAVA)
        return !block_is_lava(b);
    return !block_is_water(b); /* rows 4-01, 4-04: through water */
}

bool raycast(const World *w, float ox, float oy, float oz,
             float dx, float dy, float dz, float reach, RayHit *hit)
{
    return raycast_fluid(w, ox, oy, oz, dx, dy, dz, reach, RAY_PAST_WATER, hit);
}

bool raycast_fluid(const World *w, float ox, float oy, float oz, float dx, float dy, float dz,
                   float reach, int mode, RayHit *hit)
{
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    int x, y, z, sx, sy, sz, face, b;
    float nx, ny, nz, gx, gy, gz, t, o[3], d[3];

    if (!(len > 0.0f))
        return false;
    dx /= len;
    dy /= len;
    dz /= len;
    o[0] = ox;
    o[1] = oy;
    o[2] = oz;
    d[0] = dx;
    d[1] = dy;
    d[2] = dz;
    x = (int)floorf(ox);
    y = (int)floorf(oy);
    z = (int)floorf(oz);
    axis(ox, dx, x, &sx, &nx, &gx);
    axis(oy, dy, y, &sy, &ny, &gy);
    axis(oz, dz, z, &sz, &nz, &gz);

    /* Step into whichever neighbour block the ray reaches first (Amanatides
     * and Woo). Every step moves a boundary at least one block further on,
     * so the walk ends. */
    for (;;) {
        if (nx <= ny && nx <= nz) {
            t = nx;
            x += sx;
            nx += gx;
            face = sx > 0 ? FACE_NEG_X : FACE_POS_X;
        } else if (ny <= nz) {
            t = ny;
            y += sy;
            ny += gy;
            face = sy > 0 ? FACE_NEG_Y : FACE_POS_Y;
        } else {
            t = nz;
            z += sz;
            nz += gz;
            face = sz > 0 ? FACE_NEG_Z : FACE_POS_Z;
        }
        if (t > reach)
            return false;
        b = world_get(w, x, y, z);
        if (stops(b, mode) &&
            (shape_kind(b) == SHAPE_NONE || shape_hit(w, b, x, y, z, o, d, reach, &face, &t))) {
            hit->x = x;
            hit->y = y;
            hit->z = z;
            hit->face = face;
            hit->dist = t;
            return true;
        }
    }
}
