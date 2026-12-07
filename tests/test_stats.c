#include <stdint.h>
#include <string.h>

#include "stats.h"
#include "test.h"

/* Row 7-06: the world's stats (stats.c): counts that stop at the top,
 * time and distance kept part-way until a whole one is reached, a jump of
 * more than STATS_JUMP_MAX blocks in one frame left out, riding apart from
 * walking, and the words the stats page shows. */

static int text_is(const char *text, const char *want)
{
    return strcmp(text, want) == 0;
}

static void test_add(void)
{
    Stats st;
    int i;

    stats_init(&st);
    for (i = 0; i < STATS_COUNT; i++)
        CHECK_EQ_INT((int)st.n[i], 0);
    stats_add(&st, STATS_PLACED, 3);
    stats_add(&st, STATS_PLACED, 4);
    CHECK_EQ_INT((int)st.n[STATS_PLACED], 7);
    CHECK_EQ_INT((int)st.n[STATS_BROKEN], 0); /* only its own */
    /* At the top it stays there, never wrapping round to 0. */
    st.n[STATS_DEATHS] = UINT32_MAX - 1u;
    stats_add(&st, STATS_DEATHS, 1);
    CHECK_EQ_INT(st.n[STATS_DEATHS] == UINT32_MAX, 1);
    stats_add(&st, STATS_DEATHS, 1);
    CHECK_EQ_INT(st.n[STATS_DEATHS] == UINT32_MAX, 1);
    st.n[STATS_EATEN] = UINT32_MAX - 2u;
    stats_add(&st, STATS_EATEN, 5);
    CHECK_EQ_INT(st.n[STATS_EATEN] == UINT32_MAX, 1);
    st.n[STATS_CRAFTED] = 10;
    stats_add(&st, STATS_CRAFTED, UINT32_MAX);
    CHECK_EQ_INT(st.n[STATS_CRAFTED] == UINT32_MAX, 1);
    st.n[STATS_ANIMALS] = UINT32_MAX - 5u;
    stats_add(&st, STATS_ANIMALS, 5); /* exactly to the top */
    CHECK_EQ_INT(st.n[STATS_ANIMALS] == UINT32_MAX, 1);
    /* No such stat: nothing changes. */
    memset(&st, 0, sizeof st);
    stats_add(&st, -1, 9);
    stats_add(&st, STATS_COUNT, 9);
    for (i = 0; i < STATS_COUNT; i++)
        CHECK_EQ_INT((int)st.n[i], 0);
}

static void test_time(void)
{
    Stats st;
    int i;

    stats_init(&st);
    for (i = 0; i < 10; i++)
        stats_time(&st, 0.25f);
    CHECK_EQ_INT((int)st.n[STATS_TIME], 2); /* 2.5 s: 2 whole, half kept */
    CHECK_NEAR(st.secs, 0.5f, 0.0001f);
    stats_time(&st, 0.5f);
    CHECK_EQ_INT((int)st.n[STATS_TIME], 3);
    CHECK_NEAR(st.secs, 0.0f, 0.0001f);
    stats_time(&st, 2.75f);
    CHECK_EQ_INT((int)st.n[STATS_TIME], 5);
    CHECK_NEAR(st.secs, 0.75f, 0.0001f);
    /* No time, or time going back: nothing. */
    stats_time(&st, 0.0f);
    stats_time(&st, -4.0f);
    CHECK_EQ_INT((int)st.n[STATS_TIME], 5);
    CHECK_NEAR(st.secs, 0.75f, 0.0001f);
    /* A minute of 30 fps frames comes to 60 s, give or take float rounding. */
    stats_init(&st);
    for (i = 0; i < 1800; i++)
        stats_time(&st, 1.0f / 30.0f);
    CHECK_EQ_INT(st.n[STATS_TIME] >= 59 && st.n[STATS_TIME] <= 60, 1);
}

