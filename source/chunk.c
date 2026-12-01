#include <string.h>

#include "block.h"
#include "chunk.h"
#include "chunk_state.h"

static int inside(int x, int y, int z)
{
    return x >= 0 && x < CHUNK_SIZE && y >= 0 && y < WORLD_HEIGHT && z >= 0 && z < CHUNK_SIZE;
}

void chunk_clear(Chunk *c)
{
    memset(c->blocks, BLOCK_AIR, sizeof c->blocks);
    memset(c->biome, 0, sizeof c->biome);
    chunk_state_clear(c);
}

int chunk_get(const Chunk *c, int x, int y, int z)
{
    return inside(x, y, z) ? c->blocks[y][z][x] : BLOCK_AIR;
}

void chunk_set(Chunk *c, int x, int y, int z, int block)
{
    if (!inside(x, y, z) || block < 0 || block >= BLOCK_COUNT)
        return;
    if (c->state_n != 0 && c->blocks[y][z][x] != block) /* shp-: its state goes with it */
        chunk_state_set(c, x, y, z, 0);
    c->blocks[y][z][x] = (uint8_t)block;
}
