#include <string.h>

#include "achieve.h"
#include "achieve_draw.h"
#include "block.h"
#include "font.h"
#include "item.h"
#include "test.h"
#include "vehicle.h"

/* Row 7-07: the achievements themselves: earned once each and only while
 * on (a survival world), what each counting goal needs from the stats, a
 * night lived through from dusk to dawn, the banners one at a time for
 * ACHIEVE_BANNER_SECS each with one chime, and names and words the font
 * has that fit the page and the banner. */

static Achieve s_a;
static Stats s_st;

/* A frame of a survival world, the player alive, at time t, riding r. */
static void step_at(float t, bool alive, int riding, float dt)
{
    AchieveFrame f = { true, alive, t, riding };

    achieve_step(&s_a, &s_st, &f, dt);
}

static void fresh(void)
{
    achieve_init(&s_a);
    stats_init(&s_st);
    s_a.on = true;
}

static void test_earn(void)
{
    achieve_init(&s_a);
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE);
    CHECK_EQ_INT(s_a.on, 0);
    CHECK_EQ_INT(achieve_earn(&s_a, ACHIEVE_WOOD), 0); /* off: nothing */
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    s_a.on = true;
    CHECK_EQ_INT(achieve_earn(&s_a, ACHIEVE_WOOD), 1);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_WOOD), 1);
    CHECK_EQ_INT(achieve_earn(&s_a, ACHIEVE_WOOD), 0); /* once */
    CHECK_EQ_INT(achieve_earn(&s_a, ACHIEVE_DIG), 1);
    CHECK_EQ_INT(achieve_count(&s_a), 2);
    CHECK_EQ_INT((int)s_a.earned, (1 << ACHIEVE_WOOD) | (1 << ACHIEVE_DIG));
    CHECK_EQ_INT((int)s_a.waiting, (1 << ACHIEVE_WOOD) | (1 << ACHIEVE_DIG));
    CHECK_EQ_INT(achieve_earn(&s_a, -1) + achieve_earn(&s_a, ACHIEVE_COUNT), 0);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_COUNT) + achieve_has(&s_a, -1), 0);
    CHECK_EQ_INT(achieve_count(&s_a), 2);
    CHECK_EQ_INT(ACHIEVE_COUNT, 25); /* PLAY-10: GIANT SLAYER */
    CHECK_EQ_INT((int)ACHIEVE_ALL, (1 << 25) - 1);
}

static void test_blocks_and_crafts(void)
{
    static const int logs[] = { BLOCK_LOG,        BLOCK_BIRCH_LOG,  BLOCK_SPRUCE_LOG,
                                BLOCK_DARK_OAK_LOG, BLOCK_JUNGLE_LOG, BLOCK_ACACIA_LOG };
    int i;

    for (i = 0; i < 6; i++) {
        fresh();
        achieve_broke(&s_a, logs[i]);
        CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_WOOD), 1);
        CHECK_EQ_INT(achieve_count(&s_a), 1);
    }
    fresh();
    achieve_broke(&s_a, BLOCK_STONE);
    achieve_broke(&s_a, BLOCK_PLANKS);
    achieve_broke(&s_a, BLOCK_OAK_LEAVES);
    achieve_placed(&s_a, BLOCK_DIRT);
    achieve_placed(&s_a, BLOCK_LOG); /* placing a log is not breaking one */
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    achieve_placed(&s_a, BLOCK_TORCH);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_TORCH) && achieve_count(&s_a) == 1, 1);

    fresh();
    achieve_crafted(&s_a, BLOCK_PLANKS);
    achieve_crafted(&s_a, ITEM_STICK);
    achieve_crafted(&s_a, ITEM_WOOD_AXE);
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    achieve_crafted(&s_a, BLOCK_CRAFTING_TABLE);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_TABLE) && achieve_count(&s_a) == 1, 1);
    achieve_crafted(&s_a, ITEM_WOOD_PICKAXE);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_PICKAXE), 1);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_STONE_PICK), 0); /* wood is no upgrade */
    achieve_crafted(&s_a, BLOCK_FURNACE);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_FURNACE), 1);
    fresh();
    achieve_crafted(&s_a, ITEM_STONE_PICKAXE); /* a stone one first: both */
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_PICKAXE) && achieve_has(&s_a, ACHIEVE_STONE_PICK), 1);
    CHECK_EQ_INT(achieve_count(&s_a), 2);
}

