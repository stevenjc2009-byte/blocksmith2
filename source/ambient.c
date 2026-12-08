#include "ambient.h"

#include "infopanel.h"
#include "sfx.h"

/* FEAT-9: sounds of the place (ambient.h). */

static uint32_t next(Ambient *a)
{
    if (a->rng == 0)
        a->rng = 0x2545F491u;
    a->rng ^= a->rng << 13;
    a->rng ^= a->rng >> 17;
    a->rng ^= a->rng << 5;
    return a->rng;
}

bool ambient_due(Ambient *a, float dt)
{
    a->wait -= dt;
    if (a->wait > 0.0f)
        return false;
    a->wait = AMBIENT_MIN + (AMBIENT_MAX - AMBIENT_MIN) * (float)(next(a) >> 8) / 16777216.0f;
    return true;
}

int ambient_pick(Ambient *a, int sky, float daytime, float rain, bool over, float *volume)
{
    int period;

    if (!over) /* the underworld's sounds are not these */
        return -1;
    if (sky <= AMBIENT_CAVE) {
        *volume = 0.35f;
        return SFX_DRIP;
    }
    if (sky < AMBIENT_OPEN) /* under a roof: quiet */
        return -1;
    period = infopanel_period(daytime);
    if (rain >= AMBIENT_RAIN || next(a) % AMBIENT_WIND_ODDS == 0 || period == INFO_DUSK) {
        *volume = 0.4f;
        return SFX_WIND;
    }
    if (period == INFO_NIGHT) {
        *volume = 0.3f;
        return SFX_CRICKET;
    }
    *volume = 0.35f;
    return SFX_BIRD;
}
