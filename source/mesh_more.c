#include "mesh_more.h"

#include "blocktex.h"

void mesh_turn_uv(MeshVertex v[MESH_FACE_VERTS], int tile)
{
    float uv[4];
    int i;

    blocktex_tile_uv(tile, uv);
    for (i = 0; i < MESH_FACE_VERTS; i++) {
        float fu = (v[i].u - uv[0]) / (uv[2] - uv[0]), fv = (v[i].v - uv[1]) / (uv[3] - uv[1]);

        v[i].u = uv[0] + fv * (uv[2] - uv[0]);
        v[i].v = uv[1] + fu * (uv[3] - uv[1]);
    }
}
