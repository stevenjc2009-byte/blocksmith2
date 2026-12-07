#ifndef WORLDGEN_H
#define WORLDGEN_H

#include <stdint.h>

#include "chunk.h"
#include "terrain.h"

/* Make a new chunk (cx, cz) from the seed: the ground (terrain.h), the
 * trees and plants on it (trees.h, row 4-03), the villages and ruins that
 * reach it (structure.h, roadmap row 4-05), then world_gen_underground(). What
 * world_load() calls for a chunk that was never saved. */
void world_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz);

/* cav- group: the last step of world_gen_chunk() (which does the same with
 * its grid of slow inputs, terrain_grid.h), on chunk (cx, cz) whose
 * ground terrain_chunk_columns() gave as col: the ore in its stone (ores.h),
 * then the caves (caves.h), the v0.4.0 extras, the snow layers (WORLD-3). The tests run it on a chunk made another way. */
void world_gen_underground(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

#endif
