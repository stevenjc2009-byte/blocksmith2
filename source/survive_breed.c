#include "breed.h"
#include "hand.h"
#include "hotbar.h"
#include "shears.h"
#include "sfx.h"
#include "sound.h"
#include "survive_milk.h"

/* PLAY-6: L on a farm animal with shears (ITM-1, shears.h), its food or a dye (breed.h), else milk
 * (survive_milk.c). The 3DS glue, split from survive.c (400-line rule). */

bool survive_breed_use(const SurviveParts *sp, Dropped *d, int animal)
{
    Creature *c;
    int held = hotbar_block(sp->hotbar), fed;

    if (animal < 0)
        return false;
    c = &survive_animals()->c[animal];
    if (shears_clip(d, c, held, c->rng) > 0) { /* ITM-1: its wool, and it lives */
        c->rng = c->rng * 1664525u + 1013904223u;
        if (sp->rules->mode == GAMEMODE_SURVIVAL)
            hotbar_take(sp->hotbar); /* one use worn */
        hand_dig();
        sound_play(SFX_STEP_SOFT, 0.8f);
        return true;
    }
    fed = breed_feed(c, held);
    if (fed != BREED_FED_NONE || breed_dye(c, held)) {
        if (sp->rules->mode == GAMEMODE_SURVIVAL)
            hotbar_take(sp->hotbar); /* the food or dye is spent */
        if (fed == BREED_FED_LOVE)
            hand_pet_burst(sp->world, c->x, c->y + creature_height(c->kind) + 0.1f, c->z, true);
        hand_dig();
        sound_play(SFX_STEP_SOFT, 0.8f);
        return true;
    }
    return survive_milk_use(sp, d, animal);
}
