#include "shears.h"

#include "block.h"
#include "breed.h"
#include "item.h"

/* ITM-1: shears (shears.h). */

int shears_drop(int block, int tool)
{
    if (tool != ITEM_SHEARS)
        return BLOCK_AIR;
    switch (block) {
    case BLOCK_OAK_LEAVES:
    case BLOCK_BIRCH_LEAVES:
    case BLOCK_SPRUCE_LEAVES:
    case BLOCK_DARK_OAK_LEAVES:
    case BLOCK_JUNGLE_LEAVES:
    case BLOCK_ACACIA_LEAVES:
    case BLOCK_SHORT_GRASS:
    case BLOCK_FERN:
    case BLOCK_TALL_GRASS:
    case BLOCK_LARGE_FERN:
    case BLOCK_VINE:
        return block;
    default:
        return BLOCK_AIR;
    }
}

int shears_clip(Dropped *d, Creature *c, int tool, uint32_t roll)
{
    int wool, n;

    if (tool != ITEM_SHEARS || !c->live || c->kind != CREATURE_SHEEP || breed_baby(c) ||
        (wool = breed_wool(c)) == BLOCK_AIR)
        return 0;
    n = 1 + (int)(roll % SHEARS_WOOL_MAX);
    dropped_pop(d, c->x, c->y + creature_height(c->kind) * 0.5f, c->z, wool, n);
    c->farm.shorn = true;
    return n;
}
