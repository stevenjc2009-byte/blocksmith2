#include "vauto.h"

#include <string.h>

void vauto_init(VAuto *v)
{
    memset(v, 0, sizeof *v);
    v->base = -1;
}

/* The steps are forgotten if the setting is not the one they came from. */
static void follow(VAuto *v, int setting)
{
    if (v->base != setting) {
        v->down = 0;
        v->base = setting;
        v->frames = v->late = 0;
        v->last = 0; /* the window starts afresh with the next frame */
    }
}

int vauto_view(VAuto *v, int setting, int min_view)
{
    int view;

    follow(v, setting);
    view = setting - v->down;
    return view < min_view ? (setting < min_view ? setting : min_view) : view;
}

static void restart(VAuto *v, uint64_t now)
{
    v->start = now;
    v->frames = v->late = 0;
}

bool vauto_frame(VAuto *v, uint64_t now, bool loading, int setting, int min_view)
{
    uint64_t took = now - v->last;
    bool first = v->last == 0;

    follow(v, setting);
    v->last = now;
    if (first || loading || took > VAUTO_GAP_TICKS) {
        restart(v, now);
        return false;
    }
    if (now < v->quiet) {
        restart(v, now);
        return false;
    }
    v->frames++;
    v->late += took >= (uint64_t)FPS_REFRESH_TICKS * VAUTO_LATE_REFRESHES / 2;
    if (now - v->start < VAUTO_WINDOW_TICKS)
        return false;
    {
        bool slow = v->frames >= VAUTO_MIN_FRAMES && v->late * 2 > v->frames;
        bool room = v->down < VAUTO_STEPS_MAX && setting - v->down > min_view;

        restart(v, now);
        if (!slow || !room)
            return false;
        v->down++;
        v->quiet = now + VAUTO_SETTLE_TICKS;
        return true;
    }
}