static void test_counts(void)
{
    fresh();
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_count(&s_a), 0);
    s_st.n[STATS_EATEN] = 1;
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_EAT) && achieve_count(&s_a) == 1, 1);
    s_st.n[STATS_ANIMALS] = 1;
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_ANIMAL) && !achieve_has(&s_a, ACHIEVE_MONSTER), 1);
    s_st.n[STATS_MONSTERS] = 3;
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_MONSTER), 1);
    /* The page says 1000 of each. */
    CHECK_EQ_INT(ACHIEVE_WALK_BLOCKS == 1000u && ACHIEVE_DIG_BLOCKS == 1000u, 1);
    s_st.n[STATS_WALKED] = ACHIEVE_WALK_BLOCKS - 1;
    s_st.n[STATS_BROKEN] = ACHIEVE_DIG_BLOCKS - 1;
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_WALK) + achieve_has(&s_a, ACHIEVE_DIG), 0);
    s_st.n[STATS_WALKED] = ACHIEVE_WALK_BLOCKS;
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_WALK) && !achieve_has(&s_a, ACHIEVE_DIG), 1);
    s_st.n[STATS_BROKEN] = ACHIEVE_DIG_BLOCKS;
    step_at(0.2f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_DIG), 1);
    CHECK_EQ_INT(achieve_count(&s_a), 5);
    /* Riding: a boat, then a cart. */
    step_at(0.2f, true, VEHICLE_BOAT, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_BOAT) && !achieve_has(&s_a, ACHIEVE_CART), 1);
    step_at(0.2f, true, VEHICLE_CART, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_CART), 1);
    CHECK_EQ_INT(achieve_count(&s_a), 7);
    /* A creative world: off, so nothing at all, whatever the stats. */
    {
        AchieveFrame f = { false, true, 0.2f, VEHICLE_BOAT };

        fresh();
        s_st.n[STATS_EATEN] = s_st.n[STATS_ANIMALS] = s_st.n[STATS_MONSTERS] = 5;
        s_st.n[STATS_WALKED] = s_st.n[STATS_BROKEN] = 5000;
        achieve_step(&s_a, &s_st, &f, 0.1f);
        CHECK_EQ_INT(s_a.on, 0);
        CHECK_EQ_INT(achieve_count(&s_a), 0);
        achieve_broke(&s_a, BLOCK_LOG);
        achieve_placed(&s_a, BLOCK_TORCH);
        achieve_crafted(&s_a, BLOCK_CRAFTING_TABLE);
        CHECK_EQ_INT(achieve_count(&s_a), 0);
        CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE);
    }
}

/* From t0 to t1 (past 1 wraps to the next day), in steps of dt. */
static void run_day(float t0, float t1, float dt, bool alive)
{
    float t;

    for (t = t0; t < t1; t += dt)
        step_at(t >= 1.0f ? t - 1.0f : t, alive, -1, 0.0f);
}

static void test_night(void)
{
    /* Dusk to dawn, alive throughout: earned at sunrise, not before. */
    fresh();
    run_day(0.3f, 0.999f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 0);
    CHECK_EQ_INT(s_a.watching, 1);
    run_day(1.0f, 1.05f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 1);
    CHECK_EQ_INT(achieve_count(&s_a), 1);
    /* A day alone is not a night. */
    fresh();
    run_day(0.0f, 0.5f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 0);
    /* Coming in part way through the night (a world opened at night):
     * that night does not count, the next one does. */
    fresh();
    run_day(0.7f, 1.05f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 0);
    run_day(0.05f, 1.05f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 1);
    /* A death in the night (the stats' count goes up) loses it... */
    fresh();
    run_day(0.4f, 0.8f, 0.01f, true);
    s_st.n[STATS_DEATHS]++;
    run_day(0.8f, 1.05f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 0);
    /* ...as does lying dead; the next night lived through earns it. */
    run_day(0.05f, 0.7f, 0.01f, true);
    run_day(0.7f, 0.75f, 0.01f, false);
    run_day(0.75f, 1.05f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 0);
    run_day(0.05f, 1.05f, 0.01f, true);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 1);
    /* A bed at night jumps to the morning: lived through too. */
    fresh();
    run_day(0.4f, 0.6f, 0.01f, true);
    step_at(0.0f, true, -1, 0.0f);
    CHECK_EQ_INT(achieve_has(&s_a, ACHIEVE_NIGHT), 1);
}

