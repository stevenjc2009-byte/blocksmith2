#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "lava_rules.h"
#include "test.h"
#include "water_flow.h"
#include "world.h"

/* fxi-: lava flows (lava_rules.h): 3 blocks out from a source, a turn
 * every LAVA_FLOW_STEPS of water's steps, falling down drops, and meeting
 * water: still lava to obsidian, flowing to cobblestone, lava running down
 * into water makes that stone. */

#define FLOOR 10
#define AT (FLOOR + 1)

static World s_w;
static WaterFlow s_f;
static int s_lit; /* changes noted as torch (a light or a solid changed) */

static void put(int x, int y, int z, int b)
{
    world_set(&s_w, x, y, z, b);
}

static int at(int x, int y, int z)
{
    return world_get(&s_w, x, y, z);
}

/* A stone floor up to FLOOR, open air above; with walls, a channel along
 * z 0 from x -1 to 7, walled at both ends. */
static void scene(bool walls)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (y = 0; y <= FLOOR; y++)
        for (z = -8; z < 8; z++)
            for (x = -8; x < 8; x++)
                put(x, y, z, BLOCK_STONE);
    if (walls)
        for (y = AT; y <= AT + 3; y++)
            for (z = -1; z <= 1; z++)
                for (x = -2; x <= 8; x++)
                    put(x, y, z, z == 0 && x >= -1 && x <= 7 ? BLOCK_AIR : BLOCK_STONE);
    water_flow_init(&s_f);
    water_flow_attach(&s_f, &s_w);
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

/* The new ids: after every other block, all lava, solid, no light. */
static void test_ids(void)
{
    uint8_t row[16];
    int b;

    CHECK_EQ_INT(BLOCK_LAVA_FLOW_1, BLOCK_LANTERN + 1);
    CHECK_EQ_INT(BLOCK_LAPIS_ORE, BLOCK_LAVA_FALL + 3); /* itm-: cane and the cobweb after it; dye-: then its blocks */
    CHECK_EQ_INT(BLOCK_FALL < 128, 1); /* water stays under 128 */
    for (b = BLOCK_LAVA_FLOW_1; b <= BLOCK_LAVA_FALL; b++) {
        CHECK_EQ_INT(block_is_lava(b), 1);
        CHECK_EQ_INT(block_solid(b), 1);
        CHECK_EQ_INT(block_is_water(b), 0);
        CHECK_EQ_INT(block_emits_light(b), 0);
        CHECK_EQ_INT(block_face_tile(b, 0), TILE_LAVA);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_AIR);
        CHECK_EQ_INT(lava_block(lava_level(b)), b);
    }
    CHECK_EQ_INT(block_is_lava(BLOCK_LAVA), 1);
    CHECK_EQ_INT(block_is_lava(BLOCK_LANTERN), 0);
    CHECK_EQ_INT(block_is_lava(BLOCK_WATER), 0);
    CHECK_EQ_INT(lava_level(BLOCK_LAVA), 0);
    CHECK_EQ_INT(lava_level(BLOCK_STONE), -1);
    memset(row, BLOCK_STONE, sizeof row);
    row[5] = BLOCK_LAVA;
    row[6] = BLOCK_FLOW_1;
    row[7] = BLOCK_LANTERN;
    CHECK_EQ_INT(lava_row_flowing(row, (int)sizeof row), 0); /* still lava, water: no */
    for (b = BLOCK_LAVA_FLOW_1; b <= BLOCK_LAVA_FALL; b++) {
        row[9] = (uint8_t)b;
        CHECK_EQ_INT(lava_row_flowing(row, (int)sizeof row), 1);
    }
}

/* A source on open ground: 3 blocks out, no more, one level each. */
static void test_reach(void)
{
    scene(false);
    put(0, AT, 0, BLOCK_LAVA);
    steps(80);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_LAVA);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_LAVA_FLOW_1);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_LAVA_FLOW_2);
    CHECK_EQ_INT(at(3, AT, 0), BLOCK_LAVA_FLOW_3);
    CHECK_EQ_INT(at(4, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(0, AT, -3), BLOCK_LAVA_FLOW_3);
    CHECK_EQ_INT(at(0, AT, -4), BLOCK_AIR);
    CHECK_EQ_INT(at(1, AT, 1), BLOCK_LAVA_FLOW_2);
    CHECK_EQ_INT(at(2, AT, 2), BLOCK_AIR);
    CHECK_EQ_INT(at(0, AT + 1, 0), BLOCK_AIR);
    CHECK_EQ_INT(s_lit > 0, 1); /* a new solid: the meshes and light redone */
}

/* The source gone: the flowing lava dies away to air, each change noted
 * for the meshes and light. */
static void test_recede(void)
{
    scene(true);
    put(0, AT, 0, BLOCK_LAVA);
    steps(60);
    CHECK_EQ_INT(at(3, AT, 0), BLOCK_LAVA_FLOW_3);
    put(0, AT, 0, BLOCK_STONE);
    s_lit = 0;
    steps(60);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(3, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(-1, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(s_lit >= 4, 1);
}

/* Slower than water: a block out on lava's 6th step, not before; water
 * runs a block on its first. */
static void test_slow(void)
{
    scene(true);
    put(0, AT, 0, BLOCK_LAVA);
    steps(LAVA_FLOW_STEPS - 1);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_AIR);
    steps(1);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_LAVA_FLOW_1);
    steps(LAVA_FLOW_STEPS - 1);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_AIR);
    steps(1);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_LAVA_FLOW_2);
    scene(true);
    put(0, AT, 0, BLOCK_WATER);
    steps(1);
    CHECK_EQ_INT(block_is_water(at(1, AT, 0)), 1);
}

