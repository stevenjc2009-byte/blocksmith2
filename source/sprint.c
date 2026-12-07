#include "sprint.h"

/* PLAY-5: sprinting (sprint.h). */

void sprint_init(Sprint *s)
{
    s->on = false;
    s->held = false;
    s->gap = 0.0f;
}

bool sprint_step(Sprint *s, float forward, int food, bool can, float dt)
{
    bool pushed = forward >= SPRINT_PUSH;

    if (s->gap > 0.0f)
        s->gap = s->gap > dt ? s->gap - dt : 0.0f;
    if (!can || food <= SPRINT_FOOD_MIN) {
        s->on = false;
        s->gap = 0.0f;
        s->held = pushed;
        return false;
    }
    if (pushed && !s->held) { /* a push begins */
        if (s->gap > 0.0f)
            s->on = true; /* the second one */
        s->gap = 0.0f;
    } else if (!pushed && s->held) { /* let go: a second push may follow */
        s->gap = SPRINT_TAP_S;
    }
    if (s->on && forward < SPRINT_KEEP)
        s->on = false;
    s->held = pushed;
    return s->on;
}

bool sprint_apply(Sprint *s, Survival *sv, const GameRules *r, float forward, bool can, float dt,
                  float *vx, float *vz)
{
    if (!sprint_step(s, forward, sv->food, can && !survival_dead(sv), dt))
        return false;
    *vx *= SPRINT_SCALE;
    *vz *= SPRINT_SCALE;
    survival_tire(sv, r, dt * (SPRINT_HUNGER_X - 1.0f));
    return true;
}
