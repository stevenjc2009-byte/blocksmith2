#include <math.h>

#include "mech.h"

#include "mech_rules.h"
#include "stats.h"

static Mech s_live;

void mech_init(Mech *m)
{
    int i;

    m->grace = 0.0f;
    m->protect = 0.0f;
    for (i = 0; i < MECH_VARIETY; i++)
        m->recent[i] = 0;
    m->sick = 0.0f;
    m->rng = 0x2545f491u;
    m->exert = 0.0f;
    m->was_ground = true;
    m->falling = false;
    m->loud = 0.0f;
    m->running = false;
    m->sneaking = false;
    m->rain = false;
    m->has_death = m->was_dead = false;
    m->death_x = m->death_y = m->death_z = m->death_dim = 0;
}

Mech *mech_live(void)
{
    return &s_live;
}

void mech_step(Mech *m, float dt)
{
    if (dt <= 0.0f)
        return;
    m->grace = m->grace > dt ? m->grace - dt : 0.0f;
    m->protect = m->protect > dt ? m->protect - dt : 0.0f;
    m->loud = m->loud > dt ? m->loud - dt : 0.0f;
}

void mech_noise(Mech *m, bool running, bool sneaking)
{
    m->running = running;
    m->sneaking = sneaking;
}

void mech_mined(Mech *m)
{
    m->loud = MECH_LOUD_S;
}

void mech_rain(Mech *m, bool raining)
{
    m->rain = raining;
}

void mech_death_watch(Mech *m, bool dead, int dim, float x, float y, float z)
{
    if (dead && !m->was_dead) {
        m->has_death = true;
        m->death_x = (int)floorf(x);
        m->death_y = (int)floorf(y);
        m->death_z = (int)floorf(z);
        m->death_dim = dim;
    }
    m->was_dead = dead;
}

float mech_chase_scale(const Mech *m)
{
    float k = m->running || m->loud > 0.0f ? MECH_LOUD_SCALE : 1.0f;

    return m->sneaking ? k * MECH_QUIET_SCALE : k;
}

int mech_hit(Mech *m, Survival *s, const GameRules *r, int halves)
{
    int took;

    if (halves <= 0 || m->grace > 0.0f || m->protect > 0.0f)
        return 0;
    took = survival_hurt(s, r, halves);
    if (took > 0)
        m->grace = MECH_GRACE_S;
    return took;
}

void mech_respawned(Mech *m)
{
    m->grace = 0.0f;
    m->protect = MECH_PROTECT_S;
}

void mech_exert(Mech *m, float secs)
{
    if (secs > 0.0f)
        m->exert += secs;
}

void mech_frame(Mech *m, Survival *s, const GameRules *r, float vy, bool on_ground, bool in_water,
                float dt)
{
    float extra = m->exert;

    mech_step(m, dt);
    if (m->was_ground && !on_ground && vy > 0.0f) { /* left the ground rising: a jump */
        extra += MECH_JUMP_S;
        stats_bump(STATS_JUMPS, 1); /* MECH-24 */
    }
    m->was_ground = on_ground;
    m->falling = !on_ground && !in_water && vy < -MECH_FALL_SPEED;
    if (in_water && dt > 0.0f)
        extra += dt * MECH_SWIM_RATE;
    if (m->sick > 0.0f && dt > 0.0f) {
        extra += dt * MECH_SICK_RATE;
        m->sick = m->sick > dt ? m->sick - dt : 0.0f;
    }
    if (dt > 0.0f)
        extra += dt * mech_hunger_extra(); /* MECH-1: HARD */
    m->exert = 0.0f;
    survival_tire(s, r, extra);
}
