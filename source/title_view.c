#include "title_view.h"

#include <math.h>

#include "font.h"

/* The title screen's camera and name (title_view.h). */

#define TWO_PI 6.28318531f

void title_view(int x, int z, int ground, float seconds, Camera *out)
{
    float yaw = fmodf(seconds * TITLE_TURN, TWO_PI);

    out->x = (float)x + 0.5f;
    out->y = (float)ground + 1.0f + TITLE_EYE;
    out->z = (float)z + 0.5f;
    out->yaw = yaw < 0.0f ? yaw + TWO_PI : yaw;
    out->pitch = TITLE_PITCH;
}

int title_name_x(int screen_w)
{
    return (screen_w - font_text_width(TITLE_NAME, TITLE_NAME_SCALE)) / 2;
}
