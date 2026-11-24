#include "item.h"

#include "block.h"
#include "blocktex.h"

bool item_is(int id)
{
    return id >= ITEM_FIRST && id < ITEM_END;
}

bool item_slot_ok(int id)
{
    return (id >= BLOCK_AIR && id < BLOCK_COUNT) || item_is(id);
}

int item_food(int id)
{
    return id == ITEM_APPLE ? ITEM_APPLE_FOOD : 0;
}

int item_tile(int id)
{
    return id == ITEM_APPLE ? TILE_APPLE : -1;
}

bool item_apple_drops(uint32_t seed, int x, int y, int z, int block)
{
    uint32_t h;

    if (block != BLOCK_OAK_LEAVES && block != BLOCK_DARK_OAK_LEAVES)
        return false;
    h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
        (uint32_t)z * 0x27D4EB2Fu;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h % ITEM_APPLE_CHANCE == 0;
}

bool item_give(Hotbar *hb, Bag *bag, int id)
{
    int s;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb->block[s] == BLOCK_AIR) {
            hb->block[s] = id;
            return true;
        }
    for (s = 0; s < BAG_SLOTS; s++)
        if (bag->block[s] == BLOCK_AIR) {
            bag->block[s] = id;
            return true;
        }
    return false;
}

void item_lose_all(Hotbar *hb, Bag *bag)
{
    int s;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        hb->block[s] = BLOCK_AIR;
    bag_init(bag); /* empty, shut, nothing held */
}
