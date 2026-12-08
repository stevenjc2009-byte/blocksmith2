#include "infopanel.h"

#include "font.h"
#include "item_clock.h"
#include "sky.h"

/* FEAT-5: the info panel (infopanel.h). */

static const char *const PERIOD_NAMES[INFO_PERIODS] = { "NIGHT", "DAWN", "MORNING", "NOON", "AFTERNOON", "DUSK" };
static const char *const MOON_NAMES[SKY_MOON_DAYS] = { "FULL MOON",     "WANING GIBBOUS",  "LAST QUARTER",
                                                       "WANING CRESCENT", "NEW MOON",      "WAXING CRESCENT",
                                                       "FIRST QUARTER", "WAXING GIBBOUS" };

int infopanel_period(float daytime)
{
    int m = clock_minute(daytime);

    if (m < 5 * 60 || m >= 19 * 60)
        return INFO_NIGHT;
    if (m < 7 * 60)
        return INFO_DAWN;
    if (m < 11 * 60)
        return INFO_MORNING;
    if (m < 13 * 60)
        return INFO_NOON;
    return m < 17 * 60 ? INFO_AFTERNOON : INFO_DUSK;
}

const char *infopanel_period_name(int period)
{
    return period >= 0 && period < INFO_PERIODS ? PERIOD_NAMES[period] : "";
}

const char *infopanel_moon_name(int phase)
{
    return phase >= 0 && phase < SKY_MOON_DAYS ? MOON_NAMES[phase] : "";
}

static void line(unsigned char *buf, int w, int h, int y, const char *text)
{
    font_draw_bgr8(buf, w, h, INFOPANEL_X1 - font_text_width(text, 1), y, text, 1, 255, 255, 255);
}

void infopanel_draw_bgr8(unsigned char *buf, int w, int h, float daytime)
{
    line(buf, w, h, INFOPANEL_Y, infopanel_period_name(infopanel_period(daytime)));
    line(buf, w, h, INFOPANEL_Y + INFOPANEL_PITCH, infopanel_moon_name(sky_moon_phase(daytime)));
}
