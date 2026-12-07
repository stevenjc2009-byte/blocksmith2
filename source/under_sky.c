#include "under.h"

#include "weather.h"

/* und- group: the sky over the world, or the haze of a dimension with no
 * day (under.h); DIM-1: each one's look is its row of dim.h's table. */

void under_sky(int dim, float t, float strength, UnderSky *out)
{
    const DimInfo *d = dim_info(dim);
    SkyLook *l = &out->look;
    int i;

    out->fog = d->fog;
    if (d->day) {
        sky_look(t, l);
        if (d->weather)
            weather_sky(l, strength);
        out->sky = out->clouds = true;
        out->rain = d->weather; /* DIM-9 */
        return;
    }
    /* The same whatever the time and the weather. */
    l->sun[0] = 0.0f;
    l->sun[1] = -1.0f;
    l->sun[2] = 0.0f;
    l->clear = d->clear;
    l->light = d->light;
    for (i = 0; i < 3; i++)
        l->light_rgb[i] = d->tint[i];
    l->moon_phase = 0;
    for (i = 0; i < 3; i++)
        l->sun_rgb[i] = l->moon_rgb[i] = 1.0f;
    l->sun_shown = l->moon_shown = false;
    out->sky = out->clouds = out->rain = false;
}
