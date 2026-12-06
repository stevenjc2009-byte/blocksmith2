#include <string.h>

#include "framepipe.h"
#include "test.h"

/* OPT-3: OVERLAP's bookkeeping (framepipe.h). Fixed steps first, then a
 * long random run against a model GPU that says what may be read. */

static int s_freed;

static void count_free(void *ctx, void *mem)
{
    (void)ctx;
    (void)mem;
    s_freed++;
}

/* Off: one set, every frame drawn now, the top swapped every frame, frees at once. */
static void test_off(void)
{
    FramePipe p;
    int k, bad = 0, x;

    framepipe_init(&p);
    for (k = 0; k < 10; k++) {
        framepipe_begin(&p, true);
        bad += framepipe_half(&p) != 0;
        bad += framepipe_later(&p, &x) != FRAMEPIPE_FREE_NOW;
        bad += framepipe_end(&p, false) != FRAMEPIPE_NOW;
        bad += framepipe_present(&p) != FRAMEPIPE_SWAP_TOP;
        bad += framepipe_later(&p, &x) != FRAMEPIPE_FREE_NOW;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SWAP_TOP); /* screens with no 3D frame */
    CHECK_EQ_INT(framepipe_drain(&p), 0);
}

/* On: the sets alternate; frame n is handed over at frame_end(n) and
 * waited for and shown at frame_end(n + 1). */
static void test_on(void)
{
    FramePipe p;
    int x;

    framepipe_init(&p);
    framepipe_want(&p, true);
    framepipe_begin(&p, false); /* no second command list: stays off */
    CHECK_EQ_INT(framepipe_half(&p), 0);
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_NOW);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SWAP_TOP);
    framepipe_begin(&p, true); /* frame 1 */
    CHECK_EQ_INT(framepipe_half(&p), 1);
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_HOLD);
    CHECK_EQ_INT(framepipe_half(&p), -1); /* both sets in use until handed over */
    /* Nothing was in flight: handed over, the top keeps its picture. */
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SUBMIT);
    framepipe_begin(&p, true); /* frame 2, while the GPU draws 1 */
    CHECK_EQ_INT(framepipe_half(&p), 0);
    CHECK_EQ_INT(framepipe_later(&p, &x), FRAMEPIPE_FREE_HELD); /* frame 2 may read it */
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_HOLD);
    CHECK_EQ_INT(framepipe_later(&p, &x), FRAMEPIPE_FREE_HELD); /* 1 and 2 may */
    s_freed = 0;
    CHECK_EQ_INT(framepipe_release(&p, count_free, NULL), 0);
    CHECK_EQ_INT(framepipe_present(&p),
                 FRAMEPIPE_WAIT | FRAMEPIPE_COPY | FRAMEPIPE_SUBMIT | FRAMEPIPE_SWAP_TOP);
    CHECK_EQ_INT(framepipe_release(&p, count_free, NULL), 0); /* 2 is in flight */
    framepipe_begin(&p, true); /* frame 3 */
    CHECK_EQ_INT(framepipe_half(&p), 1);
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_HOLD);
    CHECK_EQ_INT(framepipe_present(&p),
                 FRAMEPIPE_WAIT | FRAMEPIPE_COPY | FRAMEPIPE_SUBMIT | FRAMEPIPE_SWAP_TOP);
    CHECK_EQ_INT(framepipe_release(&p, count_free, NULL), 2); /* 2 drawn */
    CHECK_EQ_INT(p.held_n, 0);
    /* Memory wanted at once: wait for 3, still shown at the next present. */
    CHECK_EQ_INT(framepipe_later(&p, &x), FRAMEPIPE_FREE_HELD);
    CHECK_EQ_INT(framepipe_sync(&p), 1);
    CHECK_EQ_INT(framepipe_sync(&p), 0); /* waited once only */
    CHECK_EQ_INT(framepipe_later(&p, &x), FRAMEPIPE_FREE_NOW);
    CHECK_EQ_INT(framepipe_release(&p, count_free, NULL), 1);
    framepipe_begin(&p, true); /* frame 4 */
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_HOLD);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_COPY | FRAMEPIPE_SUBMIT | FRAMEPIPE_SWAP_TOP);
    /* Photo mode: drawn now, the frame in flight dropped; still on. */
    framepipe_begin(&p, true); /* frame 5 */
    CHECK_EQ_INT(framepipe_end(&p, true), FRAMEPIPE_NOW | FRAMEPIPE_DROP);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SWAP_TOP);
    CHECK_EQ_INT(p.on, 1);
    /* Off again: the frame in flight dropped, then as off. */
    framepipe_begin(&p, true); /* frame 6 */
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_HOLD);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SUBMIT);
    framepipe_want(&p, false);
    framepipe_begin(&p, true); /* frame 7 */
    CHECK_EQ_INT(framepipe_half(&p), 1); /* made in the set 6 is not reading */
    CHECK_EQ_INT(framepipe_end(&p, false), FRAMEPIPE_NOW | FRAMEPIPE_DROP);
    CHECK_EQ_INT(p.on, 0);
    CHECK_EQ_INT(framepipe_half(&p), 0);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SWAP_TOP);
}

