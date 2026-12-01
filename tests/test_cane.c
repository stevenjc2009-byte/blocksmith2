#include <string.h>

#include "block.h"
#include "cane.h"
#include "dropped.h"
#include "farm.h"
#include "gamemode.h"
#include "place.h"
#include "player.h"
#include "test.h"
#include "use.h"
#include "world.h"

/* itm- group: sugar cane (cane.h), as Minecraft's. It goes on grass, dirt
 * or sand with water beside that ground, or on cane; aimed at, it stays
 * (not a plant a block takes the place of); breaking a piece breaks every
 * piece above, each dropping itself; it grows a piece at a time on the
 * farm clock up to three. */

#define L 64 /* the ground's top */

static World s_w;
static Dropped s_d;
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };
static const Player k_away = { 10.5f, (float)(L + 1), 10.5f, 0.0f, false };

/* Put cane (on hit's top) by place_block(); true if it went. */
static bool put(int x, int y, int z, int b)
{
    RayHit hit = { x, y, z, FACE_POS_Y, 1.0f };
    int px, py, pz;

    return place_block(&s_w, &k_away, &hit, b, &px, &py, &pz) && px == x && py == y + 1 && pz == z;
}

static void check_soil(void)
{
    static const int good[3] = { BLOCK_GRASS, BLOCK_DIRT, BLOCK_SAND };
    int i;

    test_world_cleared(&s_w);
    for (i = 0; i < 3; i++) {
        world_set(&s_w, 0, L, 0, good[i]);
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0); /* no water */
        world_set(&s_w, 1, L, 1, BLOCK_WATER);
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0); /* only a corner's */
        world_set(&s_w, 0, L + 1, 1, BLOCK_WATER);
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0); /* beside the cane, not the ground */
        world_set(&s_w, 0, L, -1, BLOCK_WATER);
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 1);
        world_set(&s_w, 0, L, -1, BLOCK_AIR);
        world_set(&s_w, -1, L, 0, BLOCK_FLOW_3); /* flowing water counts */
        CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 1);
        world_set(&s_w, -1, L, 0, BLOCK_AIR);
        world_set(&s_w, 1, L, 1, BLOCK_AIR);
        world_set(&s_w, 0, L + 1, 1, BLOCK_AIR);
    }
    world_set(&s_w, 1, L, 0, BLOCK_WATER);
    world_set(&s_w, 0, L, 0, BLOCK_STONE);
    CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0);
    world_set(&s_w, 0, L, 0, BLOCK_GRAVEL);
    CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0);
    world_set(&s_w, 0, L, 0, BLOCK_FARMLAND);
    CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 0);
    world_set(&s_w, 0, L, 0, BLOCK_SUGAR_CANE); /* on cane: no water needed */
    world_set(&s_w, 1, L, 0, BLOCK_AIR);
    CHECK_EQ_INT(cane_soil_ok(&s_w, 0, L + 1, 0), 1);
}

static void check_place(void)
{
    RayHit hit = { 0, L + 1, 0, FACE_POS_X, 1.0f };
    int px, py, pz;

    test_world_cleared(&s_w);
    world_set(&s_w, 0, L, 0, BLOCK_GRASS);
    world_set(&s_w, 3, L, 0, BLOCK_SAND);
    CHECK_EQ_INT(put(0, L, 0, BLOCK_SUGAR_CANE), 0); /* dry */
    world_set(&s_w, 0, L, 1, BLOCK_WATER);
    CHECK_EQ_INT(put(0, L, 0, BLOCK_SUGAR_CANE), 1);
    CHECK_EQ_INT(put(0, L + 1, 0, BLOCK_SUGAR_CANE), 1); /* on cane */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 2, 0), BLOCK_SUGAR_CANE);
    CHECK_EQ_INT(put(3, L, 0, BLOCK_SUGAR_CANE), 0); /* dry sand */
    world_set(&s_w, 3, L, 0, BLOCK_STONE);
    world_set(&s_w, 4, L, 0, BLOCK_WATER);
    CHECK_EQ_INT(put(3, L, 0, BLOCK_SUGAR_CANE), 0); /* stone */
    /* Aimed at, cane stays: the block goes beside it. */
    CHECK_EQ_INT(place_block(&s_w, &k_away, &hit, BLOCK_DIRT, &px, &py, &pz), 1);
    CHECK_EQ_INT(px == 1 && py == L + 1 && pz == 0, 1);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_SUGAR_CANE);
}

/* A stalk of n on grass by water at (x, L, z). */
static void stalk(int x, int z, int n)
{
    int k;

    world_set(&s_w, x, L, z, BLOCK_GRASS);
    world_set(&s_w, x + 1, L, z, BLOCK_WATER);
    for (k = 1; k <= n; k++)
        world_set(&s_w, x, L + k, z, BLOCK_SUGAR_CANE);
}

