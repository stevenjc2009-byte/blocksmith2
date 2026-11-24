#include <string.h>

#include "gamemode.h"
#include "test.h"

/* Row 5-01: each world's game mode and death rule. */

static int same_word(const char *got, const char *want)
{
    return got != NULL && strcmp(got, want) == 0;
}

static void test_new(void)
{
    GameRules r;

    CHECK_EQ_INT(GAMEMODE_COUNT, 2);
    CHECK_EQ_INT(DEATH_COUNT, 3);
    memset(&r, 0x5A, sizeof r);
    gamerules_new(&r);
    CHECK_EQ_INT(r.mode, GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(r.death, DEATH_NORMAL);
}

static void test_next(void)
{
    int m, d, k, back_m = 0, back_d = 0, seen_m = 0, seen_d = 0;

    CHECK_EQ_INT(gamemode_next(GAMEMODE_SURVIVAL), GAMEMODE_CREATIVE);
    CHECK_EQ_INT(gamemode_next(GAMEMODE_CREATIVE), GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(death_next(DEATH_NORMAL), DEATH_KEEP_ITEMS);
    CHECK_EQ_INT(death_next(DEATH_KEEP_ITEMS), DEATH_ONE_CHANCE);
    CHECK_EQ_INT(death_next(DEATH_ONE_CHANCE), DEATH_NORMAL);
    /* No such mode or rule: the first. */
    CHECK_EQ_INT(gamemode_next(GAMEMODE_COUNT), GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(gamemode_next((GameMode)200), GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(death_next(DEATH_COUNT), DEATH_NORMAL);
    CHECK_EQ_INT(death_next((DeathRule)200), DEATH_NORMAL);
    /* From each one, every one is passed once and COUNT steps come back. */
    for (m = 0; m < GAMEMODE_COUNT; m++) {
        GameMode at = (GameMode)m;
        int seen = 0;

        for (k = 0; k < GAMEMODE_COUNT; k++) {
            seen |= 1 << at;
            at = gamemode_next(at);
        }
        back_m += at == (GameMode)m;
        seen_m += seen == (1 << GAMEMODE_COUNT) - 1;
    }
    for (d = 0; d < DEATH_COUNT; d++) {
        DeathRule at = (DeathRule)d;
        int seen = 0;

        for (k = 0; k < DEATH_COUNT; k++) {
            seen |= 1 << at;
            at = death_next(at);
        }
        back_d += at == (DeathRule)d;
        seen_d += seen == (1 << DEATH_COUNT) - 1;
    }
    CHECK_EQ_INT(back_m, GAMEMODE_COUNT);
    CHECK_EQ_INT(seen_m, GAMEMODE_COUNT);
    CHECK_EQ_INT(back_d, DEATH_COUNT);
    CHECK_EQ_INT(seen_d, DEATH_COUNT);
}

static void test_words(void)
{
    CHECK_EQ_INT(same_word(gamemode_word(GAMEMODE_SURVIVAL), "SURVIVAL"), 1);
    CHECK_EQ_INT(same_word(gamemode_word(GAMEMODE_CREATIVE), "CREATIVE"), 1);
    CHECK_EQ_INT(same_word(gamemode_word(GAMEMODE_COUNT), "?"), 1);
    CHECK_EQ_INT(same_word(gamemode_word((GameMode)-1), "?"), 1);
    CHECK_EQ_INT(same_word(death_word(DEATH_NORMAL), "NORMAL"), 1);
    CHECK_EQ_INT(same_word(death_word(DEATH_KEEP_ITEMS), "KEEP ITEMS"), 1);
    CHECK_EQ_INT(same_word(death_word(DEATH_ONE_CHANCE), "ONE CHANCE"), 1);
    CHECK_EQ_INT(same_word(death_word(DEATH_COUNT), "?"), 1);
    CHECK_EQ_INT(same_word(death_word((DeathRule)-1), "?"), 1);
}

static void test_settle(void)
{
    int m, d, right = 0;

    for (m = 0; m < GAMEMODE_COUNT; m++)
        for (d = 0; d < DEATH_COUNT; d++) {
            GameRules r;

            r.mode = (GameMode)m;
            r.death = (DeathRule)d;
            gamerules_settle(&r);
            right += r.mode == (GameMode)m &&
                     r.death == (m == GAMEMODE_CREATIVE ? DEATH_NORMAL : (DeathRule)d);
        }
    CHECK_EQ_INT(right, GAMEMODE_COUNT * DEATH_COUNT);
}

void test_gamemode(void)
{
    test_new();
    test_next();
    test_words();
    test_settle();
}
