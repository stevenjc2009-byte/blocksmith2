#include <3ds.h>

#include "camera.h"
#include "controls.h"
#include "creature.h"
#include "hotbar.h"
#include "ride.h"
#include "sfx.h"
#include "sound.h"
#include "survive_horse.h"
#include "wild.h"

/* WORLD-5: saddling and riding a horse (survive_horse.h). */

static int s_horse = -1; /* the index of the horse ridden, -1 none */

/* An angle put in -pi .. pi. */
static float wrap(float a)
{
    while (a > 3.1415927f)
        a -= 6.2831853f;
    while (a < -3.1415927f)
        a += 6.2831853f;
    return a;
}

/* The horse ridden, NULL if none (or it is gone: died, its world left). */
static Creature *ridden(void)
{
    Creature *c;

    if (s_horse < 0)
        return NULL;
    c = &survive_animals()->c[s_horse];
    if (!c->live || c->kind != CREATURE_HORSE || !c->ridden) {
        s_horse = -1;
        return NULL;
    }
    return c;
}

bool survive_horse_use(const SurviveParts *sp, int animal)
{
    Creature *c;

    if (animal < 0 || ridden() != NULL)
        return false;
    c = &survive_animals()->c[animal];
    if (horse_saddle(c, hotbar_block(sp->hotbar))) {
        if (sp->rules->mode == GAMEMODE_SURVIVAL)
            hotbar_take(sp->hotbar);
        sound_play(SFX_PLACE, 0.8f);
        return true;
    }
    if (!horse_rideable(c))
        return false;
    c->ridden = true;
    s_horse = animal;
    horse_seat(c, sp->player);
    camera_turn(sp->cam, wrap(horse_view_yaw(c) - sp->cam->yaw), 0.0f); /* looking its way */
    return true;
}

bool survive_horse_riding(void)
{
    return ridden() != NULL;
}

bool survive_horse_ride(const SurviveParts *sp, float dt)
{
    circlePosition pad = { 0, 0 };
    Creature *c = ridden();
    float was, d;

    if (c == NULL)
        return false;
    if (keys_down() & KEY_DDOWN) { /* sneak's button gets off, as a boat's */
        horse_get_off(c, sp->world, sp->player);
        s_horse = -1;
        return true;
    }
    hidCircleRead(&pad);
    was = c->yaw;
    horse_ride(c, sp->world, ride_pad(pad.dy), ride_pad(pad.dx), dt);
    d = wrap(c->yaw - was); /* the camera turns with the horse */
    camera_turn(sp->cam, d, 0.0f);
    horse_seat(c, sp->player);
    return true;
}

void survive_horse_off(void)
{
    Creature *c = ridden();

    if (c != NULL)
        c->ridden = false;
    s_horse = -1;
}
