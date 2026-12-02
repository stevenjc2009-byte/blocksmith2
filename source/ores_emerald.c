#include "ores.h"

#include "block.h"

/* vil- group: emerald ore (ores.h): a few single blocks or pairs inside the
 * stone of mountains, never in any other chunk. A chunk is mountain when it
 * has stone at ORE_EMERALD_PEAK or higher (the hills stop below it); a vein
 * block goes only in stone, between ORE_EMERALD_MIN and ORE_EMERALD_MAX, with
 * at least ORE_EMERALD_BURY blocks of ground over it, so it is never at the
 * surface. Its own random numbers, so the other ores come out as they did. */

static uint32_t next(uint32_t *r)
{
    uint32_t x = *r;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *r = x;
}

static bool mountain(const Chunk *c)
{
    int x, z;

    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            if (c->blocks[ORE_EMERALD_PEAK][z][x] == BLOCK_STONE)
                return true;
    return false;
}

/* Is the cell under at least ORE_EMERALD_BURY blocks of ground (not air, not water)? */
static bool buried(const Chunk *c, int x, int y, int z)
{
    int k;

    for (k = 1; k <= ORE_EMERALD_BURY; k++) {
        int b = y + k < WORLD_HEIGHT ? c->blocks[y + k][z][x] : BLOCK_AIR;

        if (b == BLOCK_AIR || block_is_water(b))
            return false;
    }
    return true;
}

void ores_emerald_apply(Chunk *c, uint32_t seed, int cx, int cz)
{
    uint32_t r = seed * 0x9E3779B1u ^ (uint32_t)cx * 0x85EBCA77u ^ (uint32_t)cz * 0xC2B2AE3Du ^ 0x454D4552u;
    int t, s;

    if (!mountain(c))
        return;
    r = r ? r : 1;
    next(&r);
    for (t = 0; t < ORE_EMERALD_TRIES; t++) {
        int x = (int)(next(&r) % CHUNK_SIZE), z = (int)(next(&r) % CHUNK_SIZE);
        int y = ORE_EMERALD_MIN + (int)(next(&r) % (ORE_EMERALD_MAX - ORE_EMERALD_MIN + 1));
        int size = 1 + (int)(next(&r) % 2);

        for (s = 0; s < size; s++) {
            if (c->blocks[y][z][x] == BLOCK_STONE && buried(c, x, y, z))
                c->blocks[y][z][x] = BLOCK_EMERALD_ORE;
            switch (next(&r) % 4) { /* one step along one way, kept in the band and the chunk */
            case 0: x = x < CHUNK_SIZE - 1 ? x + 1 : x; break;
            case 1: x = x > 0 ? x - 1 : x; break;
            case 2: z = z < CHUNK_SIZE - 1 ? z + 1 : z; break;
            default: z = z > 0 ? z - 1 : z; break;
            }
        }
    }
}
