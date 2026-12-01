#include "mesh.h"

#include "block.h"
#include "blocktex.h"

/* blk- group: the lantern's shape (mesh.h). */

/* One face of the box b (x0, y0, z0, x1, y1, z1, sixteenths of the cell at
 * (x, y, z)), showing uv, glowing (t = 1) as a torch does. */
static void box_face(MeshVertex out[MESH_FACE_VERTS], float x, float y, float z, int face,
                     const unsigned char b[6], const float uv[4])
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
        v->t = 1.0f;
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
                 k_faces[k] == FACE_POS_Y ? top : side);
        box_face(out + (5 + k) * MESH_FACE_VERTS, x, y, z, k_faces[k], k_cap, cap);
    }
    return MESH_LANTERN_VERTS;
}
