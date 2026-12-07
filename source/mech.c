#include "mech.h"

static Mech s_live;

void mech_init(Mech *m)
{
    m->grace = 0.0f;
    m->protect = 0.0f;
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
