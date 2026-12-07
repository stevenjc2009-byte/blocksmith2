#include <stdint.h>
#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "achieve.h"
#include "achieve_draw.h"
#include "bag.h"
#include "block.h"
#include "chunk.h"
#include "farm.h"
#include "furnace.h"
#include "hotbar.h"
#include "item.h"
#include "mech.h"
#include "save_achieve.h"
#include "save_internal.h"
#include "save_stats.h"
#include "settings.h"
#include "sky.h"
#include "stats.h"
#include "survival.h"
#include "terrain.h"
#include "trade.h"
#include "vill.h"
#include "world.h"

/* MECH-24 and MECH-26: eight more counters (deepest, highest, jumps, damage,
 * fish, crops, trades, cooked) and six more goals (stats.h, achieve.h), the
 * old ten-stat and eighteen-goal files still read, and the settings pages
 * turn over (settings_turn()). The fish, enchant and underworld hooks live in
 * 3DS-only files and are not covered here. */

static const GameRules k_surv = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_crea = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static uint32_t live(int which)
{
    return stats_live()->n[which];
}

static void fresh(void)
{
    stats_init(stats_live());
}

static void test_height(void)
{
    Stats st;

    stats_init(&st);
    stats_height(&st, 0.5f); /* floor 0: no height, a depth of the whole sea level */
    CHECK_EQ_INT((int)st.n[STATS_HIGHEST], 0);
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], TERRAIN_SEA);
    stats_init(&st);
    stats_height(&st, 64.9f);
    CHECK_EQ_INT((int)st.n[STATS_HIGHEST], 64);
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], 0);
    stats_height(&st, 80.0f);
    CHECK_EQ_INT((int)st.n[STATS_HIGHEST], 80);
    stats_height(&st, 70.0f); /* a most, not the last */
    CHECK_EQ_INT((int)st.n[STATS_HIGHEST], 80);
    stats_height(&st, (float)TERRAIN_SEA); /* sea level: no depth */
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], 0);
    stats_height(&st, (float)TERRAIN_SEA - 0.5f); /* floors to one down */
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], 1);
    stats_height(&st, 40.0f);
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], TERRAIN_SEA - 40);
    stats_height(&st, 50.0f);
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], TERRAIN_SEA - 40);
    stats_height(&st, -5.5f); /* below zero: floors to -6 */
    CHECK_EQ_INT((int)st.n[STATS_DEEPEST], TERRAIN_SEA + 6);
    CHECK_EQ_INT((int)st.n[STATS_HIGHEST], 80);
    /* The game's own counts the same way. */
    fresh();
    stats_altitude(90.0f);
    CHECK_EQ_INT((int)live(STATS_HIGHEST), 90);
    stats_altitude(30.0f);
    CHECK_EQ_INT((int)live(STATS_DEEPEST), TERRAIN_SEA - 30);
}

static void test_jump(void)
{
    Mech m;
    Survival s;

    fresh();
    mech_init(&m);
    survival_init(&s, 64.0f);
    mech_frame(&m, &s, &k_surv, 0.0f, true, false, 0.05f);
    CHECK_EQ_INT((int)live(STATS_JUMPS), 0);
    mech_frame(&m, &s, &k_surv, 8.0f, false, false, 0.05f); /* off the ground, rising */
    CHECK_EQ_INT((int)live(STATS_JUMPS), 1);
    mech_frame(&m, &s, &k_surv, 4.0f, false, false, 0.05f); /* still rising: the same jump */
    mech_frame(&m, &s, &k_surv, -2.0f, false, false, 0.05f);
    CHECK_EQ_INT((int)live(STATS_JUMPS), 1);
    mech_frame(&m, &s, &k_surv, 0.0f, true, false, 0.05f); /* landed */
    mech_frame(&m, &s, &k_surv, -1.0f, false, false, 0.05f); /* walked off an edge: no jump */
    CHECK_EQ_INT((int)live(STATS_JUMPS), 1);
    mech_frame(&m, &s, &k_surv, 0.0f, true, false, 0.05f);
    mech_frame(&m, &s, &k_surv, 8.0f, false, false, 0.05f); /* a second jump */
    CHECK_EQ_INT((int)live(STATS_JUMPS), 2);
}