/* From a nook in a wall: falling lava down to the floor, then 3 out from
 * there (a source in the open spreads to the sides too, as Minecraft's). */
static void test_fall(void)
{
    scene(false);
    put(0, AT, 0, BLOCK_STONE);
    put(0, AT + 1, 0, BLOCK_STONE);
    put(0, AT + 2, 0, BLOCK_STONE);
    put(2, AT + 2, 0, BLOCK_STONE);
    put(1, AT + 2, 1, BLOCK_STONE);
    put(1, AT + 2, -1, BLOCK_STONE);
    put(1, AT + 2, 0, BLOCK_LAVA);
    put(1, AT + 1, 0, BLOCK_AIR);
    put(1, AT, 0, BLOCK_AIR);
    steps(120);
    CHECK_EQ_INT(at(1, AT + 2, 0), BLOCK_LAVA);
    CHECK_EQ_INT(at(1, AT + 1, 0), BLOCK_LAVA_FALL);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_LAVA_FALL);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_LAVA_FLOW_1);
    CHECK_EQ_INT(at(4, AT, 0), BLOCK_LAVA_FLOW_3);
    CHECK_EQ_INT(at(5, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(at(2, AT + 1, 0), BLOCK_AIR); /* falling lava runs down only */
}

/* Lava's own rules beside water. */
static void test_rules(void)
{
    WaterWrite out[WATER_SPREAD_MAX];

    scene(true);
    put(1, AT, 0, BLOCK_WATER);
    put(0, AT, 0, BLOCK_LAVA);
    CHECK_EQ_INT(lava_rules_new(&s_w, 0, AT, 0), BLOCK_OBSIDIAN);
    put(0, AT, 0, BLOCK_LAVA_FLOW_2);
    CHECK_EQ_INT(lava_rules_new(&s_w, 0, AT, 0), BLOCK_COBBLESTONE);
    put(1, AT, 0, BLOCK_STONE);
    put(0, AT + 1, 0, BLOCK_WATER);
    put(0, AT, 0, BLOCK_LAVA_FALL);
    CHECK_EQ_INT(lava_rules_new(&s_w, 0, AT, 0), BLOCK_COBBLESTONE);
    put(0, AT + 1, 0, BLOCK_AIR);
    put(0, AT, 0, BLOCK_WATER);
    put(0, AT + 1, 0, BLOCK_LAVA);
    CHECK_EQ_INT(lava_rules_new(&s_w, 0, AT + 1, 0), BLOCK_LAVA); /* water under: stays */
    CHECK_EQ_INT(lava_rules_spread(&s_w, 0, AT + 1, 0, BLOCK_LAVA, out), 1);
    CHECK_EQ_INT(out[0].y, AT);
    CHECK_EQ_INT(out[0].b, BLOCK_STONE);
    CHECK_EQ_INT(lava_rules_spread(&s_w, 0, AT, 0, BLOCK_STONE, out), 0);
}

/* In the world: flowing lava water reaches turns to cobblestone, the
 * source behind it stays; a source over water makes it stone. */
static void test_meet(void)
{
    scene(true);
    put(0, AT, 0, BLOCK_LAVA);
    steps(2 * LAVA_FLOW_STEPS);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_LAVA_FLOW_2);
    put(4, AT, 0, BLOCK_WATER);
    s_lit = 0;
    steps(3 * LAVA_FLOW_STEPS);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_LAVA_FLOW_1);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_LAVA);
    CHECK_EQ_INT(block_is_water(at(3, AT, 0)), 1);
    CHECK_EQ_INT(s_lit > 0, 1);
    scene(true);
    put(0, AT, 0, BLOCK_WATER);
    put(0, AT + 1, 0, BLOCK_LAVA);
    steps(LAVA_FLOW_STEPS);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_STONE);
}

/* Flowing lava in a chunk found on load takes its turns again; a still
 * source alone is not woken. */
static void test_found(void)
{
    scene(true);
    water_flow_init(&s_f); /* not watching: nothing woken by these */
    put(0, AT, 0, BLOCK_LAVA);
    water_flow_found(&s_f, &s_w, 0, 0);
    CHECK_EQ_INT(s_f.count, 0);
    put(1, AT, 0, BLOCK_LAVA_FLOW_2);
    water_flow_found(&s_f, &s_w, 0, 0);
    CHECK_EQ_INT(s_f.count, 1);
    water_flow_attach(&s_f, &s_w);
    steps(2 * LAVA_FLOW_STEPS);
    CHECK_EQ_INT(at(1, AT, 0), BLOCK_LAVA_FLOW_1);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_LAVA_FLOW_2);
}

void test_lava_flow(void)
{
    test_ids();
    test_reach();
    test_recede();
    test_slow();
    test_fall();
    test_rules();
    test_meet();
    test_found();
}