static void test_banner(void)
{
    int k;

    fresh();
    step_at(0.2f, true, -1, 0.1f);
    CHECK_EQ_INT(achieve_chime(&s_a), 0);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE);
    achieve_earn(&s_a, ACHIEVE_SIGN);
    achieve_earn(&s_a, ACHIEVE_TABLE);
    step_at(0.2f, true, -1, 0.1f);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_TABLE); /* the lowest first */
    CHECK_EQ_INT(achieve_chime(&s_a), 1);
    CHECK_EQ_INT(achieve_chime(&s_a), 0); /* once */
    for (k = 0; k < 29; k++) /* 2.9 s on: still up */
        step_at(0.2f, true, -1, 0.1f);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_TABLE);
    CHECK_EQ_INT(achieve_chime(&s_a), 0);
    step_at(0.2f, true, -1, 0.15f); /* 3 s: the next */
    CHECK_EQ_INT(s_a.banner, ACHIEVE_SIGN);
    CHECK_EQ_INT(achieve_chime(&s_a), 1);
    CHECK_NEAR(s_a.banner_left, ACHIEVE_BANNER_SECS, 0.001);
    for (k = 0; k < 31; k++)
        step_at(0.2f, true, -1, 0.1f);
    CHECK_EQ_INT(s_a.banner, ACHIEVE_NONE);
    CHECK_EQ_INT(achieve_chime(&s_a), 0);
    CHECK_EQ_INT((int)s_a.waiting, 0);
    CHECK_EQ_INT(achieve_count(&s_a), 2); /* still earned */
}

/* Only letters, digits, spaces and '-' (the font's), not empty. */
static int font_word(const char *s)
{
    if (*s == '\0')
        return 0;
    for (; *s; s++)
        if (!((*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == ' ' || *s == '-'))
            return 0;
    return 1;
}

static void test_words(void)
{
    char text[ACHIEVE_TEXT];
    int g, bad = 0;

    for (g = 0; g < ACHIEVE_COUNT; g++) {
        const char *n = achieve_name(g), *h = achieve_how(g);

        bad += !font_word(n) || !font_word(h);
        bad += ACHIEVE_NAME_X + font_text_width(n, 1) > ACHIEVE_HOW_X - 4; /* the page */
        bad += ACHIEVE_HOW_X + font_text_width(h, 1) > 320 - 2;
        bad += font_text_width(n, 2) + 2 * ACHIEVE_BANNER_PAD > 400; /* the banner */
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(strcmp(achieve_name(ACHIEVE_WOOD), "GETTING WOOD"), 0);
    CHECK_EQ_INT(strcmp(achieve_how(ACHIEVE_WALK), "WALK 1000 BLOCKS"), 0);
    CHECK_EQ_INT(strcmp(achieve_name(ACHIEVE_COUNT), "") + strcmp(achieve_how(-1), ""), 0);
    /* No two goals share a name. */
    for (g = 1; g < ACHIEVE_COUNT; g++) {
        int k;

        for (k = 0; k < g; k++)
            bad += strcmp(achieve_name(g), achieve_name(k)) == 0;
    }
    CHECK_EQ_INT(bad, 0);
    fresh();
    achieve_count_text(&s_a, text);
    CHECK_EQ_INT(strcmp(text, "0 OF 25"), 0);
    for (g = 0; g < 7; g++)
        achieve_earn(&s_a, g * 2);
    achieve_count_text(&s_a, text);
    CHECK_EQ_INT(strcmp(text, "7 OF 25"), 0);
    s_a.earned = ACHIEVE_ALL;
    achieve_count_text(&s_a, text);
    CHECK_EQ_INT(strcmp(text, "25 OF 25"), 0);
}

void test_achieve(void)
{
    test_earn();
    test_blocks_and_crafts();
    test_counts();
    test_night();
    test_banner();
    test_words();
}
