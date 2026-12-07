#include <string.h>

#include "block.h"
#include "fire.h"
#include "test.h"
#include "weather.h"

/* PLAY-3: fire (fire.h, fire.c, fire_hurt.c): what burns and what never
 * lights; spreading only into flammable blocks; burning away to air and
 * listing the change; water and rain putting it out; the FIRE_MAX cap.
 * The player, the creatures and flint and steel: test_fire_hurt.c. */

static World s_w;

/* Run f for secs in steps of dt; the cells burned away, all told. */
static int run(Fires *f, bool rain, float secs, float dt)
{
    int n = 0;
    float t;

    for (t = 0.0f; t < secs; t += dt)
        n += fire_update(f, &s_w, rain, dt);
    return n;
}

static void fire_t_flammable(void)
{
    static const int yes[] = { BLOCK_LOG, BLOCK_BIRCH_LOG, BLOCK_ACACIA_LOG, BLOCK_PLANKS, BLOCK_SPRUCE_PLANKS,
                               BLOCK_OAK_LEAVES, BLOCK_ACACIA_LEAVES, BLOCK_WOOL_WHITE, BLOCK_WOOL_BLACK,
                               BLOCK_BOOKSHELF, BLOCK_HAY_BALE };
    static const int no[] = { BLOCK_AIR, BLOCK_STONE, BLOCK_DIRT, BLOCK_GRASS, BLOCK_WATER, BLOCK_LAVA, BLOCK_SAND,
                              BLOCK_CHEST, BLOCK_CRAFTING_TABLE, BLOCK_DOOR, BLOCK_BED, BLOCK_SIGN, BLOCK_TORCH,
                              BLOCK_GLASS, BLOCK_COBBLESTONE };
    Fires f;
    int i;

    for (i = 0; i < (int)(sizeof yes / sizeof yes[0]); i++)
        CHECK_EQ_INT(fire_flammable(yes[i]), 1);
    for (i = 0; i < (int)(sizeof no / sizeof no[0]); i++)
        CHECK_EQ_INT(fire_flammable(no[i]), 0);
    test_world_cleared(&s_w);
    fires_init(&f);
    world_set(&s_w, 4, 5, 4, BLOCK_STONE); /* stone never lights */
    CHECK_EQ_INT(fire_light(&f, &s_w, 4, 5, 4), 0);
    CHECK_EQ_INT(fire_light(&f, &s_w, 4, 6, 4), 0); /* nor air */
    CHECK_EQ_INT(f.n, 0);
    world_set(&s_w, 4, 5, 4, BLOCK_PLANKS);
    CHECK_EQ_INT(fire_light(&f, &s_w, 4, 5, 4), 1);
    CHECK_EQ_INT(fire_at(&f, 4, 5, 4), 1);
    CHECK_EQ_INT(fire_at(&f, 5, 5, 4), 0);
    CHECK_EQ_INT(fire_light(&f, &s_w, 4, 5, 4), 0); /* already burning: not twice */
    CHECK_EQ_INT(f.n, 1);
}

static void fire_t_burn_away(void)
{
    Fires f;
    int n;

    test_world_cleared(&s_w);
    fires_init(&f);
    world_set(&s_w, 6, 5, 6, BLOCK_LOG);
    world_set(&s_w, 6, 6, 6, BLOCK_TORCH); /* on it: falls with it */
    CHECK_EQ_INT(fire_light(&f, &s_w, 6, 5, 6), 1);
    n = run(&f, false, FIRE_BURN_S - 0.5f, 0.1f);
    CHECK_EQ_INT(n, 0);
    CHECK_EQ_INT(world_get(&s_w, 6, 5, 6), BLOCK_LOG); /* still there just before */
    n = run(&f, false, 1.0f, 0.1f);
    CHECK_EQ_INT(n, 1);
    CHECK_EQ_INT(world_get(&s_w, 6, 5, 6), BLOCK_AIR); /* burned away */
    CHECK_EQ_INT(world_get(&s_w, 6, 6, 6), BLOCK_AIR);
    CHECK_EQ_INT(f.n, 0);
    fire_update(&f, &s_w, false, 0.0f);
    CHECK_EQ_INT(f.changed_n, 0); /* the list is this update's only */
    world_set(&s_w, 6, 5, 6, BLOCK_LOG); /* dug out while burning: stops at once, nothing burned */
    fire_light(&f, &s_w, 6, 5, 6);
    world_set(&s_w, 6, 5, 6, BLOCK_AIR);
    CHECK_EQ_INT(run(&f, false, 0.1f, 0.1f), 0);
    CHECK_EQ_INT(f.n, 0);
}

