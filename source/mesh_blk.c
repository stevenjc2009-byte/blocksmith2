#include "mesh.h"

#include "block.h"
#include "blocktex.h"

/* blk- group: the lantern's shape (mesh.h); dye- group: a cocoa pod's. */

/* One face of the box b (x0, y0, z0, x1, y1, z1, sixteenths of the cell at
 * (x, y, z)), showing uv, with torch light t (a lantern's 1: it glows as a
 * torch does). */
static void box_face(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z, int face,
                     const unsigned char b[6], const float uv[4], float t)
{
    static const unsigned char k_tri[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        int c = k_tri[i];
        const signed char *p = mesh_face_corner(face, c);
        MeshVertex *v = &out[i];

        v->x = x + (float)b[p[0] ? 3 : 0] / 16.0f;
        v->y = y + (float)b[p[1] ? 4 : 1] / 16.0f;
        v->z = z + (float)b[p[2] ? 5 : 2] / 16.0f;
        v->u = (c == 1 || c == 2) ? uv[2] : uv[0];
        v->v = (c >= 2) ? uv[3] : uv[1];
        v->r = v->g = v->b = mesh_face_shade(face);
        v->t = t;
    }
}

int mesh_lantern(MeshVertex out[MESH_LANTERN_VERTS], float x, float y, float z)
{
    static const unsigned char k_faces[5] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Y, FACE_POS_Z, FACE_NEG_Z };
    static const unsigned char k_body[6] = { 4, 0, 4, 12, 10, 12 };
    static const unsigned char k_cap[6] = { 6, 10, 6, 10, 12, 10 };
    float side[4], top[4], cap[4];
    int k;

    blocktex_sub_uv(TILE_LANTERN, 4, 6, 12, 16, side);
    blocktex_sub_uv(TILE_LANTERN, 4, 6, 12, 14, top);
    blocktex_sub_uv(TILE_LANTERN, 6, 4, 10, 6, cap);
    for (k = 0; k < 5; k++) {
        box_face(out + k * MESH_FACE_VERTS, x, y, z, k_faces[k], k_body,
                 k_faces[k] == FACE_POS_Y ? top : side, 1.0f);
        box_face(out + (5 + k) * MESH_FACE_VERTS, x, y, z, k_faces[k], k_cap, cap, 1.0f);
    }
    return MESH_LANTERN_VERTS;
}

int mesh_cocoa(MeshVertex out[MESH_COCOA_VERTS], float x, float y, float z, int block, bool middle, float t)
{
    int f = block_cocoa_face(block), k;
    unsigned char b[6] = { 4, 3, 4, 12, 12, 12 }; /* through the middle */
    float side[4], end[4];

    if (f < 0)
        return 0;
    if (!middle) { /* against its log, one step back from the way it faces */
        int axis = (f == FACE_POS_X || f == FACE_NEG_X) ? 0 : 2;
        bool pos = f == FACE_POS_X || f == FACE_POS_Z;

        b[axis] = pos ? 1 : 16 - 1 - MESH_COCOA_DEEP;
        b[axis + 3] = (unsigned char)(b[axis] + MESH_COCOA_DEEP);
    }
    blocktex_sub_uv(TILE_COCOA, 4, 3, 12, 12, side);
    blocktex_sub_uv(TILE_COCOA, 4, 4, 12, 12, end);
    for (k = 0; k < MESH_COCOA_FACES; k++)
        box_face(out + k * MESH_FACE_VERTS, x, y, z, k, b,
                 (k == FACE_POS_Y || k == FACE_NEG_Y) ? end : side, t);
    return MESH_COCOA_VERTS;
}
