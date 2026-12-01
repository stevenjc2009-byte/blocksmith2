#ifndef CHUNK_H
#define CHUNK_H

#include <stdint.h>

#include "world_coords.h"

/* One chunk: a column of CHUNK_SIZE x WORLD_HEIGHT x CHUNK_SIZE blocks
 * (16 x 128 x 16, 32 KB), and the biome of each of its columns (256 bytes
 * more; row 4-02). Positions inside it are local: x and z 0..15, y 0..127.
 * Pure C, so the PC tests can run it.
 *
 * The biomes are not saved with the blocks: terrain_fill_chunk() and
 * terrain_fill_biomes() (terrain.h) fill them, from the world's seed. Only
 * the mesh's grass tint reads them. */

/* shp-: how many cells of a chunk may hold a state (chunk_state.h). */
#define CHUNK_STATE_MAX 256

typedef struct {
    uint8_t blocks[WORLD_HEIGHT][CHUNK_SIZE][CHUNK_SIZE]; /* [y][z][x], BLOCK_* */
    uint8_t biome[CHUNK_SIZE][CHUNK_SIZE];                /* [z][x], BIOME_* (biome.h) */
    /* shp-: the shaped blocks' states (shape.h), only those not 0: cell
     * (y * CHUNK_SIZE + z) * CHUNK_SIZE + x at state_at[i], its state at
     * state_val[i], state_at rising, state_n of them (chunk_state.h). */
    uint16_t state_n;
    uint16_t state_at[CHUNK_STATE_MAX];
    uint8_t state_val[CHUNK_STATE_MAX];
} Chunk;

/* Every block air, every biome 0 (BIOME_PLAINS), no state. */
void chunk_clear(Chunk *c);

/* The block at a local position; BLOCK_AIR outside the chunk. */
int chunk_get(const Chunk *c, int x, int y, int z);

/* Set the block at a local position. Positions outside the chunk and values
 * that are not a BLOCK_* are ignored. A cell whose block changes loses its
 * state (chunk_state.h). */
void chunk_set(Chunk *c, int x, int y, int z, int block);

#endif
