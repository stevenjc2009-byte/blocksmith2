#include <stdio.h>
#include <string.h>

#include "achieve.h"
#include "save.h"
#include "save_achieve.h"
#include "save_stats.h"
#include "test.h"
#include "test_backup_files.h"

/* Row 7-07: a world made before achievements has stats.dat but no
 * achievements.dat; its counts already met are recorded as earned on the
 * first survival frame with no banner. A world that has the file, and a
 * new world, behave as they always did. */

#define ROOT "build-host/achieveseedtest"

static SaveWorld s_sw;
static Achieve s_a;
static Stats s_st;
static uint8_t s_buf[SAVE_STATS_SIZE > SAVE_ACHIEVE_SIZE ? SAVE_STATS_SIZE : SAVE_ACHIEVE_SIZE];

/* The five counting goals' stats all met. */
static void met(Stats *st)
{
    stats_init(st);
    st->n[STATS_EATEN] = st->n[STATS_ANIMALS] = st->n[STATS_MONSTERS] = 3;
    st->n[STATS_WALKED] = st->n[STATS_BROKEN] = 5000;
}

static const uint32_t k_counts = (1u << ACHIEVE_EAT) | (1u << ACHIEVE_ANIMAL) |
                                 (1u << ACHIEVE_MONSTER) | (1u << ACHIEVE_WALK) | (1u << ACHIEVE_DIG);

static void frame(bool survival, float dt)
{
    AchieveFrame f = { survival, true, 0.2f, -1 };

    achieve_step(&s_a, &s_st, &f, dt);
}

static void open_world(void)
{
    char path[SAVE_PATH_MAX + 20];

    wipe(ROOT);
    CHECK_EQ_INT(save_root_make(ROOT), 1);
    CHECK_EQ_INT(save_world_open(&s_sw, ROOT, 1, true), 1);
    snprintf(path, sizeof path, "%s/achievements.dat", s_sw.dir);
    remove(path);
    snprintf(path, sizeof path, "%s/stats.dat", s_sw.dir);
    remove(path);
}

static void put_stats(const Stats *st)
{
    char path[SAVE_PATH_MAX + 20];

    save_stats_pack(st, s_buf);
    snprintf(path, sizeof path, "%s/stats.dat", s_sw.dir);
    CHECK_EQ_INT(file_write(path, s_buf, SAVE_STATS_SIZE), 1);
}

/* An old world: counts met, no achievements.dat. */
static void test_old_world(void)
{
    Stats m;

    open_world();
    met(&m);
    put_stats(&m);
    CHECK_EQ_INT(save_stats_read(&s_sw, &s_st), 1);
    CHECK_EQ_INT(save_achieve_load(&s_sw, &s_a), 0);
    frame(true, 0.1f);
    CHECK_EQ_INT(s_a.earned == k_counts, 1); /* all five, marked earned */
    CHECK_EQ_INT(s_a.waiting, 0);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE);
    CHECK_EQ_INT(s_a.chime, 0);
    frame(true, 0.1f);
    frame(true, 5.0f);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE); /* and none on any later frame */
    CHECK_EQ_INT(achieve_count(&s_a), 5);
    /* A goal reached later still shows its banner. */
    CHECK_EQ_INT(achieve_earn(&s_a, ACHIEVE_WOOD), 1);
    frame(true, 0.1f);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_WOOD);
    CHECK_EQ_INT(achieve_chime(&s_a), 1);
    /* Seeded once: a count that was not met then and is now gets its banner. */
    stats_init(&s_st);
    open_world();
    CHECK_EQ_INT(save_achieve_load(&s_sw, &s_a), 0);
    frame(true, 0.1f);
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    s_st.n[STATS_EATEN] = 1;
    frame(true, 0.1f);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_EAT);
    CHECK_EQ_INT(s_a.earned, 1u << ACHIEVE_EAT);
}

/* An old world opened in creative waits for its first survival frame. */
static void test_creative_first(void)
{
    Stats m;

    open_world();
    met(&m);
    put_stats(&m);
    CHECK_EQ_INT(save_stats_read(&s_sw, &s_st), 1);
    CHECK_EQ_INT(save_achieve_load(&s_sw, &s_a), 0);
    frame(false, 0.1f);
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    frame(true, 0.1f);
    CHECK_EQ_INT(s_a.earned == k_counts && s_a.waiting == 0, 1);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE);
}

/* A world with its achievements.dat is not seeded: counts met after it was
 * saved still earn with their banners, as before. */
static void test_with_file(void)
{
    Stats m;
    Achieve saved;
    char path[SAVE_PATH_MAX + 20];

    open_world();
    met(&m);
    put_stats(&m);
    achieve_init(&saved);
    saved.on = true;
    achieve_earn(&saved, ACHIEVE_WOOD);
    save_achieve_pack(&saved, s_buf);
    snprintf(path, sizeof path, "%s/achievements.dat", s_sw.dir);
    CHECK_EQ_INT(file_write(path, s_buf, SAVE_ACHIEVE_SIZE), 1);
    CHECK_EQ_INT(save_stats_read(&s_sw, &s_st), 1);
    CHECK_EQ_INT(save_achieve_load(&s_sw, &s_a), 1);
    CHECK_EQ_INT(s_a.seed, 0);
    CHECK_EQ_INT(s_a.earned, 1u << ACHIEVE_WOOD);
    frame(true, 0.1f);
    CHECK_EQ_INT(s_a.earned == (k_counts | (1u << ACHIEVE_WOOD)), 1);
    CHECK_EQ_INT(s_a.banner == ACHIEVE_EAT, 1); /* the first of them shows */
    CHECK_EQ_INT((int)s_a.waiting, (int)(k_counts & ~(1u << ACHIEVE_EAT)));
    wipe(ROOT);
}

void test_achieve_seed(void)
{
    test_old_world();
    test_creative_first();
    test_with_file();
}
