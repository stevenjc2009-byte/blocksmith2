#include "dim_crop.h"

#include "block.h"
#include "blocktex.h"
#include "dim.h"
#include "item.h"
#include "shape_world.h"
#include "terrain_noise.h"

/* DIM-17: dimension-shifted crops (dim_crop.h). */

#define SALT 0xE5BE5EEDu

int dim_crop_of(int block, int state)
{
    if (block < BLOCK_WHEAT || block > BLOCK_WHEAT_RIPE || state <= DIM_HOME || state >= DIM_COUNT)
        return 0;
    return dim_info(state)->crop_seed != 0 ? state : 0;
}

int dim_crop_planted(int held)
{
    int d;

    for (d = 1; d < DIM_COUNT; d++)
        if (held != 0 && dim_info(d)->crop_seed == held)
            return d;
    return 0;
}

int dim_crop_seed_drop(uint32_t seed, int x, int y, int z, int block)
{
    int d;

    for (d = 1; d < DIM_COUNT; d++)
        if (block != BLOCK_AIR && dim_info(d)->crop_from == block)
            return noise_hash(seed ^ SALT ^ (uint32_t)y * 0x9E3779B1u, x, z) % DIM_CROP_SEED_ONE_IN == 0
                       ? dim_info(d)->crop_seed
                       : 0;
    return 0;
}

void dim_crop_set(World *w, int x, int y, int z, int block)
{
    int state = world_shape_state(w, x, y, z);

    if (dim_crop_of(world_get(w, x, y, z), state) > 0 && dim_crop_of(block, state) > 0)
        world_set_shape(w, x, y, z, block, state);
    else
        world_set(w, x, y, z, block);
}

int dim_crop_tile(int id)
{
    switch (id) {
    case ITEM_EMBER_SEEDS: return TILE_EMBER_SEEDS;
    case ITEM_EMBER_WHEAT: return TILE_EMBER_WHEAT;
    default: return -1;
    }
}

int dim_crop_food(int id)
{
    return id == ITEM_EMBER_WHEAT ? DIM_CROP_FOOD : 0;
}
