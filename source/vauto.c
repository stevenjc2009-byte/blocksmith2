#include "vauto.h"

#include <string.h>

void vauto_init(VAuto *v)
{
    memset(v, 0, sizeof *v);
    v->base = -1;
    v->need = VAUTO_RESTORE_WINDOWS;
}

/* The steps are forgotten if the setting is not the one they came from. */
static void follow(VAuto *v, int setting)
{
    if (v->base != setting) {
        v->down = 0;
        v->base = setting;
        v->frames = v->late = 0;
        v->good = 0;
        v->need = VAUTO_RESTORE_WINDOWS;
        v->raised = 0;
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

/* A window has ended: what it says. */
static int decide(VAuto *v, uint64_t now, int setting, int min_view)
{
    bool enough = v->frames >= VAUTO_MIN_FRAMES;
    bool slow = enough && v->late * 2 > v->frames;
    bool good = enough && v->late * VAUTO_GOOD_SHARE <= v->frames;
    bool room = v->down < VAUTO_STEPS_MAX && setting - v->down > min_view;

    restart(v, now);
    if (v->raised && now - v->raised >= VAUTO_FLAP_TICKS) { /* the step up held */
        v->raised = 0;
        v->need = VAUTO_RESTORE_WINDOWS;
    }
    if (slow) {
        v->good = 0;
        if (!room)
            return VAUTO_SAME;
        if (v->raised) { /* up too soon: wait twice as long next time */
            v->need = v->need * 2 > VAUTO_RESTORE_MAX ? VAUTO_RESTORE_MAX : v->need * 2;
            v->raised = 0;
        }
        v->down++;
        v->quiet = now + VAUTO_SETTLE_TICKS;
        return VAUTO_LOWER;
    }
    v->good = good ? v->good + 1 : 0;
    if (v->down == 0 || v->good < v->need)
        return VAUTO_SAME;
    v->down--;
    v->good = 0;
    v->raised = now;
    v->quiet = now + VAUTO_SETTLE_TICKS;
    return VAUTO_RAISE;
}

int vauto_frame(VAuto *v, uint64_t now, bool loading, int setting, int min_view)
{
    uint64_t took = now - v->last;
    bool first = v->last == 0;

    follow(v, setting);
    v->last = now;
    if (first || loading || took > VAUTO_GAP_TICKS) {
        restart(v, now);
        return VAUTO_SAME;
    }
    if (now < v->quiet) {
        restart(v, now);
        return VAUTO_SAME;
    }
    v->frames++;
    v->late += took >= (uint64_t)FPS_REFRESH_TICKS * VAUTO_LATE_REFRESHES / 2;
    if (now - v->start < VAUTO_WINDOW_TICKS)
        return VAUTO_SAME;
    return decide(v, now, setting, min_view);
}
