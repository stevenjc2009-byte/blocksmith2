#ifndef GEN_MORE_H
#define GEN_MORE_H

#include <stdint.h>

#include "chunk.h"
#include "terrain.h"

/* v0.4.0 (BLK-6, BLK-14, BLK-24): what lives underground, put in a new
 * chunk after its caves (worldgen.h), from the seed and the world position
 * alone, so a chunk gets the same whatever order chunks are made in:
 *  - patches of the three cave rocks (BLOCK_RED_ROCK, BLOCK_PALE_ROCK,
 *    BLOCK_DARK_ROCK) in the stone, each a ball a few blocks across;
 *  - moss on the stone that a cave (or water) touches, in clumps;
 *  - the odd glow crystal in a cave's roof (BLOCK_GLOW_CRYSTAL).
 * Only plain stone is ever replaced, and only in this chunk. col is the
 * chunk's columns (terrain_chunk_columns()). Pure C, no 3DS calls. */

#define GEN_ROCK_BOX 8       /* the patches' grid: one candidate a box this big on each side */
#define GEN_ROCK_ODDS 5      /* ... and one box in this many has one */
#define GEN_MOSS_ODDS 5      /* one 4-block box in this many is mossy */
#define GEN_CRYSTAL_ODDS 96  /* one cave roof cell in this many is a crystal */
#define GEN_CRYSTAL_MAX_Y 44 /* ... below this height */
#define GEN_DEEP 5           /* moss and crystals lie at least this far under the ground */

void gen_more_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

#endif
