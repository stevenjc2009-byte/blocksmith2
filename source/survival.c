#include "survival.h"

#include <math.h>

#include "stats.h"

void survival_init(Survival *s, float y)
{
    s->health = SURVIVAL_MAX;
    s->food = SURVIVAL_MAX;
    s->top = y;
    s->hunger = 0.0f;
    s->tick = 0.0f;
    s->bed = false;
    s->bed_x = s->bed_y = s->bed_z = 0;
    s->xp_level = s->xp_points = 0; /* sto- */
    s->air = SURVIVAL_AIR_S; /* PLAY-4 */
    s->drown = 0.0f;
}

int survival_breathe(Survival *s, const GameRules *r, bool head_under, float dt)
{
    int hurt = 0;

    if (r->mode != GAMEMODE_SURVIVAL || survival_dead(s)) {
        s->air = SURVIVAL_AIR_S;
        s->drown = 0.0f;
        return 0;
    }
    if (!head_under) {
        s->air += dt * (SURVIVAL_AIR_S / SURVIVAL_AIR_REFILL_S);
        if (s->air > SURVIVAL_AIR_S)
            s->air = SURVIVAL_AIR_S;
        s->drown = 0.0f;
        return 0;
    }
    if (s->air >= dt) {
        s->air -= dt;
        return 0;
    }
    s->drown += dt - s->air; /* only the time past the last breath counts */
    s->air = 0.0f;
    while (s->drown >= SURVIVAL_DROWN_S && !survival_dead(s)) {
        s->drown -= SURVIVAL_DROWN_S;
        hurt += survival_hurt(s, r, 2);
    }
    return hurt;
}

int survival_hurt(Survival *s, const GameRules *r, int halves)
{
    if (r->mode != GAMEMODE_SURVIVAL || survival_dead(s) || halves <= 0)
        return 0;
    if (halves > s->health)
        halves = s->health;
    s->health -= halves;
    stats_bump(STATS_DAMAGE, (uint32_t)halves); /* MECH-24 */
    if (s->health == 0)
        stats_bump(STATS_DEATHS, 1); /* row 7-06 */
    return halves;
}

/* dt seconds more of hunger: a food point lost each SURVIVAL_HUNGER_S. */
static void hungry(Survival *s, float dt)
{
    s->hunger += dt;
    while (s->hunger >= SURVIVAL_HUNGER_S) {
        s->hunger -= SURVIVAL_HUNGER_S;
        if (s->food > 0)
            s->food--;
    }
}

void survival_tire(Survival *s, const GameRules *r, float dt)
{
    if (r->mode == GAMEMODE_SURVIVAL && !survival_dead(s) && dt > 0.0f)
        hungry(s, dt); /* PLAY-5 */
}

/* The half hearts a fall from top to y takes. */
static int fall_hurt(float top, float y)
{
    float past = top - y - SURVIVAL_FALL_SAFE - SURVIVAL_FALL_EASE;

    return past > 0.0f ? (int)ceilf(past) : 0;
}

int survival_step(Survival *s, const GameRules *r, float y, bool on_ground, bool in_water, float dt)
{
    int hurt = 0;

    if (r->mode != GAMEMODE_SURVIVAL || survival_dead(s)) {
        s->top = y;
        return 0;
    }
    if (in_water) {
        s->top = y; /* water breaks a fall */
    } else if (on_ground) {
        hurt = fall_hurt(s->top, y);
        s->top = y;
    } else if (y > s->top) {
        s->top = y;
    }
    if (hurt > 0)
        stats_bump(STATS_DAMAGE, (uint32_t)(hurt < s->health ? hurt : s->health)); /* MECH-24 */
    s->health = s->health > hurt ? s->health - hurt : 0;
    if (s->health == 0) {
        stats_bump(STATS_DEATHS, 1); /* row 7-06: alive till this fall */
        return hurt;
    }
    hungry(s, dt);
    s->tick += dt;
    while (s->tick >= SURVIVAL_TICK_S) {
        s->tick -= SURVIVAL_TICK_S;
        if (s->food >= SURVIVAL_HEAL_FOOD && s->health < SURVIVAL_MAX)
            s->health++;
        else if (s->food == 0 && s->health > 1) {
            s->health--;
            stats_bump(STATS_DAMAGE, 1); /* MECH-24: starving */
        }
    }
    return hurt;
}

bool survival_eat(Survival *s, int food)
{
    if (food <= 0 || s->food >= SURVIVAL_MAX || survival_dead(s))
        return false;
    s->food = s->food + food < SURVIVAL_MAX ? s->food + food : SURVIVAL_MAX;
    return true;
}

bool survival_dead(const Survival *s)
{
    return s->health <= 0;
}

void survival_respawn(Survival *s, float y)
{
    Survival was = *s;

    survival_init(s, y);
    s->bed = was.bed; /* row 5-10 */
    s->bed_x = was.bed_x;
    s->bed_y = was.bed_y;
    s->bed_z = was.bed_z;
    s->xp_level = was.xp_level; /* sto- */
    s->xp_points = was.xp_points;
}