static void fire_t_burned_list(void)
{
    Fires f;

    test_world_cleared(&s_w);
    fires_init(&f);
    world_set(&s_w, -3, 9, 7, BLOCK_WOOL_RED);
    fire_light(&f, &s_w, -3, 9, 7);
    f.c[0].left = 0.05f;
    CHECK_EQ_INT(fire_update(&f, &s_w, false, 0.1f), 1);
    CHECK_EQ_INT(f.changed_n == 1 && f.changed[0].x == -3 && f.changed[0].y == 9 && f.changed[0].z == 7, 1);
    CHECK_EQ_INT(f.changed[0].torch && f.changed[0].plant, 1); /* the meshes built whole, the light again */
}

static void fire_t_spread(void)
{
    Fires f;
    int seed, x, whole = 0, spread = 0, stone = 0;

    for (seed = 0; seed < 20; seed++) { /* many draws: a rate, not one lucky run */
        test_world_cleared(&s_w);
        fires_init(&f);
        f.rng = 0x9E3779B9u * (uint32_t)(seed + 1);
        for (x = 0; x < 6; x++)
            world_set(&s_w, x, 5, 10, BLOCK_PLANKS); /* a row of planks */
        world_set(&s_w, 0, 5, 11, BLOCK_STONE);      /* stone beside the first */
        world_set(&s_w, 0, 6, 10, BLOCK_STONE);      /* and over it */
        fire_light(&f, &s_w, 0, 5, 10);
        run(&f, false, FIRE_BURN_S - 0.5f, 0.1f);
        spread += fire_at(&f, 1, 5, 10);
        stone += fire_at(&f, 0, 5, 11) || fire_at(&f, 0, 6, 10);
        run(&f, false, 120.0f, 0.1f);
        for (x = 0; x < 6 && world_get(&s_w, x, 5, 10) == BLOCK_AIR; x++)
            ;
        whole += x == 6;
        stone += world_get(&s_w, 0, 5, 11) != BLOCK_STONE || world_get(&s_w, 0, 6, 10) != BLOCK_STONE;
        stone += f.n != 0; /* and all burned out */
    }
    CHECK_EQ_INT(spread >= 15, 1); /* it spreads to a neighbour most times, */
    CHECK_EQ_INT(whole >= 10, 1);  /* along the row as a rule, */
    CHECK_EQ_INT(stone, 0);        /* never into stone, and burns out */
    test_world_cleared(&s_w);
    fires_init(&f);
    world_set(&s_w, 20, 5, 20, BLOCK_PLANKS); /* a block alone: burns away, lights nothing */
    world_set(&s_w, 22, 5, 20, BLOCK_PLANKS); /* (one block of air between) */
    fire_light(&f, &s_w, 20, 5, 20);
    run(&f, false, FIRE_BURN_S + 1.0f, 0.1f);
    CHECK_EQ_INT(world_get(&s_w, 22, 5, 20), BLOCK_PLANKS);
    CHECK_EQ_INT(f.n, 0);
}

static void fire_t_slow(void)
{
    Fires f;
    int seed, early = 0;

    for (seed = 0; seed < 20; seed++) { /* slowly: nothing spreads before its first try, in any draw */
        test_world_cleared(&s_w);
        fires_init(&f);
        f.rng = 0x9E3779B9u * (uint32_t)(seed + 1);
        world_set(&s_w, 0, 5, 0, BLOCK_PLANKS);
        world_set(&s_w, 1, 5, 0, BLOCK_PLANKS);
        fire_light(&f, &s_w, 0, 5, 0);
        run(&f, false, FIRE_SPREAD_S - 0.2f, 0.1f);
        early += fire_at(&f, 1, 5, 0);
    }
    CHECK_EQ_INT(early, 0);
}

