#include <math.h>

#include "bed.h"
#include "creature.h"
#include "survive_vill.h"
#include "trade_ui.h"
#include "vill.h"

/* vil-: villagers and the trade panel in the game (survive_vill.h). */

bool survive_vill_use(const SurviveParts *sp, int animal)
{
    TradeUi *t = trade_ui_get();
    const Creature *c;

    if (t->open) { /* L again shuts it */
        trade_ui_close(t);
        return true;
    }
    if (animal < 0 || !vill_is(c = &survive_animals()->c[animal]))
        return false;
    if (sp->craft->open)
        craft_close(sp->craft, sp->hotbar, sp->bag);
    if (c->collar >= VILL_JOBS) /* no work block, no trades */
        return true;
    sp->bag->open = false;
    sp->bag->held = BAG_NONE;
    trade_ui_open(t, animal, c->collar);
    return true;
}

#ifdef BS2_TEST_VILL
/* Emulator checks only (make EXTRA_DEFS=-DBS2_TEST_VILL): once, a grower and
 * a forger 3 blocks north of the player, facing him, and the forger's
 * trade panel open. */
static void test_vills(const SurviveParts *sp)
{
    static bool done;
    Creatures *cs = survive_animals();
    int k, px = (int)floorf(sp->player->x), pz = (int)floorf(sp->player->z);

    if (done)
        return;
    for (k = 0; k < 2; k++) {
        Creature *c = vill_make(cs, sp->world, px + (k ? 1 : -1), pz - 3, k ? VILL_FORGER : VILL_GROWER, 0,
                                901u + (uint32_t)k);

        if (c == NULL)
            return;
        c->yaw = c->aim = 1.5707963f + (k ? -0.5f : 0.5f);
        c->think = CREATURE_THINK_MAX;
        if (k)
            trade_ui_open(trade_ui_get(), (int)(c - cs->c), VILL_FORGER);
    }
    done = true;
}
#endif

void survive_vill_step(const SurviveParts *sp, float dt)
{
    Creatures *cs = survive_animals();
    TradeUi *t = trade_ui_get();
    float px = sp->player->x, pz = sp->player->z;

#ifdef BS2_TEST_VILL
    test_vills(sp);
#endif
    vills_keep(cs, sp->world, px, pz);
    if (t->open && (sp->chest->open || (sp->rules->mode == GAMEMODE_SURVIVAL && survival_dead(sp->survival)) ||
                    !vill_can_trade(cs, t->villager, px, pz)))
        trade_ui_close(t);
    vills_step(cs, sp->world, bed_night(*sp->daytime), t->open ? t->villager : -1, px, pz, dt);
}