static void test_move(void)
{
    Stats st;
    int i;

    stats_init(&st);
    /* The first place is only where it starts. */
    stats_move(&st, 100.0f, -50.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 0);
    CHECK_EQ_INT(st.placed, 1);
    /* 7 steps of half a block: 3 whole, half kept. */
    for (i = 1; i <= 7; i++)
        stats_move(&st, 100.0f + 0.5f * (float)i, -50.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 3);
    CHECK_NEAR(st.walk, 0.5f, 0.0001f);
    CHECK_EQ_INT((int)st.n[STATS_RODE], 0);
    /* Diagonal: 3, 4 makes 5. */
    stats_move(&st, 103.5f + 3.0f, -50.0f + 4.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 8);
    CHECK_NEAR(st.walk, 0.5f, 0.0001f);
    /* A jump of 20 blocks in a frame (a respawn, a teleport) is left out,
     * but the count goes on from where it landed. */
    stats_move(&st, 126.5f, -46.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 8);
    CHECK_NEAR(st.x, 126.5f, 0.0001f);
    stats_move(&st, 127.0f, -46.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 9);
    /* Exactly STATS_JUMP_MAX counts, just over does not. */
    stats_move(&st, 127.0f, -46.0f + STATS_JUMP_MAX, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 17);
    stats_move(&st, 127.0f, -46.0f + STATS_JUMP_MAX + STATS_JUMP_MAX + 0.01f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 17);
    /* Riding goes to RODE, its own part-way kept apart. */
    stats_init(&st);
    stats_move(&st, 0.0f, 0.0f, false);
    stats_move(&st, 0.75f, 0.0f, true);
    stats_move(&st, 1.5f, 0.0f, true);
    CHECK_EQ_INT((int)st.n[STATS_RODE], 1);
    CHECK_NEAR(st.ride, 0.5f, 0.0001f);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 0);
    CHECK_NEAR(st.walk, 0.0f, 0.0001f);
    stats_move(&st, 2.0f, 0.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 0);
    CHECK_NEAR(st.walk, 0.5f, 0.0001f);
    CHECK_NEAR(st.ride, 0.5f, 0.0001f);
    stats_move(&st, 2.5f, 0.0f, true);
    CHECK_EQ_INT((int)st.n[STATS_RODE], 2);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 0);
    /* Standing still adds nothing; placed = false starts afresh (respawn). */
    stats_move(&st, 2.5f, 0.0f, false);
    CHECK_EQ_INT((int)(st.n[STATS_WALKED] + st.n[STATS_RODE]), 2);
    st.placed = false;
    stats_move(&st, 4.0f, 0.0f, false);
    CHECK_EQ_INT((int)st.n[STATS_WALKED], 0);
    CHECK_NEAR(st.walk, 0.5f, 0.0001f);
    /* Walking stops at the top too. */
    st.n[STATS_WALKED] = UINT32_MAX;
    stats_move(&st, 7.0f, 0.0f, false);
    CHECK_EQ_INT(st.n[STATS_WALKED] == UINT32_MAX, 1);
}

static void test_live(void)
{
    Stats *st = stats_live();

    CHECK_EQ_INT(st == stats_live(), 1);
    stats_init(st);
    stats_bump(STATS_BROKEN, 2);
    stats_bump(STATS_BROKEN, 1);
    CHECK_EQ_INT((int)st->n[STATS_BROKEN], 3);
    stats_bump(99, 1); /* nothing */
    /* A frame: its time, and where the player is. */
    stats_frame(0.5f, 10.0f, 10.0f, false);
    stats_frame(0.5f, 12.0f, 10.0f, false);
    stats_frame(0.5f, 12.0f, 13.0f, true);
    CHECK_EQ_INT((int)st->n[STATS_TIME], 1);
    CHECK_EQ_INT((int)st->n[STATS_WALKED], 2);
    CHECK_EQ_INT((int)st->n[STATS_RODE], 3);
    stats_init(st);
}

static void test_names(void)
{
    static const char *const want[STATS_COUNT] = {
        "TIME PLAYED",   "WALKED",     "RODE",           "BLOCKS BROKEN",   "BLOCKS PLACED",
        "ITEMS CRAFTED", "FOOD EATEN", "ANIMALS KILLED", "MONSTERS KILLED", "DEATHS",
        "DEEPEST DEPTH", "HIGHEST POINT", "JUMPS", "DAMAGE TAKEN", "FISH CAUGHT",
        "CROPS GROWN",   "TRADES MADE", "ITEMS COOKED",
    };
    int i;

    CHECK_EQ_INT(STATS_COUNT, 18); /* MECH-24: eight more, after the old ten */
    CHECK_EQ_INT(STATS_DEATHS, 9);
    for (i = 0; i < STATS_COUNT; i++)
        CHECK_EQ_INT(text_is(stats_name(i), want[i]), 1);
    CHECK_EQ_INT(text_is(stats_name(-1), ""), 1);
    CHECK_EQ_INT(text_is(stats_name(STATS_COUNT), ""), 1);
}

