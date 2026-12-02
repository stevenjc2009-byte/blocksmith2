#include "biome.h"
#include "block.h"
#include "terrain_noise.h"
#include "trees_internal.h"

/* mel- group: a patch of pumpkins in the plains, forests and savanna, of
 * melons in the jungle (melon.h), so both are found as well as grown. A
 * hash of the seed and a MELON_CELL x MELON_CELL cell says whether the cell
 * holds a patch (one cell in MELON_ODDS) and where its centre is; each
 * fruit stands on grass with air over it, every MELON_GAP-th column or so
 * within MELON_RADIUS of the centre. */

#define MELON_CELL 24
#define MELON_ODDS 3
#define MELON_RADIUS 3
#define MELON_GAP 3

static int fruit_for(int biome)
{
    switch (biome) {
    case BIOME_PLAINS:
    case BIOME_FOREST:
    case BIOME_BIRCH_FOREST:
    case BIOME_SAVANNA:
        return BLOCK_PUMPKIN;
    case BIOME_JUNGLE:
        return BLOCK_MELON;
    default:
        return BLOCK_AIR;
    }
}

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

void trees_melon(const StructCanvas *cv, const TreeCols *s)
{
    int cx, cz;

    for (cz = floor_div(cv->z0 - MELON_RADIUS, MELON_CELL); cz <= floor_div(cv->z0 + cv->d + MELON_RADIUS, MELON_CELL); cz++)
        for (cx = floor_div(cv->x0 - MELON_RADIUS, MELON_CELL); cx <= floor_div(cv->x0 + cv->w + MELON_RADIUS, MELON_CELL); cx++) {
            uint32_t h = noise_hash(s->seed ^ 0x3E10Eu, cx, cz);
            int px, pz, x, z, fruit;

            if (h % MELON_ODDS != 0)
                continue;
            px = cx * MELON_CELL + (int)(h / MELON_ODDS % MELON_CELL);
            pz = cz * MELON_CELL + (int)(h / (MELON_ODDS * MELON_CELL) % MELON_CELL);
            if (px < cv->x0 - MELON_RADIUS || px >= cv->x0 + cv->w + MELON_RADIUS ||
                pz < cv->z0 - MELON_RADIUS || pz >= cv->z0 + cv->d + MELON_RADIUS)
                continue; /* too far to reach the canvas (and past the columns the grid holds) */
            fruit = fruit_for(tree_col(s, px, pz).biome);
            if (fruit == BLOCK_AIR)
                continue;
            for (z = pz - MELON_RADIUS; z <= pz + MELON_RADIUS; z++)
                for (x = px - MELON_RADIUS; x <= px + MELON_RADIUS; x++) {
                    int y, over;

                    if (x < cv->x0 || x >= cv->x0 + cv->w || z < cv->z0 || z >= cv->z0 + cv->d ||
                        noise_hash(s->seed ^ 0x3E10Fu, x, z) % MELON_GAP != 0)
                        continue;
                    y = tree_col(s, x, z).height;
                    if (structure_canvas_get(cv, x, y, z) != BLOCK_GRASS || trees_blocked(s->seed, x, z, 1))
                        continue;
                    over = structure_canvas_get(cv, x, y + 1, z);
                    if (over == BLOCK_AIR || block_is_plant(over))
                        structure_canvas_set(cv, x, y + 1, z, fruit);
                }
        }
}
