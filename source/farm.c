#include "farm.h"

#include "block.h"
#include "chunk.h"
#include "item.h"
#include "tool.h"

/* A hash of the world's seed and a place, its bits well mixed. */
static uint32_t mix(uint32_t seed, int x, int y, int z)
{
    uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
                 (uint32_t)z * 0x27D4EB2Fu ^ 0x5EED5u;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

int farm_seeds(uint32_t seed, int x, int y, int z, int block)
{
    if (block == BLOCK_SHORT_GRASS)
        return mix(seed, x, y, z) % FARM_GRASS_SEEDS == 0;
    if (block == BLOCK_WHEAT_RIPE)
        return 1 + (int)(mix(seed, x, y, z) % FARM_RIPE_SEEDS_MAX);
    return 0;
}

int farm_use(World *w, int held, int x, int y, int z)
{
    int b;

    if (y < 0 || y + 1 >= WORLD_HEIGHT || world_get(w, x, y + 1, z) != BLOCK_AIR)
        return FARM_NONE;
    b = world_get(w, x, y, z);
    if (tool_kind(held) == TOOL_HOE && (b == BLOCK_GRASS || b == BLOCK_SNOWY_GRASS || b == BLOCK_DIRT)) {
        world_set(w, x, y, z, BLOCK_FARMLAND);
        return FARM_TILLED;
    }
    if (held == ITEM_SEEDS && b == BLOCK_FARMLAND) {
        world_set(w, x, y + 1, z, BLOCK_WHEAT);
        return FARM_PLANTED;
    }
    return FARM_NONE;
}