static void test_damage(void)
{
    Survival s;

    fresh();
    survival_init(&s, 64.0f);
    survival_hurt(&s, &k_surv, 3);
    CHECK_EQ_INT((int)live(STATS_DAMAGE), 3);
    survival_hurt(&s, &k_surv, 0);
    survival_hurt(&s, &k_crea, 5); /* creative takes none */
    CHECK_EQ_INT((int)live(STATS_DAMAGE), 3);
    survival_hurt(&s, &k_surv, 40); /* only the health there was: 17 more */
    CHECK_EQ_INT((int)live(STATS_DAMAGE), SURVIVAL_MAX);
    survival_hurt(&s, &k_surv, 2); /* already dead */
    CHECK_EQ_INT((int)live(STATS_DAMAGE), SURVIVAL_MAX);
    /* A fall of 4 blocks: whatever it took off. */
    fresh();
    survival_init(&s, 68.0f);
    survival_step(&s, &k_surv, 64.0f, true, false, 0.0f);
    CHECK_EQ_INT(s.health < SURVIVAL_MAX && s.health > 0, 1);
    CHECK_EQ_INT((int)live(STATS_DAMAGE), SURVIVAL_MAX - s.health);
    /* A fatal fall: no more than the health it had. */
    fresh();
    survival_init(&s, 154.0f);
    survival_step(&s, &k_surv, 64.0f, true, false, 0.0f);
    CHECK_EQ_INT(survival_dead(&s), 1);
    CHECK_EQ_INT((int)live(STATS_DAMAGE), SURVIVAL_MAX);
    /* Starving takes health down to 1, a half each tick. */
    fresh();
    survival_init(&s, 64.0f);
    s.food = 0;
    survival_step(&s, &k_surv, 64.0f, true, false, 10000.0f);
    CHECK_EQ_INT(s.health, 1);
    CHECK_EQ_INT((int)live(STATS_DAMAGE), SURVIVAL_MAX - 1);
}

static void test_cooked(void)
{
    Box b;
    int k;

    fresh();
    memset(&b, 0, sizeof b);
    b.block[FURNACE_IN] = ITEM_RAW_PORK;
    b.count[FURNACE_IN] = 3;
    b.block[FURNACE_FUEL] = ITEM_COAL;
    b.count[FURNACE_FUEL] = 1;
    for (k = 0; k < 100; k++) /* long enough for three, no more to cook after */
        furnace_step(&b, 1000);
    CHECK_EQ_INT(b.count[FURNACE_OUT], 3);
    CHECK_EQ_INT((int)live(STATS_COOKED), 3);
}

static Hotbar s_hb;
static Bag s_bag;

static void kit(void)
{
    int i;

    memset(&s_hb, 0, sizeof s_hb);
    bag_init(&s_bag);
    for (i = 0; i < HOTBAR_SLOTS; i++)
        s_hb.block[i] = BLOCK_AIR;
    for (i = 0; i < BAG_SLOTS; i++)
        s_bag.block[i] = BLOCK_AIR;
}

static void test_trades(void)
{
    int n, i;
    const TradeOffer *o = trade_offers(VILL_GROWER, &n);

    CHECK_EQ_INT(n > 0, 1);
    fresh();
    kit();
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, &o[0]), TRADE_SHORT); /* nothing to give */
    CHECK_EQ_INT((int)live(STATS_TRADES), 0);
    s_hb.block[0] = o[0].cost;
    s_hb.count[0] = o[0].cost_n;
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, &o[0]), TRADE_DONE);
    CHECK_EQ_INT((int)live(STATS_TRADES), 1);
    /* Creative: held once, nothing used, and it counts. */
    kit();
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, &o[0]), TRADE_SHORT);
    CHECK_EQ_INT((int)live(STATS_TRADES), 1);
    s_hb.block[0] = o[0].cost;
    s_hb.count[0] = 1;
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, &o[0]), TRADE_DONE);
    CHECK_EQ_INT((int)live(STATS_TRADES), 2);
    /* No room for the goods: nothing done, nothing counted, either mode. */
    CHECK_EQ_INT(o[0].goods != BLOCK_STONE && o[0].goods != o[0].cost, 1);
    kit();
    for (i = 0; i < HOTBAR_SLOTS; i++) {
        s_hb.block[i] = BLOCK_STONE;
        s_hb.count[i] = 1;
    }
    for (i = 0; i < BAG_SLOTS; i++) {
        s_bag.block[i] = BLOCK_STONE;
        s_bag.count[i] = 1;
    }
    s_hb.block[0] = o[0].cost;
    s_hb.count[0] = o[0].cost_n + 1; /* some cost left over, so its slot stays taken */
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, &o[0]), TRADE_FULL);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, &o[0]), TRADE_FULL);
    CHECK_EQ_INT((int)live(STATS_TRADES), 2);
}

#define L 64
#define N 8

static World s_w;