/* Drain: whatever is in flight waited for and not shown; a held list dropped. */
static void test_drain(void)
{
    FramePipe p;
    int k, x;

    framepipe_init(&p);
    framepipe_want(&p, true);
    for (k = 0; k < 3; k++) {
        framepipe_begin(&p, true);
        framepipe_end(&p, false);
        framepipe_present(&p);
    }
    CHECK_EQ_INT(framepipe_later(&p, &x), FRAMEPIPE_FREE_HELD);
    CHECK_EQ_INT(framepipe_drain(&p), 1);
    CHECK_EQ_INT(framepipe_drain(&p), 0);
    s_freed = 0;
    CHECK_EQ_INT(framepipe_release(&p, count_free, NULL), 1);
    CHECK_EQ_INT(framepipe_present(&p), 0); /* nothing new for the top */
    framepipe_begin(&p, true);
    framepipe_end(&p, false); /* held */
    framepipe_want(&p, false);
    CHECK_EQ_INT(framepipe_drain(&p), 0); /* nothing in flight (drained above); the held one dropped */
    CHECK_EQ_INT(p.pending, 0);
    CHECK_EQ_INT(p.on, 0);
    CHECK_EQ_INT(framepipe_present(&p), FRAMEPIPE_SWAP_TOP);
    /* Full: told so, never written past the end. */
    framepipe_want(&p, true);
    framepipe_begin(&p, true);
    for (k = 0; k < FRAMEPIPE_HELD_MAX; k++)
        framepipe_later(&p, &x);
    CHECK_EQ_INT(framepipe_later(&p, &x), FRAMEPIPE_FREE_FULL);
    CHECK_EQ_INT(p.held_n, FRAMEPIPE_HELD_MAX);
}

/* The random run. The model GPU: frames held or handed over and not yet
 * waited for are "unread" until drawn; each reads one set and the objects
 * drawn while it was made. Rules: (1) a frame never writes a set an
 * undrawn frame reads; (2) nothing is freed that an undrawn frame (or the
 * one being made) drew; (3) a wait is asked for only for a frame handed
 * over and not yet waited for, and every picture copied was drawn; (4)
 * the top is swapped only for a new picture, and with OVERLAP on a frame
 * that was handed over is shown once, in order; (5) everything freed is
 * freed in the end. */
#define OBJS 64
#define FRAMES 4096

static uint32_t s_rng = 12345;
static int rnd(int n)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return (int)((s_rng >> 16) % (uint32_t)n);
}

typedef struct {
    int half;
    bool sent, drawn; /* handed over (or drawn now); drawn by the model GPU */
    uint64_t objs;    /* objects drawn by it */
} SimFrame;

static SimFrame s_f[FRAMES + 2];
static bool s_live[OBJS], s_gone[OBJS]; /* in the world; freed for real */
static int s_bad_write, s_bad_free, s_bad_wait, s_bad_show, s_order;
static int s_shown_last;
static uint32_t s_made; /* frames begun */

static void sim_free(void *ctx, void *mem)
{
    int id = (int)((char *)mem - (char *)ctx), f;

    for (f = 0; f < (int)s_made; f++)
        if (!s_f[f].drawn && (s_f[f].objs >> id & 1))
            s_bad_free++;
    s_gone[id] = true;
}

static void drop_obj(FramePipe *p, char *base, int id)
{
    s_live[id] = false;
    if (framepipe_later(p, base + id) == FRAMEPIPE_FREE_NOW)
        sim_free(base, base + id);
}