static void fire_t_water(void)
{
    Fires f;

    test_world_cleared(&s_w);
    fires_init(&f);
    world_set(&s_w, 8, 5, 8, BLOCK_PLANKS);
    world_set(&s_w, 9, 5, 8, BLOCK_WATER);
    CHECK_EQ_INT(fire_light(&f, &s_w, 8, 5, 8), 0); /* never lights by water */
    world_set(&s_w, 9, 5, 8, BLOCK_AIR);
    CHECK_EQ_INT(fire_light(&f, &s_w, 8, 5, 8), 1);
    world_set(&s_w, 8, 6, 8, BLOCK_FLOW_3); /* water poured on it (flowing too) */
    run(&f, false, FIRE_SPREAD_S + 0.2f, 0.1f);
    CHECK_EQ_INT(fire_at(&f, 8, 5, 8), 0); /* out */
    CHECK_EQ_INT(world_get(&s_w, 8, 5, 8), BLOCK_PLANKS); /* and the block left */
    run(&f, false, FIRE_BURN_S, 0.1f);
    CHECK_EQ_INT(world_get(&s_w, 8, 5, 8), BLOCK_PLANKS);
}

static void fire_t_rain(void)
{
    Fires f;
    int x, z, wx = 99, wz = 99;

    test_world_cleared(&s_w);
    for (z = -30; z < 30 && wx == 99; z++)
        for (x = -30; x < 30 && wx == 99; x++)
            if (!weather_dry(s_w.seed, x, z)) {
                wx = x;
                wz = z;
            }
    CHECK_EQ_INT(wx != 99, 1); /* a column where it rains */
    test_world_cleared(&s_w);
    fires_init(&f);
    world_set(&s_w, wx, 5, wz, BLOCK_PLANKS);
    fire_light(&f, &s_w, wx, 5, wz);
    run(&f, false, FIRE_SPREAD_S + 0.2f, 0.1f);
    CHECK_EQ_INT(fire_at(&f, wx, 5, wz), 1); /* dry weather: burns on */
    run(&f, true, FIRE_SPREAD_S + 0.2f, 0.1f);
    CHECK_EQ_INT(fire_at(&f, wx, 5, wz), 0); /* rain on it: out */
    CHECK_EQ_INT(world_get(&s_w, wx, 5, wz), BLOCK_PLANKS);
    world_set(&s_w, wx, 40, wz, BLOCK_STONE); /* a roof far over it: the rain does not reach */
    fire_light(&f, &s_w, wx, 5, wz);
    run(&f, true, FIRE_SPREAD_S + 0.2f, 0.1f);
    CHECK_EQ_INT(fire_at(&f, wx, 5, wz), 1);
}

static void fire_t_cap(void)
{
    Fires f;
    int x, z, lit = 0;

    test_world_cleared(&s_w);
    fires_init(&f);
    for (z = 0; z < 10; z++)
        for (x = 0; x < 10; x++) {
            world_set(&s_w, x * 2, 5, z * 2, BLOCK_PLANKS); /* apart: none lights another */
            lit += fire_light(&f, &s_w, x * 2, 5, z * 2);
        }
    CHECK_EQ_INT(lit, FIRE_MAX);
    CHECK_EQ_INT(f.n, FIRE_MAX);
    for (x = 0; x < 30; x++) /* a block of wood burning stays within the cap */
        for (z = 0; z < 30; z++)
            world_set(&s_w, x - 15, 6, z - 15, BLOCK_PLANKS); /* over them */
    run(&f, false, 30.0f, 0.1f);
    CHECK_EQ_INT(f.n <= FIRE_MAX, 1);
}

void test_fire(void)
{
    fire_t_flammable();
    fire_t_burn_away();
    fire_t_burned_list();
    fire_t_spread();
    fire_t_slow();
    fire_t_water();
    fire_t_rain();
    fire_t_cap();
}
