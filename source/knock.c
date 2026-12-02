#include <math.h>

#include "knock.h"

/* mp-: knock.h. */

void knock_from(float fx, float fz, float px, float pz, int8_t *kx, int8_t *kz)
{
    float dx = px - fx, dz = pz - fz, len = sqrtf(dx * dx + dz * dz);

    if (len < 1.0e-3f) {
        dx = 1.0f;
        dz = 0.0f;
        len = 1.0f;
    }
    *kx = (int8_t)lroundf(dx / len * KNOCK_SPEED * KNOCK_ONE);
    *kz = (int8_t)lroundf(dz / len * KNOCK_SPEED * KNOCK_ONE);
}

void knock_hit(Knock *k, int8_t kx, int8_t kz)
{
    k->vx = (float)kx / KNOCK_ONE;
    k->vz = (float)kz / KNOCK_ONE;
}

void knock_walk(Knock *k, float *vx, float *vz, float dt)
{
    float keep = expf(-KNOCK_DECAY * dt);

    *vx += k->vx;
    *vz += k->vz;
    k->vx *= keep;
    k->vz *= keep;
    if (fabsf(k->vx) + fabsf(k->vz) < KNOCK_STILL)
        k->vx = k->vz = 0.0f;
}

void knock_strike(Knock *k, int hurt, int foe, const Creatures *cs, float px, float pz)
{
    int8_t kx, kz;

    if (hurt <= 0 || foe <= 0 || foe > CREATURE_MAX)
        return;
    knock_from(cs->c[foe - 1].x, cs->c[foe - 1].z, px, pz, &kx, &kz);
    knock_hit(k, kx, kz);
}

void knock_dead(Knock *k, bool dead)
{
    if (dead)
        k->vx = k->vz = 0.0f;
}
