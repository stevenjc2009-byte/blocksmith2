#include <math.h>
#include <stddef.h>

#include "sneak.h"

float sneak_eye(bool on)
{
    return on ? PLAYER_EYE - SNEAK_EYE_DROP : PLAYER_EYE;
}

/* Would moving (dx, dz) leave nothing within SNEAK_STEP under the feet:
 * would the body fit there SNEAK_STEP lower? */
static bool drops(const Player *p, const World *w, float dx, float dz)
{
    return player_fits(w, p->x + dx, p->y - SNEAK_STEP, p->z + dz);
}

/* d cut back SNEAK_BACK toward nothing, or nothing if that is closer. */
static float back(float d)
{
    if (fabsf(d) <= SNEAK_BACK)
        return 0.0f;
    return d > 0.0f ? d - SNEAK_BACK : d + SNEAK_BACK;
}

void sneak_walk(bool on, const Player *p, const World *w, float dt, float *vx, float *vz)
{
    float dx, dz;

    if (!on)
        return;
    *vx *= SNEAK_SCALE;
    *vz *= SNEAK_SCALE;
    if (!p->on_ground || !(dt > 0.0f) || !isfinite(*vx) || !isfinite(*vz) ||
        player_in_water(w, p, NULL))
        return;
    dx = *vx * dt;
    dz = *vz * dt;
    while (dx != 0.0f && drops(p, w, dx, 0.0f))
        dx = back(dx);
    while (dz != 0.0f && drops(p, w, 0.0f, dz))
        dz = back(dz);
    while (dx != 0.0f && dz != 0.0f && drops(p, w, dx, dz)) {
        dx = back(dx);
        dz = back(dz);
    }
    *vx = dx / dt;
    *vz = dz / dt;
}
