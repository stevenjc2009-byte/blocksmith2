#include "armor.h"
#include "survive.h"
#include "use.h"

/* bugs-1: what dying spills, apart from survive_respawn_spilled() (survive.c,
 * 400-line rule). */

void survive_spill(const SurviveParts *sp)
{
    Dropped *d = survive_drops();

    chest_close(sp->chest, &sp->world->boxes);
    use_grid_death(d, sp->craft, sp->hotbar, sp->bag, sp->rules, sp->player->x, sp->player->y,
                   sp->player->z);
    use_spill(d, sp->hotbar, sp->bag, sp->rules, sp->player->x, sp->player->y,
              sp->player->z); /* where the player died */
    armor_spill(armor_live(), d, sp->rules, sp->player->x, sp->player->y, sp->player->z); /* PLAY-1: what is worn too */
}

bool survive_respawn(const SurviveParts *sp, int view)
{
    survive_spill(sp);
    return survive_respawn_spilled(sp, view);
}
