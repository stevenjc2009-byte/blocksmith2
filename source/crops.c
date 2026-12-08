#include "crops.h"

#include "blocktex.h"
#include "dim_crop.h"
#include "sapling.h"

/* PLAY-7: carrots, potatoes and bone meal (crops.h). */

/* A hash of the world's seed and a place, its bits well mixed (as farm.c's). */
static uint32_t mix(uint32_t seed, int x, int y, int z)
{
    uint32_t h = seed * 0x2C1B3C6Du ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
                 (uint32_t)z * 0x27D4EB2Fu ^ 0xCA77u;

    h ^= h >> 15;
    h *= 0x297A2D39u;
    h ^= h >> 12;
    h *= 0x9E3779B1u;
    h ^= h >> 16;
    return h;
}

int crop_ripe_of(int block)
{
    if (block >= BLOCK_WHEAT && block <= BLOCK_WHEAT_RIPE)
        return BLOCK_WHEAT_RIPE;
    if (block >= BLOCK_CARROTS && block <= BLOCK_CARROTS_RIPE)
        return BLOCK_CARROTS_RIPE;
    if (block >= BLOCK_POTATOES && block <= BLOCK_POTATOES_RIPE)
        return BLOCK_POTATOES_RIPE;
    return BLOCK_AIR;
}

int crop_planted_by(int held)
{
    switch (held) {
    case ITEM_SEEDS: return BLOCK_WHEAT;
    case ITEM_CARROT: return BLOCK_CARROTS;
    case ITEM_POTATO: return BLOCK_POTATOES;
    default: return BLOCK_AIR;
    }
}

int crop_item_of(int block)
{
    switch (crop_ripe_of(block)) {
    case BLOCK_WHEAT_RIPE: return block == BLOCK_WHEAT_RIPE ? ITEM_WHEAT : ITEM_SEEDS;
    case BLOCK_CARROTS_RIPE: return ITEM_CARROT;
    case BLOCK_POTATOES_RIPE: return ITEM_POTATO;
    default: return BLOCK_AIR;
    }
}

int crop_drop_count(uint32_t seed, int x, int y, int z, int block)
{
    if (block != BLOCK_CARROTS_RIPE && block != BLOCK_POTATOES_RIPE)
        return 1;
    return CROP_ROOTS_MIN + (int)(mix(seed, x, y, z) % (CROP_ROOTS_MAX - CROP_ROOTS_MIN + 1));
}

bool crop_bone_meal(World *w, int x, int y, int z, uint32_t salt)
{
    int b = world_get(w, x, y, z);

    if (crop_grows(b)) {
        dim_crop_set(w, x, y, z, crop_ripe_of(b)); /* DIM-17: a shifted crop keeps its mark */
        return true;
    }
    if (b >= BLOCK_OAK_SAPLING && b <= BLOCK_ACACIA_SAPLING)
        return sapling_grow(w, x, y, z, salt);
    return false;
}

bool crop_use_bone_meal(World *w, Hotbar *hb, const GameRules *r, int x, int y, int z)
{
    if (hotbar_block(hb) != ITEM_BONE_MEAL || !crop_bone_meal(w, x, y, z, mix(w->seed, x, y, z)))
        return false;
    if (r->mode == GAMEMODE_SURVIVAL)
        hotbar_take(hb);
    return true;
}

int crop_item_tile(int id)
{
    switch (id) {
    case ITEM_CARROT: return TILE_CARROT;
    case ITEM_POTATO: return TILE_POTATO;
    case ITEM_BAKED_POTATO: return TILE_BAKED_POTATO;
    case ITEM_BONE_MEAL: return TILE_BONE_MEAL;
    default: return dim_crop_tile(id); /* DIM-17; -1 for the rest */
    }
}

int crop_item_food(int id)
{
    switch (id) {
    case ITEM_CARROT: return ITEM_CARROT_FOOD;
    case ITEM_POTATO: return ITEM_POTATO_FOOD;
    case ITEM_BAKED_POTATO: return ITEM_BAKED_POTATO_FOOD;
    default: return dim_crop_food(id); /* DIM-17; 0 for the rest */
    }
}

int crop_cook(int id)
{
    return id == ITEM_POTATO ? ITEM_BAKED_POTATO : BLOCK_AIR;
}
