#include "netmobs.h"

#include "block.h"
#include "pet.h"
#include "trade.h"
#include "vill.h"

/* mp-: netmobs.h. */

bool netmobs_pet_use(NetClient *nc, const Creatures *cs, int held, int animal)
{
    const Creature *c;

    if (animal < 0 || animal >= CREATURE_MAX)
        return false;
    c = &cs->c[animal];
    if (!c->live || !pet_kind(c->kind))
        return false;
    if (pet_tamed(c) ? held != BLOCK_AIR || c->owner != NETMOBS_ME : held != pet_tame_item(c->kind))
        return false; /* nothing it would do */
    netclient_use(nc, animal, held);
    return true;
}

void netmobs_spend(Hotbar *hb, Bag *bag, int id)
{
    int s;

    if (hb->block[hb->chosen] == id && hb->count[hb->chosen] > 0) {
        hotbar_take(hb);
        return;
    }
    for (s = 0; s < HOTBAR_SLOTS + BAG_SLOTS; s++) {
        int *block = s < HOTBAR_SLOTS ? &hb->block[s] : &bag->block[s - HOTBAR_SLOTS];
        int *count = s < HOTBAR_SLOTS ? &hb->count[s] : &bag->count[s - HOTBAR_SLOTS];

        if (*block == id && *count > 0) {
            if (--*count == 0)
                *block = BLOCK_AIR;
            return;
        }
    }
}

void netmobs_frame(const Creatures *cs, TradeUi *t, float px, float pz)
{
    if (t->open && !vill_can_trade(cs, t->villager, px, pz))
        trade_ui_close(t);
}

bool netmobs_event(const NetEvent *ev, Hotbar *hb, Bag *bag, TradeUi *t, bool survival, bool *tamed)
{
    const TradeOffer *o;
    int n;

    if (ev->type == NETC_EV_PET) {
        if (ev->mob.result != PET_USE_FAILED && ev->mob.result != PET_USE_TAMED)
            return false; /* sat, stood or nothing: its bits say */
        if (survival)
            netmobs_spend(hb, bag, ev->mob.held);
        *tamed = ev->mob.result == PET_USE_TAMED;
        return true;
    }
    if (ev->type != NETC_EV_TRADED)
        return false;
    o = trade_offers(ev->mob.job, &n);
    if (ev->mob.result == TRADE_DONE && ev->mob.offer < n)
        trade_make(hb, bag, !survival, &o[ev->mob.offer]); /* as the server made it */
    if (t->open && t->villager == ev->mob.creature)
        t->last = ev->mob.result;
    return false;
}
