#include "block.h"
#include "chunk.h"
#include "farm.h"
#include "test.h"
#include "world.h"

/* Row 6-03c: wheat on farmland grows a stage at a time, at random, in the
 * chunks round the player; ripe wheat stays ripe; wheat off farmland or
 * far away does not grow. At most one crop a call, and farm_grow() says
 * where, for its chunk to be rebuilt. */

#define L 64          /* the height the farmland lies at */
#define FRAME (1.0f / 30.0f)

static World s_w;

/* Lay a field of n x n farmland with wheat at stage `block` over it, from
 * (x0, z0). */
static void field(int x0, int z0, int n, int block)
{
    int x, z;

    for (z = z0; z < z0 + n; z++)
        for (x = x0; x < x0 + n; x++) {
            world_set(&s_w, x, L, z, BLOCK_FARMLAND);
            world_set(&s_w, x, L + 1, z, block);
        }
}

/* How many of the n x n wheat from (x0, z0) are at stage `block` or later. */
static int at_least(int x0, int z0, int n, int block)
{
    int x, z, k = 0;

    for (z = z0; z < z0 + n; z++)
        for (x = x0; x < x0 + n; x++)
            k += world_get(&s_w, x, L + 1, z) >= block && block_is_crop(world_get(&s_w, x, L + 1, z));
    return k;
}

/* Run farm_grow() for `seconds` in 1/30 s frames with the player in chunk
 * (pcx, pcz); each growth it reports must be wheat one stage on, on
 * farmland, where it says. Returns how many grew. */
static int run(FarmClock *f, int pcx, int pcz, float seconds)
{
    int frames = (int)(seconds * 30.0f), k, grew = 0, bad = 0, at[3];

    for (k = 0; k < frames; k++)
        if (farm_grow(f, &s_w, pcx, pcz, FRAME, at)) {
            int b = world_get(&s_w, at[0], at[1], at[2]);

            grew++;
            bad += !(b > BLOCK_WHEAT && b <= BLOCK_WHEAT_RIPE);
            bad += world_get(&s_w, at[0], at[1] - 1, at[2]) != BLOCK_FARMLAND;
        }
    CHECK_EQ_INT(bad, 0);
    return grew;
}

/* About one stage per FARM_STAGE_SECONDS: after that long, roughly 1 - 1/e
 * (63%) of a field has grown at least once; much later, all of it is ripe. */
