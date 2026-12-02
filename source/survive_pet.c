#include "creature.h"
#include "hand.h"
#include "hotbar.h"
#include "pet.h"
#include "survive_pet.h"

#define OWNER 0 /* the one player of a single-player world */

bool survive_pet_use(const SurviveParts *sp, int animal)
{
    Creature *c;
    int held, got;

    if (animal < 0)
        return false;
    c = &survive_animals()->c[animal];
    held = hotbar_block(sp->hotbar);
    got = pet_use(c, held, OWNER);
    if (got == PET_USE_NONE)
        return false;
    if ((got == PET_USE_FAILED || got == PET_USE_TAMED) && sp->rules->mode == GAMEMODE_SURVIVAL)
        hotbar_take(sp->hotbar); /* the bone or fish is spent, win or lose */
    if (got == PET_USE_FAILED || got == PET_USE_TAMED)
        hand_pet_burst(sp->world, c->x, c->y + creature_height(c->kind) + 0.1f, c->z, got == PET_USE_TAMED);
    return true;
}

void survive_pet_step(const SurviveParts *sp, float dt)
{
    Creatures *cs = survive_animals();

    pets_keep(cs, sp->world, sp->player->x, sp->player->z);
    pets_step(cs, sp->world, OWNER, sp->player->x, sp->player->y, sp->player->z, sp->player->on_ground, dt);
}