static void test_time_text(void)
{
    char t[STATS_TEXT];

    stats_time_text(0, t);
    CHECK_EQ_INT(text_is(t, "0M 00S"), 1);
    stats_time_text(9, t);
    CHECK_EQ_INT(text_is(t, "0M 09S"), 1);
    stats_time_text(309, t);
    CHECK_EQ_INT(text_is(t, "5M 09S"), 1);
    stats_time_text(3599, t);
    CHECK_EQ_INT(text_is(t, "59M 59S"), 1);
    stats_time_text(3600, t);
    CHECK_EQ_INT(text_is(t, "1H 00M"), 1);
    stats_time_text(3600 + 5 * 60 + 59, t); /* seconds dropped, not rounded */
    CHECK_EQ_INT(text_is(t, "1H 05M"), 1);
    stats_time_text(36000 + 42 * 60, t);
    CHECK_EQ_INT(text_is(t, "10H 42M"), 1);
    stats_time_text(999u * 3600u + 59u * 60u + 59u, t);
    CHECK_EQ_INT(text_is(t, "999H 59M"), 1);
    stats_time_text(1000u * 3600u, t);
    CHECK_EQ_INT(text_is(t, "1000H"), 1);
    stats_time_text(1234u * 3600u + 3599u, t);
    CHECK_EQ_INT(text_is(t, "1234H"), 1);
    stats_time_text(UINT32_MAX, t);
    CHECK_EQ_INT(text_is(t, "1193046H"), 1);
    CHECK_EQ_INT((int)strlen(t) < STATS_TEXT, 1);
}

static void test_number_text(void)
{
    char t[STATS_TEXT];

    stats_number_text(0, t);
    CHECK_EQ_INT(text_is(t, "0"), 1);
    stats_number_text(7, t);
    CHECK_EQ_INT(text_is(t, "7"), 1);
    stats_number_text(1050, t);
    CHECK_EQ_INT(text_is(t, "1050"), 1);
    stats_number_text(9999999, t); /* the widest shown whole */
    CHECK_EQ_INT(text_is(t, "9999999"), 1);
    stats_number_text(10000000, t);
    CHECK_EQ_INT(text_is(t, "10000K"), 1);
    stats_number_text(12345678, t); /* cut down, not rounded */
    CHECK_EQ_INT(text_is(t, "12345K"), 1);
    stats_number_text(999999999, t);
    CHECK_EQ_INT(text_is(t, "999999K"), 1);
    stats_number_text(1000000000, t);
    CHECK_EQ_INT(text_is(t, "1000M"), 1);
    stats_number_text(UINT32_MAX, t);
    CHECK_EQ_INT(text_is(t, "4294M"), 1);
}

static void test_value_text(void)
{
    Stats st;
    char t[STATS_TEXT];

    stats_init(&st);
    st.n[STATS_TIME] = 125;
    st.n[STATS_WALKED] = 125;
    st.n[STATS_DEATHS] = 20000000;
    stats_value_text(&st, STATS_TIME, t);
    CHECK_EQ_INT(text_is(t, "2M 05S"), 1); /* time as time */
    stats_value_text(&st, STATS_WALKED, t);
    CHECK_EQ_INT(text_is(t, "125"), 1); /* the rest as numbers */
    stats_value_text(&st, STATS_DEATHS, t);
    CHECK_EQ_INT(text_is(t, "20000K"), 1);
    stats_value_text(&st, STATS_RODE, t);
    CHECK_EQ_INT(text_is(t, "0"), 1);
    strcpy(t, "X");
    stats_value_text(&st, -1, t);
    CHECK_EQ_INT(text_is(t, ""), 1);
    strcpy(t, "X");
    stats_value_text(&st, STATS_COUNT, t);
    CHECK_EQ_INT(text_is(t, ""), 1);
}

void test_stats(void)
{
    test_add();
    test_time();
    test_move();
    test_live();
    test_names();
    test_time_text();
    test_number_text();
    test_value_text();
}
