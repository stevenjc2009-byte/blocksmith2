#ifndef TEST_CREATURE_MESH_H
#define TEST_CREATURE_MESH_H

#include <string.h>

#include "blocktex.h"
#include "creature_mesh.h"

/* Helpers shared by test_creature_mesh.c and test_creature_mesh_farm.c; the
 * including file declares s_atlas before this. */

/* Texel (x, y) of a tile, y from the top of the tile. */
static inline uint32_t texel(int tile, int x, int y)
{
    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    return s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
}

static inline int chan(uint32_t c, int k) { return (int)((c >> (24 - 8 * k)) & 0xFF); } /* 0 r, 1 g, 2 b, 3 a */
static inline int sum3(uint32_t c) { return chan(c, 0) + chan(c, 1) + chan(c, 2); }

/* Does vertex v show tile `tile`? */
static inline bool on_tile(const MeshVertex *v, int tile)
{
    float uv[4];

    blocktex_tile_uv(tile, uv);
    return v->u >= uv[0] - 1e-6f && v->u <= uv[2] + 1e-6f && v->v >= uv[1] - 1e-6f && v->v <= uv[3] + 1e-6f;
}

static inline Creature pig(float x, float y, float z, float yaw, float t)
{
    Creature c;

    memset(&c, 0, sizeof c);
    c.live = true;
    c.kind = CREATURE_PIG;
    c.x = x;
    c.y = y;
    c.z = z;
    c.yaw = yaw;
    c.t = t;
    return c;
}

/* The middle of the vertices showing tile `tile`, and how many there are. */
static inline int tile_middle(const MeshVertex *v, int n, int tile, float m[3])
{
    int i, k = 0;

    m[0] = m[1] = m[2] = 0.0f;
    for (i = 0; i < n; i++)
        if (on_tile(&v[i], tile)) {
            m[0] += v[i].x;
            m[1] += v[i].y;
            m[2] += v[i].z;
            k++;
        }
    if (k > 0) {
        m[0] /= (float)k;
        m[1] /= (float)k;
        m[2] /= (float)k;
    }
    return k;
}

#endif
