#include "melon.h"

#include "block.h"
#include "item.h"

int melon_stem_for(int item)
{
    if (item == ITEM_PUMPKIN_SEEDS)
        return BLOCK_PUMPKIN_STEM;
    return item == ITEM_MELON_SEEDS ? BLOCK_MELON_STEM : BLOCK_AIR;
}

int melon_fruit_of(int stem)
{
    return block_stem_is_melon(stem) ? BLOCK_MELON : BLOCK_PUMPKIN;
}

int melon_seeds_of(int stem)
{
    return block_stem_is_melon(stem) ? ITEM_MELON_SEEDS : ITEM_PUMPKIN_SEEDS;
}

static uint32_t mix(uint32_t seed, int x, int y, int z)
{
    uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
                 (uint32_t)z * 0x27D4EB2Fu ^ 0x3E10Au;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

int melon_slices(uint32_t seed, int x, int y, int z)
{
    return MELON_SLICES_MIN + (int)(mix(seed, x, y, z) % (MELON_SLICES_MAX - MELON_SLICES_MIN + 1));
}

int melon_seed_count(uint32_t seed, int x, int y, int z)
{
    return 1 + (int)(mix(seed ^ 0x5EEDu, x, y, z) % MELON_SEEDS_MAX);
}

static const int k_side[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

bool melon_grow(World *w, int x, int y, int z, uint32_t r, int at[3])
{
    int stem = world_get(w, x, y, z), fruit, k, free_n = 0, pick;
    int fx[4], fz[4];

    if (!block_is_stem(stem))
        return false;
    if (block_stem_stage(stem) < STEM_STAGES - 1) {
        world_set(w, x, y, z, stem + 1);
        at[0] = x;
        at[1] = y;
        at[2] = z;
        return true;
    }
    fruit = melon_fruit_of(stem);
    for (k = 0; k < 4; k++)
        if (world_get(w, x + k_side[k][0], y, z + k_side[k][1]) == fruit)
            return false; /* one of its kind beside it already */
    for (k = 0; k < 4; k++) {
        int nx = x + k_side[k][0], nz = z + k_side[k][1], g = world_get(w, nx, y - 1, nz);

        if (world_get(w, nx, y, nz) == BLOCK_AIR &&
            (g == BLOCK_GRASS || g == BLOCK_DIRT || g == BLOCK_FARMLAND)) {
            fx[free_n] = nx;
            fz[free_n++] = nz;
        }
    }
    if (free_n == 0)
        return false;
    pick = (int)(r % (uint32_t)free_n);
    world_set(w, fx[pick], y, fz[pick], fruit);
    at[0] = fx[pick];
    at[1] = y;
    at[2] = fz[pick];
    return true;
}
