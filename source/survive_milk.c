#include "creature.h"
#include "hand.h"
#include "item_milk.h"
#include "sfx.h"
#include "sound.h"
#include "survive_milk.h"

/* ITM-6: L with an empty bucket on a cow (survive_milk.h). */

bool survive_milk_use(const SurviveParts *sp, Dropped *d, int animal)
{
    if (animal < 0 || !milk_use(&survive_animals()->c[animal], sp->hotbar, sp->bag, d, sp->rules, sp->player))
        return false;
    sound_play(SFX_SPLASH, 0.6f);
    return true;
}
