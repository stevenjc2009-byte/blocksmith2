#include <math.h>
#include <string.h>

#include "mesh_pack.h"

/* oom- (12-01): packed chunk meshes (mesh_pack.h). */

_Static_assert(sizeof(PackedVertex) == 16, "the GPU reads a packed vertex as 16 bytes");

const unsigned char k_mesh_pack_corner[MESH_QUAD_VERTS] = { 0, 1, 2, 5 };

/* v times scale, rounded to the nearest whole, into *out if it lies in
 * lo .. hi. Rounded by hand: floorf is a library call on the 3DS, nine
 * times a vertex. */
static int whole(float v, float scale, int lo, int hi, int *out)
{
    float s = v * scale;

    if (!(s > (float)lo - 0.5f && s < (float)hi + 0.5f)) /* a NaN fails too */
        return 0;
    *out = (int)(s >= 0.0f ? s + 0.5f : s - 0.5f);
    return 1;
}

static int pack_one(const MeshVertex *m, float ox, float oz, PackedVertex *p)
{
    int x, y, z, t, u, v, r, g, b;

    if (!whole(m->x - ox, MESH_PACK_POS, INT16_MIN, INT16_MAX, &x) ||
        !whole(m->y, MESH_PACK_POS, INT16_MIN, INT16_MAX, &y) ||
        !whole(m->z - oz, MESH_PACK_POS, INT16_MIN, INT16_MAX, &z) ||
        !whole(m->t, MESH_PACK_T, INT16_MIN, INT16_MAX, &t) ||
        !whole(m->u, MESH_PACK_UV, INT16_MIN, INT16_MAX, &u) ||
        !whole(m->v, MESH_PACK_UV, INT16_MIN, INT16_MAX, &v) ||
        !whole(m->r, MESH_PACK_RGB, 0, 255, &r) || !whole(m->g, MESH_PACK_RGB, 0, 255, &g) ||
        !whole(m->b, MESH_PACK_RGB, 0, 255, &b))
        return 0;
    p->x = (int16_t)x;
    p->y = (int16_t)y;
    p->z = (int16_t)z;
    p->t = (int16_t)t;
    p->u = (int16_t)u;
    p->v = (int16_t)v;
    p->r = (uint8_t)r;
    p->g = (uint8_t)g;
    p->b = (uint8_t)b;
    p->a = 255;
    return 1;
}

/* v times scale to the nearest whole; not under 0. */
static int nearest(float v, float scale)
{
    return (int)(v * scale + 0.5f);
}

void mesh_pack_face(const MeshVertex q[MESH_QUAD_VERTS], PackedVertex out[MESH_QUAD_VERTS])
{
    int16_t t = (int16_t)nearest(q[0].t, MESH_PACK_T);
    uint8_t r = (uint8_t)nearest(q[0].r, MESH_PACK_RGB), g = (uint8_t)nearest(q[0].g, MESH_PACK_RGB);
    uint8_t b = (uint8_t)nearest(q[0].b, MESH_PACK_RGB);
    int k;

    for (k = 0; k < MESH_QUAD_VERTS; k++) {
        out[k].x = (int16_t)nearest(q[k].x, MESH_PACK_POS);
        out[k].y = (int16_t)nearest(q[k].y, MESH_PACK_POS);
        out[k].z = (int16_t)nearest(q[k].z, MESH_PACK_POS);
        out[k].t = t;
        out[k].u = (int16_t)nearest(q[k].u, MESH_PACK_UV);
        out[k].v = (int16_t)nearest(q[k].v, MESH_PACK_UV);
        out[k].r = r;
        out[k].g = g;
        out[k].b = b;
        out[k].a = 255;
    }
}

void pack_spot(PackSpot *s, float x, float y, float z, int i)
{
    s->at[0] = floorf(x);
    s->at[1] = floorf(y);
    s->at[2] = floorf(z);
    s->per = i == 0 ? PACK_NEAR : MESH_PACK_POS;
}

bool pack_spot_takes(const PackSpot *s, float x, float y, float z)
{
    float dx = fabsf(x - s->at[0]), dy = fabsf(y - s->at[1]), dz = fabsf(z - s->at[2]);
    float far_off = dx > dy ? dx : dy;

    far_off = dz > far_off ? dz : far_off;
    return s->per == PACK_NEAR ? far_off < PACK_NEAR_REACH
                               : far_off >= PACK_NEAR_REACH && far_off < PACK_FAR_REACH;
}

int mesh_pack_spot(const MeshVertex *in, int n, const PackSpot *s, PackedVertex *out)
{
    const MeshVertex *end = in + n;
    int k;

    for (; in < end; in += MESH_FACE_VERTS, out += MESH_QUAD_VERTS) {
        PackedVertex look;

        pack_spot_look(in, &look);
        for (k = 0; k < MESH_QUAD_VERTS; k++) {
            out[k] = look;
            pack_spot_place(s, &in[k_mesh_pack_corner[k]], &out[k]);
        }
    }
    return n / MESH_FACE_VERTS * MESH_QUAD_VERTS;
}

int mesh_pack(const MeshVertex *in, int n, float ox, float oz, PackedVertex *out)
{
    int f, k;

    if (n < 0 || n % MESH_FACE_VERTS != 0)
        return -1;
    for (f = 0; f < n / MESH_FACE_VERTS; f++) {
        const MeshVertex *face = in + f * MESH_FACE_VERTS;

        /* The second triangle must reuse the first's corners 0 and 2. */
        if (memcmp(&face[3], &face[0], sizeof *face) != 0 ||
            memcmp(&face[4], &face[2], sizeof *face) != 0)
            return -1;
        for (k = 0; k < MESH_QUAD_VERTS; k++)
            if (!pack_one(&face[k_mesh_pack_corner[k]], ox, oz, &out[f * MESH_QUAD_VERTS + k]))
                return -1;
    }
    return n / MESH_FACE_VERTS * MESH_QUAD_VERTS;
}

void mesh_unpack(const PackedVertex *p, float ox, float oz, MeshVertex *out)
{
    out->x = (float)p->x / MESH_PACK_POS + ox;
    out->y = (float)p->y / MESH_PACK_POS;
    out->z = (float)p->z / MESH_PACK_POS + oz;
    out->u = (float)p->u / MESH_PACK_UV;
    out->v = (float)p->v / MESH_PACK_UV;
    out->r = (float)p->r / MESH_PACK_RGB;
    out->g = (float)p->g / MESH_PACK_RGB;
    out->b = (float)p->b / MESH_PACK_RGB;
    out->t = (float)p->t / MESH_PACK_T;
}

void mesh_pack_indices(uint16_t *out, int faces)
{
    static const int order[MESH_QUAD_INDICES] = { 0, 1, 2, 0, 2, 3 };
    int f, k;

    for (f = 0; f < faces; f++)
        for (k = 0; k < MESH_QUAD_INDICES; k++)
            out[f * MESH_QUAD_INDICES + k] = (uint16_t)(f * MESH_QUAD_VERTS + order[k]);
}
