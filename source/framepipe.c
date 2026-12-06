#include <string.h>

#include "framepipe.h"

/* OPT-3 (framepipe.h). */

void framepipe_init(FramePipe *p)
{
    memset(p, 0, sizeof *p);
}

void framepipe_want(FramePipe *p, bool on)
{
    p->want = on;
}

void framepipe_begin(FramePipe *p, bool ok)
{
    if (p->want && ok && !p->on)
        p->on = true; /* off means nothing is in flight: the sets can start alternating */
    p->building = true;
}

int framepipe_half(const FramePipe *p)
{
    if (!p->on)
        return 0;
    return p->pending ? -1 : (int)(p->closed & 1u);
}

/* The frame in flight is waited for (by the caller): drawn. */
static bool wait_fly(FramePipe *p)
{
    bool wait = p->inflight && !p->waited;

    if (p->inflight && p->done < p->fly + 1)
        p->done = p->fly + 1;
    p->waited = p->inflight;
    return wait;
}

unsigned framepipe_end(FramePipe *p, bool now)
{
    unsigned act = FRAMEPIPE_NOW;

    p->building = false;
    p->closed++;
    if (p->on && p->want && !now && !p->pending) {
        p->pending = true;
        return FRAMEPIPE_HOLD;
    }
    if (wait_fly(p))
        act |= FRAMEPIPE_DROP;
    p->inflight = p->waited = p->pending = false;
    if (!p->want)
        p->on = false; /* nothing in flight now */
    p->done = p->closed;
    p->fresh = true;
    return act;
}

unsigned framepipe_present(FramePipe *p)
{
    unsigned act = 0;

    if (p->inflight) {
        if (wait_fly(p))
            act |= FRAMEPIPE_WAIT;
        act |= FRAMEPIPE_COPY | FRAMEPIPE_SWAP_TOP;
        p->inflight = p->waited = false;
    }
    if (p->pending) {
        act |= FRAMEPIPE_SUBMIT;
        p->pending = false;
        p->inflight = true;
        p->fly = p->closed - 1;
    }
    if (p->fresh || (!p->on && !p->inflight))
        act |= FRAMEPIPE_SWAP_TOP; /* off: as before OPT-3, every frame */
    p->fresh = false;
    return act;
}

bool framepipe_sync(FramePipe *p)
{
    return wait_fly(p);
}

bool framepipe_drain(FramePipe *p)
{
    bool wait = wait_fly(p);

    p->inflight = p->waited = p->pending = false;
    p->done = p->closed;
    if (!p->want && !p->building)
        p->on = false;
    return wait;
}

int framepipe_later(FramePipe *p, void *mem)
{
    if (!p->on || (!p->building && p->done == p->closed))
        return FRAMEPIPE_FREE_NOW; /* every closed frame is drawn, none is being made */
    if (p->held_n >= FRAMEPIPE_HELD_MAX)
        return FRAMEPIPE_FREE_FULL;
    p->held[p->held_n] = mem;
    /* the frame being made may read it, else the last closed */
    p->tag[p->held_n++] = p->building ? p->closed : p->closed - 1;
    return FRAMEPIPE_FREE_HELD;
}

int framepipe_release(FramePipe *p, void (*fn)(void *ctx, void *mem), void *ctx)
{
    int i, k = 0, freed = 0;

    for (i = 0; i < p->held_n; i++)
        if ((int32_t)(p->done - p->tag[i]) > 0) { /* frame tag is drawn */
            fn(ctx, p->held[i]);
            freed++;
        } else {
            p->held[k] = p->held[i];
            p->tag[k++] = p->tag[i];
        }
    p->held_n = k;
    return freed;
}
