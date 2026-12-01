#include "block.h"
#include "terrain_noise.h"
#include "trees_internal.h"

/* dye- group: cocoa pods on jungle trees, as Minecraft's: one jungle tree
 * (TREE_JUNGLE, not the giant nor the bush) in COCOA_TREE_ODDS carries
 * them, and then each side of its three lowest logs has a pod one time in
 * COCOA_SIDE_ODDS, facing out of that side. A pod goes only into air, and
 * only into a cell of the trunk's own chunk, so every chunk that holds the
 * pod also holds its log and chunks made in any order agree. No two trees
 * are close enough (TREES_MIN_DIST) to want the same cell. Dice rolls from
 * the tree's salt alone. */

#define COCOA_TREE_ODDS 5
#define COCOA_SIDE_ODDS 4
#define COCOA_LOGS 3

static bool same_chunk(int a, int b)
{
    return structure_floor_div(a, CHUNK_SIZE) == structure_floor_div(b, CHUNK_SIZE);
}

static bool inside(const StructCanvas *cv, int x, int z)
{
    return x >= cv->x0 && x < cv->x0 + cv->w && z >= cv->z0 && z < cv->z0 + cv->d;
}

void trees_cocoa(const StructCanvas *cv, const Tree *t, int n)
{
    int i, y, k;

    for (i = 0; i < n; i++) {
        if (t[i].kind != TREE_JUNGLE || noise_hash(t[i].salt ^ 0xC0C0Au, 0, 0) % COCOA_TREE_ODDS != 0)
            continue;
        for (y = t[i].y + 1; y <= t[i].y + COCOA_LOGS; y++)
            for (k = 0; k < 4; k++) {
                int b = BLOCK_COCOA + k, f = block_cocoa_face(b);
                int x = t[i].x + block_face_dx(f), z = t[i].z + block_face_dz(f);

                if (noise_hash(t[i].salt ^ 0xC0C0Bu, y - t[i].y, k) % COCOA_SIDE_ODDS != 0 ||
                    !same_chunk(x, t[i].x) || !same_chunk(z, t[i].z) || !inside(cv, x, z) ||
                    structure_canvas_get(cv, t[i].x, y, t[i].z) != BLOCK_JUNGLE_LOG ||
                    structure_canvas_get(cv, x, y, z) != BLOCK_AIR)
                    continue;
                structure_canvas_set(cv, x, y, z, b);
            }
    }
}
