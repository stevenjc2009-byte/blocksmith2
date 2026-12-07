#include "item_bottle.h"

#include "block.h"
#include "item.h"

/* ITM-20: the glass bottle (item_bottle.h). */

bool bottle_aim(const World *w, float ox, float oy, float oz, float dx, float dy, float dz,
                RayHit *hit)
{
    return raycast_fluid(w, ox, oy, oz, dx, dy, dz, RAY_REACH, RAY_SOURCES, hit);
}

/* Is the water bottle in any hotbar slot? */
static bool held_water(const Hotbar *hb)
{
    int s;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb->block[s] == ITEM_WATER_BOTTLE && hb->count[s] > 0)
            return true;
    return false;
}

bool bottle_fill(const World *w, const RayHit *hit, Hotbar *hb, Bag *bag, Dropped *d,
                 const GameRules *r, const Player *p)
{
    int at = hb->chosen, s;

    if (hotbar_block(hb) != ITEM_GLASS_BOTTLE || world_get(w, hit->x, hit->y, hit->z) != BLOCK_WATER)
        return false;
    if (r->mode == GAMEMODE_CREATIVE) { /* the empty one stays; one water to hand */
        for (s = 0; s < HOTBAR_SLOTS && !held_water(hb); s++)
            if (hb->block[s] == BLOCK_AIR || hb->count[s] <= 0) {
                hb->block[s] = ITEM_WATER_BOTTLE;
                hb->count[s] = 1;
            }
    } else if (hb->count[at] <= 1) { /* the last one fills where it is */
        hb->block[at] = ITEM_WATER_BOTTLE;
        hb->count[at] = 1;
    } else {
        hb->count[at]--;
        if (item_give_n(hb, bag, ITEM_WATER_BOTTLE, 1) == 0)
            dropped_pop(d, p->x, p->y, p->z, ITEM_WATER_BOTTLE, 1);
    }
    return true;
}
