#include "biome.h"
#include "block.h"
#include "terrain_noise.h"
#include "trees_internal.h"

/* v0.4.0 (BLK-20, BLK-25): vines on jungle trunks, and podzol under the
 * spruces. Both go over what the trees wrote, from each tree's salt alone,
 * and only into cells of the chunk the canvas is, so every chunk that
 * holds a tree's trunk or the ground under it agrees. */

#define VINE_TREE_ODDS 3 /* one jungle tree in this many wears vines */
#define VINE_SIDE_ODDS 2 /* ... on each side of its trunk one time in this */
#define VINE_MIN_LEN 3
#define PODZOL_REACH 2

static bool same_chunk(int a, int b)
{
    return structure_floor_div(a, CHUNK_SIZE) == structure_floor_div(b, CHUNK_SIZE);
}

static bool inside(const StructCanvas *cv, int x, int z)
{
    return x >= cv->x0 && x < cv->x0 + cv->w && z >= cv->z0 && z < cv->z0 + cv->d;
}

void trees_vines(const StructCanvas *cv, const Tree *t, int n)
{
    static const int k_sides[4] = { FACE_POS_X, FACE_NEG_X, FACE_POS_Z, FACE_NEG_Z };
    int i, y, k;

    for (i = 0; i < n; i++) {
        if (t[i].kind != TREE_JUNGLE || noise_hash(t[i].salt ^ 0x71AE0u, 0, 0) % VINE_TREE_ODDS != 0)
            continue;
        for (k = 0; k < 4; k++) {
            int x = t[i].x + block_face_dx(k_sides[k]), z = t[i].z + block_face_dz(k_sides[k]);
            uint32_t h = noise_hash(t[i].salt ^ 0x71AE1u, k, 0);
            int len = VINE_MIN_LEN + (int)(h >> 8) % 4;

            if (h % VINE_SIDE_ODDS != 0 || !same_chunk(x, t[i].x) || !same_chunk(z, t[i].z) || !inside(cv, x, z))
                continue;
            for (y = t[i].y + 1; y <= t[i].y + len; y++)
                if (structure_canvas_get(cv, t[i].x, y, t[i].z) == BLOCK_JUNGLE_LOG &&
                    structure_canvas_get(cv, x, y, z) == BLOCK_AIR)
                    structure_canvas_set(cv, x, y, z, BLOCK_VINE);
        }
    }
}

void trees_podzol(const StructCanvas *cv, const TreeCols *s, const Tree *t, int n)
{
    int i, dx, dz;

    for (i = 0; i < n; i++) {
        if (t[i].kind != TREE_SPRUCE)
            continue;
        for (dz = -PODZOL_REACH; dz <= PODZOL_REACH; dz++)
            for (dx = -PODZOL_REACH; dx <= PODZOL_REACH; dx++) {
                int x = t[i].x + dx, z = t[i].z + dz, h;

                if (dx * dx + dz * dz > 5 || !inside(cv, x, z) ||
                    ((dx != 0 || dz != 0) && noise_hash(t[i].salt ^ 0x90D2Au, dx, dz) % 4u == 0))
                    continue;
                h = tree_col(s, x, z).height;
                if (structure_canvas_get(cv, x, h, z) == BLOCK_GRASS)
                    structure_canvas_set(cv, x, h, z, BLOCK_PODZOL);
            }
    }
}
