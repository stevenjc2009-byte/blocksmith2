#include "biome.h"
#include "block.h"
#include "cane.h"
#include "terrain_noise.h"
#include "trees_internal.h"

/* itm- group: sugar cane on the ground beside water (cane.h), as
 * Minecraft's: on grass, dirt or sand at the water's level with open water
 * (not ice) beside it on one of its four sides, 1 to CANE_MAX high, one
 * such column in CANE_GEN_ODDS. A dice roll per column, from the seed and
 * the column alone. */

#define CANE_GEN_ODDS 6

static bool wet(const TreeCols *s, int x, int z)
{
    TerrainColumn n = tree_col(s, x, z);

    return n.height < TERRAIN_SEA && !biome_frozen((Biome)n.biome);
}

void trees_cane(const StructCanvas *cv, const TreeCols *s)
{
    int x, z, y, high;

    for (z = cv->z0; z < cv->z0 + cv->d; z++)
        for (x = cv->x0; x < cv->x0 + cv->w; x++) {
            uint32_t roll = noise_hash(s->seed ^ 0xCA4Eu, x, z);
            int g;

            if (roll % CANE_GEN_ODDS != 0 || tree_col(s, x, z).height != TERRAIN_SEA)
                continue;
            g = structure_canvas_get(cv, x, TERRAIN_SEA, z);
            if ((g != BLOCK_GRASS && g != BLOCK_DIRT && g != BLOCK_SAND) ||
                !(wet(s, x + 1, z) || wet(s, x - 1, z) || wet(s, x, z + 1) || wet(s, x, z - 1)) ||
                trees_blocked(s->seed, x, z, 1))
                continue;
            high = 1 + (int)(roll / CANE_GEN_ODDS % CANE_MAX);
            for (y = TERRAIN_SEA + 1; y <= TERRAIN_SEA + high; y++)
                if (structure_canvas_get(cv, x, y, z) != BLOCK_AIR)
                    break;
            if (y > TERRAIN_SEA + high)
                for (y = TERRAIN_SEA + 1; y <= TERRAIN_SEA + high; y++)
                    structure_canvas_set(cv, x, y, z, BLOCK_SUGAR_CANE);
        }
}
