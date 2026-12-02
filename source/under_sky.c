#include "under.h"

#include "weather.h"

/* und- group: the sky over the world, or the red haze under it (under.h). */

#define UNDER_CLEAR 0x3C100CFFu /* dark red, the haze's colour (0xRRGGBBAA) */
#define UNDER_LIGHT 0.62f
#define UNDER_FOG 0.25f /* the haze starts a quarter of the way out */

void under_sky(int dim, float t, float strength, UnderSky *out)
{
    SkyLook *l = &out->look;
    int i;

    if (dim != UNDER_BELOW) {
        sky_look(t, l);
        weather_sky(l, strength);
        out->sky = out->clouds = out->rain = true;
        out->fog = SKY_FOG_START;
        return;
    }
    /* Below: the same whatever the time and the weather. */
    l->sun[0] = 0.0f;
    l->sun[1] = -1.0f;
    l->sun[2] = 0.0f;
    l->clear = UNDER_CLEAR;
    l->light = UNDER_LIGHT;
    l->light_rgb[0] = UNDER_LIGHT * 1.0f;
    l->light_rgb[1] = UNDER_LIGHT * 0.55f;
    l->light_rgb[2] = UNDER_LIGHT * 0.45f;
    l->moon_phase = 0;
    for (i = 0; i < 3; i++)
        l->sun_rgb[i] = l->moon_rgb[i] = 1.0f;
    l->sun_shown = l->moon_shown = false;
    out->sky = out->clouds = out->rain = false;
    out->fog = UNDER_FOG;
}
