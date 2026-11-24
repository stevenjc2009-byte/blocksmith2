#include "use.h"

#include "block.h"
#include "item.h"

bool use_broke(Hotbar *hb, Bag *bag, const GameRules *r, uint32_t seed, int x, int y, int z,
               int block)
{
    return r->mode == GAMEMODE_SURVIVAL && item_apple_drops(seed, x, y, z, block) &&
           item_give(hb, bag, ITEM_APPLE);
}

bool use_food(Hotbar *hb, Survival *s, const GameRules *r)
{
    int food = item_food(hotbar_block(hb));

    if (food <= 0)
        return false;
    if (r->mode == GAMEMODE_SURVIVAL && survival_eat(s, food))
        hb->block[hb->chosen] = BLOCK_AIR;
    return true;
}

void use_respawn(Hotbar *hb, Bag *bag, Survival *s, const GameRules *r, float y)
{
    if (r->death == DEATH_NORMAL)
        item_lose_all(hb, bag);
    survival_respawn(s, y);
}
