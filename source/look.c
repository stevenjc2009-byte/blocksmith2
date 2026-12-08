#include "look.h"

#define PI 3.14159265f

/* A C-stick axis as -1..1, with the dead zone taken out. */
static float stick_axis(int v, int dead)
{
    int mag = v < 0 ? -v : v;
    float f;

    if (dead <= 0 || dead >= LOOK_STICK_FULL) /* FEAT-3: none set */
        dead = LOOK_STICK_DEAD;
    if (mag <= dead)
        return 0.0f;
    f = (float)(mag - dead) / (float)(LOOK_STICK_FULL - dead);
    if (f > 1.0f)
        f = 1.0f;
    return v < 0 ? -f : f;
}

static float clamp1(float v)
{
    return v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
}

void look_rates(const LookInput *in, float deg_per_s, bool invert, float *yaw_rate,
                float *pitch_rate)
{
    const float full = deg_per_s * PI / 180.0f;
    float yaw = (float)in->right - (float)in->left + stick_axis(in->cx, in->dead);
    float pitch = (float)in->up - (float)in->down + stick_axis(in->cy, in->dead);

    *yaw_rate = clamp1(yaw) * full;
    *pitch_rate = clamp1(pitch) * (invert ? -full : full);
}
