#include "armor.h"
#include "boss.h"
#include "breed.h"
#include "mech_rules.h"
#include "creature.h"
#include "creature_squid.h"
#include "wild.h"
#include "furnace.h"
#include "hopper.h"
#include "knock.h"
#include "mech.h"
#include "sky.h"
#include "survival.h"
#include "survive_pet.h"
#include "survive_vill.h"
#include "survive_life.h"

/* Split from survive.c (400-line rule). */

static Knock s_knock; /* a monster's push, dying away (knock.h, as on a server) */

void survive_knock(float *vx, float *vz, float dt)
{
    knock_walk(&s_knock, vx, vz, dt);
}

void survive_knock_clear(void)
{
    s_knock.vx = s_knock.vz = 0.0f;
}

void survive_life(const SurviveParts *sp, Dropped *dr, Creatures *cs, Monsters *ms, float dt)
{
    furnace_tick(sp->world, (int)(dt * 1000.0f + 0.5f)); /* row 5-09: furnaces cook */
    hopper_tick(sp->world, (int)(dt * 1000.0f + 0.5f)); /* BUILD-6: hoppers move things */
    dropped_step(dr, sp->world, dt);
    creatures_watch(cs, sp->world); /* row 6-01: new land makes its animals */
    creature_squids_keep(cs, sp->world, sp->player->x, sp->player->z); /* sq-fix */
    wild_fish_keep(cs, sp->world, sp->player->x, sp->player->z); /* WORLD-5 */
    { /* row 6-02b: monsters come in the dark and fade in the sun */
        SkyLook look;
        int hurt;

        sky_look(*sp->daytime, &look);
        monsters_step(ms, cs, sp->world, sp->rules, sp->player->x, sp->player->y,
                      sp->player->z, look.light, dt);
        /* Row 6-02c: they chase the player and hit; a hit bumps them up,
         * and away from the monster (as on a server). */
        hurt = mech_hit(mech_live(), sp->survival, sp->rules, /* PLAY-1: armor takes some of a hit off */
                        armor_hit(monsters_hunt(cs, sp->rules, !survival_dead(sp->survival),
                                      sp->player->x, sp->player->y, sp->player->z, dt)));

        if (hurt > 0 && sp->player->on_ground)
            sp->player->vy = MONSTER_KNOCK_UP;
        knock_strike(&s_knock, hurt, cs->owner_foe, cs, sp->player->x, sp->player->z);
        knock_dead(&s_knock, survival_dead(sp->survival));
        boss_step(boss_live(), cs, sp->world, sp->rules, mech_monsters_on(), sp->player->x, /* PLAY-10 */
                  sp->player->y, sp->player->z, dt);
    }
    survive_pet_step(sp, dt); /* pets-: keep wild ones near, tamed ones follow */
    survive_vill_step(sp, dt); /* vil-: villagers in the villages, home at night */
    breed_step(cs, sp->world, dt); /* PLAY-6: those in love find a mate; babies grow */
    creatures_think(cs, sp->world, dt);
    creatures_step(cs, sp->world, dt);
}