static void test_crops(void)
{
    FarmClock f;
    int k, at[3], x, z, ripe;

    fresh();
    test_world_cleared(&s_w);
    for (z = -4; z < -4 + N; z++)
        for (x = -4; x < -4 + N; x++) {
            world_set(&s_w, x, L, z, BLOCK_FARMLAND);
            world_set(&s_w, x, L + 1, z, BLOCK_WHEAT);
        }
    farm_clock_init(&f, 777);
    f.rain = true;
    for (k = 0; k < (int)(FARM_STAGE_SECONDS * 30.0f * 8.0f); k++)
        farm_grow(&f, &s_w, 0, 0, 1.0f / 30.0f, at);
    ripe = 0;
    for (z = -4; z < -4 + N; z++)
        for (x = -4; x < -4 + N; x++)
            ripe += world_get(&s_w, x, L + 1, z) == BLOCK_WHEAT_RIPE;
    CHECK_EQ_INT(ripe > 0, 1);
    CHECK_EQ_INT((int)live(STATS_CROPS), ripe); /* each counted once, as it ripened */
    for (k = 0; k < (int)(FARM_STAGE_SECONDS * 30.0f); k++) /* ripe stays ripe: no recount */
        farm_grow(&f, &s_w, 0, 0, 1.0f / 30.0f, at);
    CHECK_EQ_INT((int)live(STATS_CROPS), ripe);
}

static void test_goals(void)
{
    Achieve a;
    Stats st;
    AchieveFrame fr = { true, true, 0.2f, -1 };

    achieve_init(&a);
    stats_init(&st);
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT((int)(a.earned & ((1u << ACHIEVE_FISH) | (1u << ACHIEVE_TRADE) | (1u << ACHIEVE_COOKER) |
                                   (1u << ACHIEVE_DAYS))), 0);
    st.n[STATS_FISH] = 1;
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_FISH), 1);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_TRADE) + achieve_has(&a, ACHIEVE_COOKER), 0);
    st.n[STATS_TRADES] = 1;
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_TRADE), 1);
    st.n[STATS_COOKED] = ACHIEVE_COOK_ITEMS - 1u;
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_COOKER), 0);
    st.n[STATS_COOKED] = ACHIEVE_COOK_ITEMS;
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_COOKER), 1);
    st.n[STATS_TIME] = (uint32_t)(ACHIEVE_DAYS_N * SKY_DAY_SECONDS) - 1u;
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_DAYS), 0);
    st.n[STATS_TIME] = (uint32_t)(ACHIEVE_DAYS_N * SKY_DAY_SECONDS);
    achieve_step(&a, &st, &fr, 0.1f);
    CHECK_EQ_INT(achieve_has(&a, ACHIEVE_DAYS), 1);
    /* The six new goals have names, hows and a place in the mask. */
    CHECK_EQ_INT(ACHIEVE_COUNT_V2 - ACHIEVE_COUNT_V1, 6);
    CHECK_EQ_INT(ACHIEVE_ENCHANT, ACHIEVE_COUNT_V1);
    CHECK_EQ_INT(achieve_name(ACHIEVE_DAYS)[0] != '\0' && achieve_how(ACHIEVE_DAYS)[0] != '\0', 1);
}

static void seal_stats(uint8_t *b, long size, uint32_t count, uint32_t base)
{
    uint32_t i;

    memset(b, 0, (size_t)size);
    put32(b + 8, count);
    for (i = 0; i < count; i++)
        put32(b + 12 + 4 * i, base + i);
    seal_as(b, (size_t)size, "BS2T", 1u);
}

static void seal_goals(uint8_t *b, uint32_t count, uint32_t mask)
{
    memset(b, 0, SAVE_ACHIEVE_SIZE);
    put32(b + 8, count);
    put32(b + 12, mask);
    seal_as(b, SAVE_ACHIEVE_SIZE, "BS2G", 1u);
}

