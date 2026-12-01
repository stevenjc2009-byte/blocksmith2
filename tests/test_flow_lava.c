#include <string.h>

#include "block.h"
#include "test.h"
#include "water_flow.h"
#include "world.h"

/* fxi-: water meeting lava (water_flow.h): still lava water touches from
 * a side or from above turns to obsidian on the water's turn, noted as a
 * light change (lava shines); lava over water stays lava. */

#define FLOOR 10
#define AT (FLOOR + 1)

static World s_w;
static WaterFlow s_f;
static int s_lit; /* changes noted as a light gone (torch) */

static void put(int x, int y, int z, int b)
{
    world_set(&s_w, x, y, z, b);
}

static int at(int x, int y, int z)
{
    return world_get(&s_w, x, y, z);
}

/* A stone floor with a stone-walled pit at x 0..2, z 0, AT .. AT + 2. */
static void scene(void)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (y = 0; y <= FLOOR; y++)
        for (z = -6; z < 6; z++)
            for (x = -6; x < 6; x++)
                put(x, y, z, BLOCK_STONE);
    for (y = AT; y <= AT + 3; y++)
        for (z = -1; z <= 1; z++)
            for (x = -1; x <= 3; x++)
                put(x, y, z, z == 0 && x >= 0 && x <= 2 ? BLOCK_AIR : BLOCK_STONE);
    water_flow_init(&s_f);
    s_lit = 0;
}

static void steps(int n)
{
    int i, guard;

    while (n-- > 0) {
        water_flow_update(&s_f, &s_w, WATER_FLOW_STEP);
        for (i = 0; i < s_f.changed_n; i++)
            s_lit += s_f.changed[i].torch;
        guard = 0;
        while (water_flow_due(&s_f) && guard++ < 1000) {
            water_flow_update(&s_f, &s_w, 0.0f);
            for (i = 0; i < s_f.changed_n; i++)
                s_lit += s_f.changed[i].torch;
        }
    }
}

static void start(int x, int y, int z)
{
    water_flow_attach(&s_f, &s_w);
    water_flow_wake(&s_f, &s_w, x, y, z);
}

/* A source beside lava: the lava hardens, the source stays. */
static void test_side(void)
{
    scene();
    put(0, AT, 0, BLOCK_WATER);
    put(1, AT, 0, BLOCK_LAVA);
    start(0, AT, 0);
    steps(2);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_OBSIDIAN);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_WATER);
    CHECK_EQ_INT(s_lit >= 1, 1);
}

/* Flowing water running up to lava hardens it too. */
static void test_flowing(void)
{
    scene();
    put(2, AT, 0, BLOCK_LAVA);
    put(0, AT, 0, BLOCK_WATER);
    start(0, AT, 0);
    steps(4);
    CHECK_EQ_INT(at(1, AT, 0) != BLOCK_WATER && block_is_water(at(1, AT, 0)), 1);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_OBSIDIAN);
}

/* Water on top of lava hardens it; lava on top of water stays. */
static void test_up_down(void)
{
    scene();
    put(0, AT, 0, BLOCK_LAVA);
    put(0, AT + 1, 0, BLOCK_WATER);
    put(2, AT, 0, BLOCK_WATER);
    put(2, AT + 1, 0, BLOCK_LAVA);
    put(1, AT, 0, BLOCK_STONE);
    put(1, AT + 1, 0, BLOCK_STONE);
    start(0, AT + 1, 0);
    water_flow_wake(&s_f, &s_w, 2, AT, 0);
    steps(3);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_OBSIDIAN);
    CHECK_EQ_INT(at(2, AT + 1, 0), BLOCK_LAVA);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_WATER);
}

/* No lava near: nothing hardens, no light change. */
static void test_no_lava(void)
{
    scene();
    put(0, AT, 0, BLOCK_WATER);
    put(1, AT, 0, BLOCK_STONE);
    start(0, AT, 0);
    steps(3);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_STONE);
    CHECK_EQ_INT(s_lit, 0);
}

void test_flow_lava(void)
{
    test_side();
    test_flowing();
    test_up_down();
    test_no_lava();
}