static void test_random(void)
{
    static char base[OBJS];
    FramePipe p;
    int n, k, h, id, fly = -1;
    unsigned a;

    framepipe_init(&p);
    memset(s_f, 0, sizeof s_f);
    for (k = 0; k < OBJS; k++)
        s_live[k] = true;
    s_shown_last = -1;
    for (n = 0; n < FRAMES; n++) {
        if (rnd(64) == 0)
            framepipe_want(&p, !p.want);
        for (k = rnd(3); k > 0; k--) { /* update: objects freed and made */
            id = rnd(OBJS);
            if (s_live[id])
                drop_obj(&p, base, id);
            else if (s_gone[id])
                s_live[id] = true, s_gone[id] = false;
        }
        if (rnd(40) == 0 && framepipe_sync(&p)) {
            if (fly < 0 || s_f[fly].drawn)
                s_bad_wait++;
            else
                s_f[fly].drawn = true;
        }
        if (rnd(200) == 0 && framepipe_drain(&p)) {
            if (fly < 0 || s_f[fly].drawn)
                s_bad_wait++;
            else
                s_f[fly].drawn = true;
        }
        if (!p.inflight)
            fly = -1;
        for (k = 0; k < (int)s_made; k++) /* a held list dropped by a drain is never read */
            if (s_f[k].sent == false && !s_f[k].drawn && !(p.pending && k == (int)p.closed - 1))
                s_f[k].drawn = true;
        framepipe_begin(&p, rnd(16) != 0);
        h = framepipe_half(&p);
        s_f[n].half = h;
        s_made = (uint32_t)n + 1;
        for (k = 0; k < (int)s_made - 1; k++)
            if (!s_f[k].drawn && s_f[k].half == h)
                s_bad_write++;
        for (k = 0; k < 6; k++) { /* drawing: objects read, some freed meanwhile */
            id = rnd(OBJS);
            if (s_live[id])
                s_f[n].objs |= 1ull << id;
            if (rnd(8) == 0 && s_live[id] && p.on) /* off: freed at once, as before OPT-3 */
                drop_obj(&p, base, id);
        }
        a = framepipe_end(&p, rnd(30) == 0);
        if (a & FRAMEPIPE_DROP) {
            if (fly < 0 || s_f[fly].drawn)
                s_bad_wait++;
            else
                s_f[fly].drawn = true;
        }
        if (fly >= 0 && !s_f[fly].drawn && (a & FRAMEPIPE_NOW))
            s_bad_wait++; /* drawn now over a frame still being drawn */
        if (a & FRAMEPIPE_NOW) {
            s_f[n].sent = s_f[n].drawn = true;
            fly = -1;
        }
        if (rnd(4) == 0) /* frees between the list's end and frame_end() */
            for (id = 0; id < OBJS; id++)
                if (s_live[id] && rnd(16) == 0)
                    drop_obj(&p, base, id);
        a = framepipe_present(&p);
        if (a & FRAMEPIPE_WAIT) {
            if (fly < 0 || s_f[fly].drawn)
                s_bad_wait++;
            else
                s_f[fly].drawn = true;
        }
        if (a & FRAMEPIPE_COPY) {
            if (fly < 0 || !s_f[fly].drawn)
                s_bad_show++; /* a picture copied before it was drawn */
            else if (fly <= s_shown_last)
                s_order++;
            else
                s_shown_last = fly;
            if (!(a & FRAMEPIPE_SWAP_TOP))
                s_bad_show++;
        } else if ((a & FRAMEPIPE_SWAP_TOP) && !(s_f[n].sent && s_f[n].drawn && !p.inflight) &&
                   p.on)
            s_bad_show++; /* the top swapped with nothing new on it */
        if (!(a & FRAMEPIPE_COPY) && fly >= 0 && !p.inflight)
            s_bad_show++; /* a frame handed over and never shown */
        if (a & FRAMEPIPE_SUBMIT) {
            s_f[n].sent = true;
            fly = n;
        }
        framepipe_release(&p, sim_free, base);
    }
    if (framepipe_drain(&p) && fly >= 0)
        s_f[fly].drawn = true;
    framepipe_release(&p, sim_free, base);
    CHECK_EQ_INT(s_bad_write, 0); /* rule 1 */
    CHECK_EQ_INT(s_bad_free, 0);  /* rule 2 */
    CHECK_EQ_INT(s_bad_wait, 0);  /* rule 3 */
    CHECK_EQ_INT(s_bad_show + s_order, 0); /* rule 4 */
    for (id = k = 0; id < OBJS; id++)
        k += !s_live[id] && !s_gone[id];
    CHECK_EQ_INT(k, 0); /* rule 5 */
    CHECK_EQ_INT(p.held_n, 0);
    CHECK_EQ_INT(s_shown_last > FRAMES / 4, 1); /* overlap was on for a good part of the run */
}

void test_framepipe(void)
{
    test_off();
    test_on();
    test_drain();
    test_random();
}
