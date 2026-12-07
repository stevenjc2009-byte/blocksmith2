#include "item_milk.h"

#include "item.h"

/* ITM-6: milk (item_milk.h). */

/* Is the milk bucket in any hotbar slot? */
static bool held_milk(const Hotbar *hb)
{
    int s;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (hb->block[s] == ITEM_MILK_BUCKET && hb->count[s] > 0)
            return true;
    return false;
}

bool milk_use(const Creature *c, Hotbar *hb, Bag *bag, Dropped *d, const GameRules *r,
              const Player *p)
{
    int at = hb->chosen, s;

    if (c == NULL || !c->live || c->kind != CREATURE_COW || hotbar_block(hb) != ITEM_BUCKET)
        return false;
    if (r->mode == GAMEMODE_CREATIVE) { /* the empty one stays; one milk to hand */
        for (s = 0; s < HOTBAR_SLOTS && !held_milk(hb); s++)
            if (hb->block[s] == BLOCK_AIR || hb->count[s] <= 0) {
                hb->block[s] = ITEM_MILK_BUCKET;
                hb->count[s] = 1;
            }
    } else if (hb->count[at] <= 1) { /* the last one fills where it is */
        hb->block[at] = ITEM_MILK_BUCKET;
        hb->count[at] = 1;
    } else {
        hb->count[at]--;
        if (item_give_n(hb, bag, ITEM_MILK_BUCKET, 1) == 0)
            dropped_pop(d, p->x, p->y, p->z, ITEM_MILK_BUCKET, 1);
    }
    return true;
}