static void test_old_files(void)
{
    uint8_t old[SAVE_STATS_SIZE_V1], cur[SAVE_STATS_SIZE], g[SAVE_ACHIEVE_SIZE];
    Stats st;
    Achieve a;
    int i;

    /* The ten-stat file: read, the new eight 0. */
    seal_stats(old, SAVE_STATS_SIZE_V1, STATS_COUNT_V1, 100u);
    CHECK_EQ_INT(save_stats_ok(old, SAVE_STATS_SIZE_V1), 1);
    st.n[STATS_COOKED] = 9u;
    CHECK_EQ_INT(save_stats_unpack(old, SAVE_STATS_SIZE_V1, &st), 1);
    for (i = 0; i < STATS_COUNT_V1; i++)
        CHECK_EQ_INT((int)st.n[i], 100 + i);
    for (i = STATS_COUNT_V1; i < STATS_COUNT; i++)
        CHECK_EQ_INT((int)st.n[i], 0);
    /* The new file reads whole. */
    seal_stats(cur, SAVE_STATS_SIZE, STATS_COUNT, 5u);
    CHECK_EQ_INT(save_stats_unpack(cur, SAVE_STATS_SIZE, &st), 1);
    CHECK_EQ_INT((int)st.n[STATS_COOKED], 5 + STATS_COOKED);
    /* A size and a count that do not agree is no file. */
    seal_stats(cur, SAVE_STATS_SIZE, STATS_COUNT_V1, 5u);
    CHECK_EQ_INT(save_stats_ok(cur, SAVE_STATS_SIZE), 0);
    seal_stats(old, SAVE_STATS_SIZE_V1, STATS_COUNT, 5u);
    CHECK_EQ_INT(save_stats_ok(old, SAVE_STATS_SIZE_V1), 0);
    CHECK_EQ_INT(save_stats_ok(cur, SAVE_STATS_SIZE_V1 + 4), 0);
    /* A whole ten-stat file inside a longer one is not the file either. */
    seal_stats(old, SAVE_STATS_SIZE_V1, STATS_COUNT_V1, 5u);
    memset(cur, 0, sizeof cur);
    memcpy(cur, old, sizeof old);
    CHECK_EQ_INT(save_stats_ok(cur, SAVE_STATS_SIZE), 0);
    CHECK_EQ_INT(save_stats_ok(cur, SAVE_STATS_SIZE_V1 + 4), 0);
    CHECK_EQ_INT(save_stats_ok(cur, SAVE_STATS_SIZE_V1), 1);
    /* Goals: the eighteen-goal file reads, but no bit past its eighteen. */
    seal_goals(g, ACHIEVE_COUNT_V1, 1u << (ACHIEVE_COUNT_V1 - 1));
    CHECK_EQ_INT(save_achieve_unpack(g, SAVE_ACHIEVE_SIZE, &a), 1);
    CHECK_EQ_INT(a.earned == 1u << (ACHIEVE_COUNT_V1 - 1), 1);
    seal_goals(g, ACHIEVE_COUNT_V1, 1u << ACHIEVE_COUNT_V1);
    CHECK_EQ_INT(save_achieve_ok(g, SAVE_ACHIEVE_SIZE), 0);
    seal_goals(g, ACHIEVE_COUNT, 1u << (ACHIEVE_COUNT - 1));
    CHECK_EQ_INT(save_achieve_ok(g, SAVE_ACHIEVE_SIZE), 1);
    seal_goals(g, ACHIEVE_COUNT, 1u << ACHIEVE_COUNT);
    CHECK_EQ_INT(save_achieve_ok(g, SAVE_ACHIEVE_SIZE), 0);
    seal_goals(g, ACHIEVE_COUNT_V1 + 2, 1u);
    CHECK_EQ_INT(save_achieve_ok(g, SAVE_ACHIEVE_SIZE), 0);
    seal_goals(g, 0, 0u);
    CHECK_EQ_INT(save_achieve_ok(g, SAVE_ACHIEVE_SIZE), 0);
}

static void test_turn(void)
{
    Settings s;

    settings_init(&s);
    CHECK_EQ_INT(s.more, 0);
    s.stats_page = true;
    settings_turn(&s); /* more stats */
    CHECK_EQ_INT(s.more && !s.goals, 1);
    settings_turn(&s); /* achievements */
    CHECK_EQ_INT(!s.more && s.goals, 1);
    settings_turn(&s); /* more achievements */
    CHECK_EQ_INT(s.more && s.goals, 1);
    settings_turn(&s); /* round to the stats */
    CHECK_EQ_INT(!s.more && !s.goals, 1);
    s.more = true;
    settings_toggle(&s); /* the screen shut: back on the first page */
    CHECK_EQ_INT(s.more, 0);
    settings_init(&s);
    settings_toggle(&s);
    s.row = SETTINGS_STATS;
    s.more = true;
    s.goals = true;
    settings_press(&s); /* opened again: the first stats */
    CHECK_EQ_INT(s.stats_page && !s.more && !s.goals, 1);
    CHECK_EQ_INT(SETTINGS_STATS_PER_PAGE * 2 >= STATS_COUNT && ACHIEVE_COUNT <= 2 * ACHIEVE_PER_PAGE, 1); /* PLAY-10: 13 a page */
}

void test_mech_stats(void)
{
    test_height();
    test_jump();
    test_damage();
    test_cooked();
    test_trades();
    test_crops();
    test_goals();
    test_old_files();
    test_turn();
    fresh();
    achieve_init(achieve_live());
}
