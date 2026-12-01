#include "save_job.h"
#include "test.h"
#include "world.h"

/* Fix batch, problem 5: the store that waits for a save job to finish
 * before a chunk is loaded or saved (save_job.h), with stand-ins for the
 * inner store and the wait. Split out of test_save_job.c. */

static int s_waits;

static void fake_wait(void)
{
    s_waits++;
}

typedef struct {
    int loads, saves;
    int waits_seen; /* s_waits when last called */
} Inner;

static bool inner_load(void *ctx, Chunk *c, int cx, int cz)
{
    Inner *in = ctx;

    (void)c;
    (void)cx;
    (void)cz;
    in->loads++;
    in->waits_seen = s_waits;
    return cx == 1;
}

static bool inner_save(void *ctx, const Chunk *c, int cx, int cz)
{
    Inner *in = ctx;

    (void)c;
    (void)cx;
    (void)cz;
    in->saves++;
    in->waits_seen = s_waits;
    return true;
}

static void test_job_store(void)
{
    Inner in = { 0, 0, 0 };
    WorldStore inner = { inner_load, inner_save, &in };
    SaveChunkSet set;
    SaveJobStore h;
    static Chunk c;

    save_set_init(&set);
    CHECK_EQ_INT(save_set_add(&set, 1, 2), 1);
    save_job_store_init(&h, &inner, &set, fake_wait);
    s_waits = 0;
    /* A chunk with a file: waits, then loads. */
    CHECK_EQ_INT(h.store.load(h.store.ctx, &c, 1, 2), 1);
    CHECK_EQ_INT(s_waits, 1);
    CHECK_EQ_INT(in.loads == 1 && in.waits_seen == 1, 1);
    /* One with none: no wait (the inner store still asked). */
    CHECK_EQ_INT(h.store.load(h.store.ctx, &c, 3, 3), 0);
    CHECK_EQ_INT(s_waits, 1);
    CHECK_EQ_INT(in.loads, 2);
    /* Saving always waits first. */
    CHECK_EQ_INT(h.store.save(h.store.ctx, &c, 3, 3), 1);
    CHECK_EQ_INT(s_waits, 2);
    CHECK_EQ_INT(in.saves == 1 && in.waits_seen == 2, 1);
    save_set_free(&set);
}

void test_save_job_store(void)
{
    test_job_store();
}
