#include "biome.h"
#include "block.h"
#include "terrain_noise.h"
#include "trees_internal.h"

/* v0.4.0 (BLK-25, BLK-21): mud on the banks of rivers, and lily pads on the
 * water of swamp rivers. A dice roll per column, from the seed and the
 * column alone, like trees_cane.c. */

#define MUD_ODDS 2 /* a river-bank column at the water's level in this many is mud */
#define PAD_ODDS 6 /* a swamp-river column in this many has a lily pad */

static bool wet(const TreeCols *s, int x, int z)
{
    TerrainColumn n = tree_col(s, x, z);

    return n.height < TERRAIN_SEA && !biome_frozen((Biome)n.biome);
}

void trees_wet(const StructCanvas *cv, const TreeCols *s)
{
    int x, z;

    for (z = cv->z0; z < cv->z0 + cv->d; z++)
        for (x = cv->x0; x < cv->x0 + cv->w; x++) {
            TerrainColumn c = tree_col(s, x, z);
            uint32_t roll = noise_hash(s->seed ^ 0x3D0Du, x, z);

            if (c.height == TERRAIN_SEA && c.kind == TERRAIN_RIVER && c.surface == BLOCK_SAND &&
                roll % MUD_ODDS == 0 && structure_canvas_get(cv, x, TERRAIN_SEA, z) == BLOCK_SAND &&
                structure_canvas_get(cv, x, TERRAIN_SEA + 1, z) == BLOCK_AIR &&
                (wet(s, x + 1, z) || wet(s, x - 1, z) || wet(s, x, z + 1) || wet(s, x, z - 1)) &&
                !trees_blocked(s->seed, x, z, 1))
                structure_canvas_set(cv, x, TERRAIN_SEA, z, BLOCK_MUD);
            else if (c.height < TERRAIN_SEA && c.biome == BIOME_SWAMP && roll / 7u % PAD_ODDS == 0 &&
                     structure_canvas_get(cv, x, TERRAIN_SEA, z) == BLOCK_WATER &&
                     structure_canvas_get(cv, x, TERRAIN_SEA + 1, z) == BLOCK_AIR && !trees_blocked(s->seed, x, z, 1))
                structure_canvas_set(cv, x, TERRAIN_SEA + 1, z, BLOCK_LILY_PAD);
        }
}
