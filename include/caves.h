#ifndef CAVES_H
#define CAVES_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"
#include "terrain.h"
#include "terrain_grid.h"

/* cav- group: caves, carved out of a new chunk's ground (worldgen.h) last
 * of all, after its trees, structures and ore. Winding tunnels
 * ("spaghetti": where two smooth 3D noises are both near zero) run all
 * through the ground and now and then break out on dry land as a cave
 * mouth; wide caverns ("cheese": where a third, coarser noise is high) open
 * between CAVE_CHEESE_LO and CAVE_CHEESE_HI. Every noise comes from the
 * seed and the world position alone, so a chunk carves the same whatever
 * order chunks are made in, and a cave runs on across a chunk's edge.
 *
 * Only the ground's own blocks are carved, as the terrain laid them (or ore
 * in its stone): never a log, a building, a path or water, nor a cell
 * under one. Carved cells at or under CAVE_LAVA_Y fill with still lava.
 * Layer 0 is never carved (the world's
 * floor stays solid), nor anything within CAVE_SPAWN_CLEAR of the spawn
 * column, nor any column under a sea or river or beside one: no cave lies
 * under water or opens into it. Pure C, no 3DS calls. */

#define CAVE_LAVA_Y 10       /* carved cells at or under this become lava */
#define CAVE_SPAWN_CLEAR 8   /* blocks either way of the spawn column left whole */
#define CAVE_CHEESE_LO 6     /* the caverns' range of heights */
#define CAVE_CHEESE_HI 44

/* Carve chunk (cx, cz), whose ground terrain_chunk_columns() gave as col. */
void caves_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

/* fxp- group: the same for the chunk of grid g (terrain_grid.h), which
 * already holds most of what the look past its sides needs: quicker. */
void caves_apply_grid(Chunk *c, TerrainGrid *g, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

/* itm- group: a few cobwebs in the chunk's caves (caves_webs.c), each in
 * a cave's air under its roof and against its wall, a rare column in
 * CAVE_WEB_ODDS having one; both caves_apply() and caves_apply_grid() end
 * with it. From the seed and the chunk alone, like the caves. */
#define CAVE_WEB_ODDS 48
void caves_webs(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

#endif