static void check_break(void)
{
    int k, n;

    test_world_cleared(&s_w);
    stalk(0, 0, 3);
    CHECK_EQ_INT(cane_stalk(&s_w, 0, L + 1, 0), 3);
    CHECK_EQ_INT(cane_stalk(&s_w, 0, L + 2, 0), 2);
    CHECK_EQ_INT(cane_stalk(&s_w, 0, L, 0), 0);
    CHECK_EQ_INT(cane_stalk(&s_w, 0, L + 4, 0), 0);
    CHECK_EQ_INT(world_break(&s_w, 0, L + 2, 0), 1); /* the middle: it and the top go */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 0), BLOCK_SUGAR_CANE);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 2, 0) == BLOCK_AIR && world_get(&s_w, 0, L + 3, 0) == BLOCK_AIR, 1);
    stalk(0, 0, 3);
    world_set(&s_w, 0, L + 4, 0, BLOCK_DIRT); /* not cane: stays */
    CHECK_EQ_INT(world_break(&s_w, 0, L + 1, 0), 1); /* the bottom: all three */
    for (k = 1; k <= 3; k++)
        CHECK_EQ_INT(world_get(&s_w, 0, L + k, 0), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 4, 0), BLOCK_DIRT);
    stalk(0, 0, 3);
    CHECK_EQ_INT(world_break(&s_w, 0, L, 0), 1); /* the ground: all three */
    for (k = 1; k <= 3; k++)
        CHECK_EQ_INT(world_get(&s_w, 0, L + k, 0), BLOCK_AIR);
    /* The drops: the broken piece itself (use_broke()), the one over it as
     * `above`, the rest by use_stalk(): one each. */
    dropped_init(&s_d);
    use_broke(&s_d, &k_survival, 0u, 0, L + 1, 0, BLOCK_SUGAR_CANE, BLOCK_SUGAR_CANE, BLOCK_AIR);
    CHECK_EQ_INT(use_stalk(&s_d, &k_survival, 0, L + 3, 0, 2), 1);
    for (n = 0, k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live)
            n += s_d.d[k].id == BLOCK_SUGAR_CANE ? s_d.d[k].count : 100;
    CHECK_EQ_INT(n, 4);
    CHECK_EQ_INT(use_stalk(&s_d, &k_survival, 0, L + 3, 0, 0), 0);
    dropped_init(&s_d);
    CHECK_EQ_INT(use_stalk(&s_d, &k_creative, 0, L + 3, 0, 2), 0);
    CHECK_EQ_INT(dropped_live(&s_d), 0);
}

static void check_grow(void)
{
    FarmClock f;
    int at[3] = { 0, 0, 0 }, k, grew = 0;

    test_world_cleared(&s_w);
    stalk(0, 0, 1);
    CHECK_EQ_INT(cane_grow(&s_w, 0, L + 1, 0, at), 1);
    CHECK_EQ_INT(at[0] == 0 && at[1] == L + 2 && at[2] == 0, 1);
    CHECK_EQ_INT(cane_grow(&s_w, 0, L + 1, 0, at), 1); /* from the bottom piece too: on the top */
    CHECK_EQ_INT(at[1], L + 3);
    CHECK_EQ_INT(cane_grow(&s_w, 0, L + 2, 0, at), 0); /* three: no more */
    CHECK_EQ_INT(world_get(&s_w, 0, L + 4, 0), BLOCK_AIR);
    stalk(5, 5, 1);
    world_set(&s_w, 5, L + 2, 5, BLOCK_STONE);
    CHECK_EQ_INT(cane_grow(&s_w, 5, L + 1, 5, at), 0); /* no room */
    CHECK_EQ_INT(cane_grow(&s_w, 5, L, 5, at), 0); /* not cane */
    /* On the farm clock: in time, one piece a pick, never past three. */
    test_world_cleared(&s_w);
    stalk(3, 3, 1);
    farm_clock_init(&f, 99u);
    for (k = 0; k < 3000 && (grew < 2 || k < 600); k++) /* 2 growths take ~200 calls */
        if (farm_grow(&f, &s_w, 0, 0, 1000.0f * FARM_STAGE_SECONDS, at)) {
            grew++;
            CHECK_EQ_INT(at[0] == 3 && at[2] == 3 && world_get(&s_w, at[0], at[1], at[2]) == BLOCK_SUGAR_CANE, 1);
        }
    CHECK_EQ_INT(grew, 2);
    CHECK_EQ_INT(cane_stalk(&s_w, 3, L + 1, 3), CANE_MAX);
    CHECK_EQ_INT(world_get(&s_w, 3, L + 4, 3), BLOCK_AIR);
}

void test_cane(void)
{
    check_soil();
    check_place();
    check_break();
    check_grow();
}
