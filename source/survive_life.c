#include "creature.h"
#include "creature_squid.h"
#include "furnace.h"
#include "sky.h"
#include "survival.h"
#include "survive_pet.h"
#include "survive_vill.h"
#include "survive_life.h"

/* Split from survive.c (400-line rule). */

void survive_life(const SurviveParts *sp, Dropped *dr, Creatures *cs, Monsters *ms, float dt)
{
    furnace_tick(sp->world, (int)(dt * 1000.0f + 0.5f)); /* row 5-09: furnaces cook */
    dropped_step(dr, sp->world, dt);
    creatures_watch(cs, sp->world); /* row 6-01: new land makes its animals */
    creature_squids_keep(cs, sp->world, sp->player->x, sp->player->z); /* sq-fix */
    { /* row 6-02b: monsters come in the dark and fade in the sun */
        SkyLook look;

        sky_look(*sp->daytime, &look);
        monsters_step(ms, cs, sp->world, sp->rules, sp->player->x, sp->player->y,
                      sp->player->z, look.light, dt);
        /* Row 6-02c: they chase the player and hit; a hit bumps them up. */
        if (survival_hurt(sp->survival, sp->rules,
                          monsters_hunt(cs, sp->rules, !survival_dead(sp->survival),
                                        sp->player->x, sp->player->y, sp->player->z, dt)) > 0 &&
            sp->player->on_ground)
            sp->player->vy = MONSTER_KNOCK_UP;
    }
    survive_pet_step(sp, dt); /* pets-: keep wild ones near, tamed ones follow */
    survive_vill_step(sp, dt); /* vil-: villagers in the villages, home at night */
    creatures_think(cs, sp->world, dt);
    creatures_step(cs, sp->world, dt);
}
