#include "caves.h"

#include "block.h"
#include "terrain_noise.h"

/* itm- group: cobwebs in the caves (caves.h): in a rare column, the
 * highest cave cell under the ground that has a roof over it and a wall
 * beside it (in this chunk: the chunk next door may not be made yet) gets
 * one, as Minecraft's hang in the corners of its caves. */

static bool wall(const Chunk *c, int x, int y, int z)
{
    return x >= 0 && x < CHUNK_SIZE && z >= 0 && z < CHUNK_SIZE && block_opaque(c->blocks[y][z][x]);
}

void caves_webs(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    int x, z, y;

    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            if (noise_hash(seed ^ 0xC0B3EBu, cx * CHUNK_SIZE + x, cz * CHUNK_SIZE + z) % CAVE_WEB_ODDS != 0)
                continue;
            for (y = col[z][x].height - 1; y > CAVE_LAVA_Y; y--)
                if (c->blocks[y][z][x] == BLOCK_AIR && block_opaque(c->blocks[y + 1][z][x]) &&
                    (wall(c, x + 1, y, z) || wall(c, x - 1, y, z) || wall(c, x, y, z + 1) || wall(c, x, y, z - 1))) {
                    c->blocks[y][z][x] = BLOCK_COBWEB;
                    break;
                }
        }
}
