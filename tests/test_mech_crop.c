#include "test.h"
#include "test_mech.h"

#include "block.h"
#include "chunk.h"
#include "farm.h"
#include "world.h"

/* MECH-15: a crop grows with water (rain, existing) and with light: a field
 * with a roof over it and no torch near grows only one pick in FARM_DRY_ODDS
 * as often. */

#define L 64
#define N 14
#define FRAME (1.0f / 30.0f)

static World s_w;

static int s_crop = BLOCK_WHEAT;

static void field(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -7; z < -7 + N; z++)
        for (x = -7; x < -7 + N; x++) {
            world_set(&s_w, x, L, z, BLOCK_FARMLAND);
            world_set(&s_w, x, L + 1, z, s_crop);
        }
}

static void roof(int block)
{
    int x, z;

    for (z = -9; z < -7 + N + 2; z++)
        for (x = -9; x < -7 + N + 2; x++)
            world_set(&s_w, x, L + 6, z, block);
}

/* How many of the field's crops have grown a stage after one stage-time of rain. */
static int grown_after(void)
{
    FarmClock f;
    int k, at[3], x, z, n = 0;

    farm_clock_init(&f, 12345);
    f.rain = true; /* wet: only the light is in question */
    for (k = 0; k < (int)(FARM_STAGE_SECONDS * 30.0f); k++)
        farm_grow(&f, &s_w, 0, 0, FRAME, at);
    for (z = -7; z < -7 + N; z++)
        for (x = -7; x < -7 + N; x++)
            n += world_get(&s_w, x, L + 1, z) != s_crop;
    return n;
}

void test_mech_crop(void)
{
    int open, dark, torch, glass;

    s_crop = BLOCK_WHEAT;
    field();
    open = grown_after();
    CHECK_EQ_INT(open >= N * N * 50 / 100 && open <= N * N * 76 / 100, 1); /* as it was */
    field();
    roof(BLOCK_STONE);
    CHECK_EQ_INT(farm_lit(&s_w, 0, L + 1, 0), 0);
    dark = grown_after();
    CHECK_EQ_INT(dark >= N * N * 12 / 100 && dark <= N * N * 42 / 100, 1); /* a third as fast */
    CHECK_EQ_INT(dark * 3 < open * 2, 1);
    /* Torches in the dark light the crops again. */
    field();
    roof(BLOCK_STONE);
    world_set(&s_w, -4, L + 2, -4, BLOCK_TORCH);
    world_set(&s_w, 3, L + 2, -4, BLOCK_TORCH);
    world_set(&s_w, -4, L + 2, 3, BLOCK_TORCH);
    world_set(&s_w, 3, L + 2, 3, BLOCK_TORCH);
    CHECK_EQ_INT(farm_lit(&s_w, -4, L + 1, -4), 1);
    torch = grown_after();
    CHECK_EQ_INT(torch >= N * N * 50 / 100 && torch <= N * N * 76 / 100, 1);
    /* A glass roof lets the sky in. */
    field();
    roof(BLOCK_GLASS);
    CHECK_EQ_INT(farm_lit(&s_w, 0, L + 1, 0), 1);
    glass = grown_after();
    CHECK_EQ_INT(glass >= N * N * 50 / 100 && glass <= N * N * 76 / 100, 1);
    /* The same for a stem. */
    s_crop = BLOCK_PUMPKIN_STEM;
    field();
    open = grown_after();
    CHECK_EQ_INT(open >= N * N * 50 / 100 && open <= N * N * 76 / 100, 1);
    field();
    roof(BLOCK_STONE);
    dark = grown_after();
    CHECK_EQ_INT(dark * 3 < open * 2, 1);
    s_crop = BLOCK_WHEAT;
}
