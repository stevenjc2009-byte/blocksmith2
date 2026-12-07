#include "worldgen.h"

#include "caves.h"
#include "dungeon.h"
#include "gen_more.h"
#include "ores.h"
#include "snow.h"
#include "structure.h"
#include "terrain.h"
#include "terrain_grid.h"
#include "trees.h"

void world_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz)
{
    TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE];
    TerrainGrid g; /* fxp- group: the slow inputs, shared by the steps (terrain_grid.h) */

    terrain_grid_init(&g, seed, cx, cz);
    terrain_fill_chunk_grid(c, &g, col);
    trees_apply_grid(c, &g, col); /* before the structures: they win, and trees keep clear of them */
    structure_apply(c, seed, cx, cz);
    ores_apply(c, seed, cx, cz); /* world_gen_underground(), the grid's way */
    caves_apply_grid(c, &g, col); /* last: a cave never leaves a tree or a building hanging */
    gen_more_apply(c, seed, cx, cz, col); /* v0.4.0: after the caves, which it looks at */
    dungeon_apply(c, seed, cx, cz, col); /* WORLD-2: after the caves, which open its walls */
    mineshaft_apply(c, seed, cx, cz, col);
    snow_layers_apply(c, col); /* WORLD-3: last, on snowy grass left open to the sky */
}

void world_gen_underground(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    ores_apply(c, seed, cx, cz);
    caves_apply(c, seed, cx, cz, col); /* last: a cave never leaves a tree or a building hanging */
    gen_more_apply(c, seed, cx, cz, col); /* v0.4.0: after the caves, which it looks at */
    dungeon_apply(c, seed, cx, cz, col); /* WORLD-2 */
    mineshaft_apply(c, seed, cx, cz, col);
    snow_layers_apply(c, col); /* WORLD-3 */
}