static void grow_rate(void)
{
    FarmClock f;
    int n = 14, moved, grew;

    test_world_cleared(&s_w);
    farm_clock_init(&f, 12345);
    f.rain = true; /* the old fields have no water: rain waters them */
    field(-7, -7, n, BLOCK_WHEAT); /* 196 crops across 4 chunks */
    CHECK_EQ_INT(at_least(-7, -7, n, BLOCK_WHEAT), n * n);
    grew = run(&f, 0, 0, (float)FARM_STAGE_SECONDS);
    moved = at_least(-7, -7, n, BLOCK_WHEAT + 1);
    CHECK_EQ_INT(moved >= n * n * 50 / 100 && moved <= n * n * 76 / 100, 1);
    CHECK_EQ_INT(grew >= moved, 1);
    run(&f, 0, 0, 20.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(at_least(-7, -7, n, BLOCK_WHEAT_RIPE), n * n);
    /* Ripe stays ripe: nothing more grows. */
    CHECK_EQ_INT(run(&f, 0, 0, 2.0f * FARM_STAGE_SECONDS), 0);
    CHECK_EQ_INT(at_least(-7, -7, n, BLOCK_WHEAT_RIPE), n * n);
}

/* Wheat not on farmland, or out of reach of the player's chunk, stays. */
static void grow_where(void)
{
    FarmClock f;
    int x, grew;

    test_world_cleared(&s_w);
    farm_clock_init(&f, 7);
    f.rain = true;
    for (x = 0; x < 10; x++) {
        world_set(&s_w, x, L, 3, BLOCK_DIRT);
        world_set(&s_w, x, L + 1, 3, BLOCK_WHEAT);
    }
    grew = run(&f, 0, 0, 10.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(grew, 0);
    CHECK_EQ_INT(world_get(&s_w, 0, L + 1, 3) + world_get(&s_w, 9, L + 1, 3), 2 * BLOCK_WHEAT);

    /* A field in chunk -2: the player in chunk 0 reaches it (FARM_REACH 2),
     * in chunk 1 not (and chunk 3, though not loaded, is no trouble). */
    test_world_cleared(&s_w);
    field(-30, -30, 5, BLOCK_WHEAT); /* chunk (-2, -2) */
    CHECK_EQ_INT(run(&f, 1, 1, 10.0f * FARM_STAGE_SECONDS), 0);
    CHECK_EQ_INT(at_least(-30, -30, 5, BLOCK_WHEAT + 1), 0);
    run(&f, 0, 0, 10.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(at_least(-30, -30, 5, BLOCK_WHEAT + 1) >= 20, 1);
}

/* Where it says is where it grew: one crop off the diagonal (x != z),
 * found by watching which block changed. */
static void grow_at(void)
{
    FarmClock f;
    int at[3], k, done = 0;

    test_world_cleared(&s_w);
    farm_clock_init(&f, 99);
    f.rain = true;
    field(-21, 9, 1, BLOCK_WHEAT); /* x -21 (chunk -2), z 9 (chunk 0) */
    for (k = 0; k < 30 * 20 * FARM_STAGE_SECONDS && !done; k++)
        done = farm_grow(&f, &s_w, 0, 0, FRAME, at);
    CHECK_EQ_INT(done, 1);
    CHECK_EQ_INT(at[0], -21);
    CHECK_EQ_INT(at[1], L + 1);
    CHECK_EQ_INT(at[2], 9);
    CHECK_EQ_INT(world_get(&s_w, -21, L + 1, 9), BLOCK_WHEAT + 1);
    /* No time, no growth; a long frame (the lid shut) one crop at most. */
    CHECK_EQ_INT(farm_grow(&f, &s_w, 0, 0, 0.0f, at), 0);
    test_world_cleared(&s_w);
    field(-7, -7, 14, BLOCK_WHEAT);
    CHECK_EQ_INT(farm_grow(&f, &s_w, 0, 0, 1000.0f * FARM_STAGE_SECONDS, at), 1);
    CHECK_EQ_INT(at_least(-7, -7, 14, BLOCK_WHEAT + 1), 1);
}

/* Run farm_grow() for `seconds` of 1/30 s frames, whatever it changes. */
static void spin(FarmClock *f, float seconds)
{
    int frames = (int)(seconds * 30.0f), k, at[3];

    for (k = 0; k < frames; k++)
        farm_grow(f, &s_w, 0, 0, FRAME, at);
}

/* How many of the n x n cells from (x0, z0), at height L, are block. */
static int count_at(int x0, int z0, int n, int block)
{
    int x, z, k = 0;

    for (z = z0; z < z0 + n; z++)
        for (x = x0; x < x0 + n; x++)
            k += world_get(&s_w, x, L, z) == block;
    return k;
}

/* Bare farmland with no water in reach (and no rain) dries to dirt; water
 * within FARM_WET_RANGE sideways, at its level or one above, or rain, keeps it. */
static void dry_bare(void)
{
    FarmClock f;

    test_world_cleared(&s_w); /* no water: dirt, every cell */
    farm_clock_init(&f, 5);
    field(0, 0, 5, BLOCK_AIR);
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 5, BLOCK_DIRT), 25);
    CHECK_EQ_INT(count_at(0, 0, 5, BLOCK_FARMLAND), 0);

    test_world_cleared(&s_w); /* water 4 sideways from the farthest cell, 1 to 3 the other way: all wet */
    farm_clock_init(&f, 5);
    field(0, 0, 3, BLOCK_AIR);
    world_set(&s_w, 4, L, -1, BLOCK_WATER);
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 3, BLOCK_FARMLAND), 9);
    CHECK_EQ_INT(count_at(0, 0, 3, BLOCK_DIRT), 0);

    test_world_cleared(&s_w); /* 5 away: dry */
    farm_clock_init(&f, 5);
    field(0, 0, 1, BLOCK_AIR);
    world_set(&s_w, 5, L, 0, BLOCK_WATER);
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 1, BLOCK_DIRT), 1);

    test_world_cleared(&s_w); /* water a level up counts, a level down does not */
    farm_clock_init(&f, 5);
    field(0, 0, 1, BLOCK_AIR);
    world_set(&s_w, 2, L + 1, 0, BLOCK_WATER);
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 1, BLOCK_FARMLAND), 1);
    test_world_cleared(&s_w);
    farm_clock_init(&f, 5);
    field(0, 0, 1, BLOCK_AIR);
    world_set(&s_w, 2, L - 1, 0, BLOCK_WATER);
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 1, BLOCK_DIRT), 1);

    test_world_cleared(&s_w); /* rain waters it, and when it stops it dries */
    farm_clock_init(&f, 5);
    field(0, 0, 3, BLOCK_AIR);
    f.rain = true;
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 3, BLOCK_FARMLAND), 9);
    f.rain = false;
    spin(&f, 30.0f * FARM_STAGE_SECONDS);
    CHECK_EQ_INT(count_at(0, 0, 3, BLOCK_DIRT), 9);
    CHECK_EQ_INT(farm_wet(&s_w, false, 0, L, 0), 0);
    CHECK_EQ_INT(farm_wet(&s_w, true, 0, L, 0), 1);
}

/* A crop on dry farmland keeps its farmland and grows, but slower: about a
 * third as fast as on wet. */
static void dry_crops(void)
{
    FarmClock f;
    int n = 14, wet, dry;

    test_world_cleared(&s_w);
    farm_clock_init(&f, 12345);
    field(-7, -7, n, BLOCK_WHEAT);
    f.rain = true;
    spin(&f, (float)FARM_STAGE_SECONDS);
    wet = at_least(-7, -7, n, BLOCK_WHEAT + 1);

    test_world_cleared(&s_w);
    farm_clock_init(&f, 12345);
    field(-7, -7, n, BLOCK_WHEAT);
    spin(&f, (float)FARM_STAGE_SECONDS);
    dry = at_least(-7, -7, n, BLOCK_WHEAT + 1);
    CHECK_EQ_INT(count_at(-7, -7, n, BLOCK_FARMLAND), n * n); /* the farmland stays under a crop */
    CHECK_EQ_INT(dry > 0 && dry < wet, 1);
    CHECK_EQ_INT(dry >= n * n * 15 / 100 && dry <= n * n * 42 / 100, 1);
    spin(&f, 60.0f * FARM_STAGE_SECONDS); /* but it does ripen, in time */
    CHECK_EQ_INT(at_least(-7, -7, n, BLOCK_WHEAT_RIPE), n * n);
}

void test_farm_grow(void)
{
    dry_bare();
    dry_crops();
    grow_rate();
    grow_where();
    grow_at();
}
