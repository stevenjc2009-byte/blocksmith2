#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "mine.h"
#include "more_blk.h"
#include "test.h"
#include "tool.h"

/* Row 5-05: in a survival world a block breaks only after R has been held
 * on it for its mining time, cracks spreading over it (mine.c). Row 5-08:
 * tools dig faster, and stone by hand takes 7.5 s (it needs a pickaxe). */

#define HAND BLOCK_AIR    /* nothing in the hand */
#define STONE_STEPS 30    /* stone by hand: 7.5 s in quarter seconds */

static void test_times(void)
{
    int b, bad = 0;

    CHECK_NEAR(mine_time(BLOCK_STONE), 2.25, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_DIRT), 0.75, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_SAND), 0.75, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_GRASS), 0.9, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_GRAVEL), 0.9, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_OAK_LEAVES), 0.3, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_ACACIA_LEAVES), 0.3, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_SNOW), 0.3, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_CACTUS), 0.6, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_SANDSTONE), 1.2, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_TERRACOTTA_RED), 1.875, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_LOG), 3.0, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_COBBLESTONE), 3.0, 1e-6);
    /* At once: a torch and the plants. Never: air, water, no such block. */
    CHECK_NEAR(mine_time(BLOCK_TORCH), 0.0, 1e-9);
    CHECK_NEAR(mine_time(BLOCK_SHORT_GRASS), 0.0, 1e-9);
    CHECK_NEAR(mine_time(BLOCK_AIR), -1.0, 1e-9);
    CHECK_NEAR(mine_time(BLOCK_WATER), -1.0, 1e-9);
    CHECK_NEAR(mine_time(BLOCK_FLOW_3), -1.0, 1e-9);
    CHECK_NEAR(mine_time(BLOCK_COUNT), -1.0, 1e-9);
    CHECK_NEAR(mine_time(-1), -1.0, 1e-9);
    /* Every other block takes some time, none longer than the furnace
     * (row 5-09: hardness 3.5, 5.25 s). */
    for (b = BLOCK_AIR + 1; b < BLOCK_COUNT; b++) {
        float t = mine_time(b);

        if (block_is_water(b) || b == BLOCK_TORCH || block_is_plant(b) || block_is_lava(b) || /* cav- group: lava never breaks (fxi-: any) */
            b == BLOCK_OBSIDIAN || b == BLOCK_COBWEB || b == BLOCK_RIFT || b == BLOCK_LILY_PAD || /* BLK-21: a leaf, at once */ /* itm-: a web by hand, 20 s; und-: the rift never */
            b == BLOCK_RED_DUST || b == BLOCK_RED_TORCH || b == BLOCK_REPEATER) /* circ-: at once, as the torch */
            continue; /* blk- group: obsidian, Minecraft's hardest at 50, takes 75 s */
        bad += !(t > 0.0f && t <= (mor_is(b) ? 7.5f : 5.25f)); /* v0.4.0: the iron, diamond and emerald blocks take 7.5 s */
    }
    CHECK_EQ_INT(bad, 0);
}

/* Steps of dt on stone at (1, 2, 3) until it breaks; the step it broke on
 * (1 for the first), or 0 if not within max. */
static int steps_to_break(Mine *m, int block, float dt, int max)
{
    int k;

    for (k = 1; k <= max; k++)
        if (mine_step(m, true, true, 1, 2, 3, block, HAND, dt))
            return k;
    return 0;
}

static void test_step(void)
{
    Mine m;
    int k;

    mine_init(&m);
    CHECK_EQ_INT(mine_stage(&m), -1);
    /* Stone by hand: 7.5 s, thirty quarter seconds, on the thirtieth. */
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_STONE, 0.25f, 40), STONE_STEPS);
    CHECK_EQ_INT(m.active, 0);
    CHECK_NEAR(m.gap, MINE_GAP, 1e-6);
    /* Dirt: 0.75 s. */
    mine_init(&m);
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_DIRT, 0.25f, 20), 3);
    /* A torch at once (once the gap is over). */
    mine_init(&m);
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_TORCH, 0.05f, 20), 1);
    /* The gap: 0.25 s after a break before the next starts. */
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_TORCH, 0.1f, 20), 3);
    /* Air and water never break. */
    mine_init(&m);
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_AIR, 1.0f, 10), 0);
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_WATER, 1.0f, 10), 0);
    CHECK_EQ_INT(m.active, 0);
    /* Letting go starts it again from nothing. */
    mine_init(&m);
    for (k = 0; k < STONE_STEPS - 2; k++)
        CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_EQ_INT(mine_step(&m, false, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_EQ_INT(m.active, 0);
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_STONE, 0.25f, 40), STONE_STEPS);
    /* So does looking away... */
    mine_init(&m);
    for (k = 0; k < STONE_STEPS - 2; k++)
        mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f);
    CHECK_EQ_INT(mine_step(&m, true, false, 1, 2, 3, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_EQ_INT(steps_to_break(&m, BLOCK_STONE, 0.25f, 40), STONE_STEPS);
    /* ...another block... */
    mine_init(&m);
    for (k = 0; k < STONE_STEPS - 2; k++)
        mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 4, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_EQ_INT(m.z, 4);
    for (k = 0; k < STONE_STEPS - 2; k++)
        CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 4, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 4, BLOCK_STONE, HAND, 0.25f), 1);
    /* ...one above it... */
    mine_init(&m);
    for (k = 0; k < STONE_STEPS - 2; k++)
        mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 3, 3, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_EQ_INT(m.y, 3);
    CHECK_NEAR(m.done, 0.25, 1e-6);
    /* ...or the block there changing. */
    mine_init(&m);
    for (k = 0; k < STONE_STEPS - 2; k++)
        mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_LOG, HAND, 0.25f), 0);
    CHECK_EQ_INT(m.block, BLOCK_LOG);
    CHECK_NEAR(m.done, 0.25, 1e-6);
}

static void test_stage(void)
{
    Mine m;

    mine_init(&m);
    mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f); /* 0.25 of 7.5 s */
    CHECK_EQ_INT(mine_stage(&m), 0);
    mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 2.75f); /* 3.0 */
    CHECK_EQ_INT(mine_stage(&m), 1);
    mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 1.0f); /* 4.0 */
    CHECK_EQ_INT(mine_stage(&m), 2);
    mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 2.0f); /* 6.0 */
    CHECK_EQ_INT(mine_stage(&m), 3);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 1.5f), 1);
    CHECK_EQ_INT(mine_stage(&m), -1); /* broken: no cracks */
    /* Held on the next block in the gap: no cracks until digging starts. */
    mine_step(&m, true, true, 1, 2, 4, BLOCK_STONE, HAND, 0.1f);
    CHECK_EQ_INT(m.active, 1);
    CHECK_EQ_INT(mine_stage(&m), -1);
    mine_step(&m, true, true, 1, 2, 4, BLOCK_STONE, HAND, 0.2f); /* the gap over: digging */
    mine_step(&m, true, true, 1, 2, 4, BLOCK_STONE, HAND, 0.1f);
    CHECK_EQ_INT(mine_stage(&m), 0);
    /* Let go: none. */
    mine_step(&m, false, true, 1, 2, 4, BLOCK_STONE, HAND, 0.1f);
    CHECK_EQ_INT(mine_stage(&m), -1);
}

static void test_cracks(void)
{
    MeshVertex v[MESH_BLOCK_VERTS];
    float uv[4], lo = 1e9f, hi = -1e9f;
    Mine m;
    int k, off = 0, lit = 0;

    mine_init(&m);
    CHECK_EQ_INT(mine_crack_build(&m, 0.5f, v), 0);
    mine_step(&m, true, true, -5, 70, 9, BLOCK_STONE, HAND, 4.0f); /* stage 2 */
    CHECK_EQ_INT(mine_crack_build(&m, 0.625f, v), MESH_BLOCK_VERTS);
    blocktex_tile_uv(TILE_CRACK_0 + 2, uv);
    for (k = 0; k < MESH_BLOCK_VERTS; k++) {
        lo = v[k].x < lo ? v[k].x : lo;
        hi = v[k].x > hi ? v[k].x : hi;
        off += v[k].y < 70.0f - 2 * MINE_CRACK_GROW || v[k].y > 71.0f + 2 * MINE_CRACK_GROW;
        off += v[k].z < 9.0f - 2 * MINE_CRACK_GROW || v[k].z > 10.0f + 2 * MINE_CRACK_GROW;
        off += !(v[k].u >= uv[0] - 1e-6f && v[k].u <= uv[2] + 1e-6f);
        lit += v[k].t == 0.625f;
    }
    /* Just bigger than the block on every side, so it shows over it. */
    CHECK_NEAR(lo, -5.0 - MINE_CRACK_GROW, 1e-4);
    CHECK_NEAR(hi, -4.0 + MINE_CRACK_GROW, 1e-4);
    CHECK_EQ_INT(off, 0);
    CHECK_EQ_INT(lit, MESH_BLOCK_VERTS);
    /* A torch breaks at once: never cracks. */
    mine_init(&m);
    m.active = true;
    m.block = BLOCK_TORCH;
    m.done = 0.01f;
    CHECK_EQ_INT(mine_stage(&m), -1);
    CHECK_EQ_INT(mine_crack_build(&m, 0.5f, v), 0);
}

/* Row 5-08: a tool digs its blocks tool_speed() times faster; a block
 * that needs a pickaxe takes ten thirds as long without one; the wrong
 * tool digs as a hand; another tool in the hand starts again. */
static void test_tools(void)
{
    Mine m;
    int k;

    CHECK_NEAR(mine_time_with(BLOCK_STONE, HAND), 7.5, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_STONE, ITEM_STICK), 7.5, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_STONE, BLOCK_DIRT), 7.5, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_STONE, ITEM_WOOD_SHOVEL), 7.5, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_STONE, ITEM_WOOD_PICKAXE), 1.125, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_STONE, ITEM_STONE_PICKAXE), 0.5625, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_COBBLESTONE, HAND), 10.0, 1e-5);
    CHECK_NEAR(mine_time_with(BLOCK_COBBLESTONE, ITEM_STONE_PICKAXE), 0.75, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_SANDSTONE, HAND), 4.0, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_TERRACOTTA_BROWN, ITEM_WOOD_AXE), 6.25, 1e-6);
    /* Ice wants a pickaxe but drops nothing anyway: no slower by hand. */
    CHECK_NEAR(mine_time_with(BLOCK_ICE, HAND), 0.75, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_ICE, ITEM_WOOD_PICKAXE), 0.375, 1e-6);
    /* Logs and planks: an axe. */
    CHECK_NEAR(mine_time_with(BLOCK_LOG, HAND), 3.0, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_SPRUCE_LOG, ITEM_WOOD_AXE), 1.5, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_PLANKS, ITEM_STONE_AXE), 0.75, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_LOG, ITEM_STONE_PICKAXE), 3.0, 1e-6);
    /* Dirt and the like: a shovel. */
    CHECK_NEAR(mine_time_with(BLOCK_DIRT, ITEM_WOOD_SHOVEL), 0.375, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_GRAVEL, ITEM_STONE_SHOVEL), 0.225, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_SNOW, ITEM_WOOD_SHOVEL), 0.15, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_SAND, ITEM_STONE_AXE), 0.75, 1e-6);
    /* Leaves, cactus: no tool; at once and never stay so. */
    CHECK_NEAR(mine_time_with(BLOCK_OAK_LEAVES, ITEM_STONE_AXE), 0.3, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_CACTUS, ITEM_STONE_SHOVEL), 0.6, 1e-6);
    CHECK_NEAR(mine_time_with(BLOCK_TORCH, ITEM_STONE_PICKAXE), 0.0, 1e-9);
    CHECK_NEAR(mine_time_with(BLOCK_TORCH, HAND), 0.0, 1e-9);
    CHECK_NEAR(mine_time_with(BLOCK_WATER, ITEM_STONE_PICKAXE), -1.0, 1e-9);
    CHECK_NEAR(mine_time_with(BLOCK_AIR, HAND), -1.0, 1e-9);
    /* Steps: stone with a wooden pickaxe in quarter seconds, on the fifth. */
    mine_init(&m);
    for (k = 0; k < 4; k++)
        CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_WOOD_PICKAXE, 0.25f), 0);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_WOOD_PICKAXE, 0.25f), 1);
    /* The cracks go by the tool's time: half of 1.125 s is stage 2. */
    mine_init(&m);
    mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_WOOD_PICKAXE, 0.6f);
    CHECK_EQ_INT(mine_stage(&m), 2);
    CHECK_EQ_INT(m.tool, ITEM_WOOD_PICKAXE);
    /* Another tool in the hand starts again from nothing. */
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_STONE_PICKAXE, 0.25f), 0);
    CHECK_EQ_INT(m.tool, ITEM_STONE_PICKAXE);
    CHECK_NEAR(m.done, 0.25, 1e-6);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_STONE_PICKAXE, 0.25f), 0);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_STONE_PICKAXE, 0.0625f), 1);
    /* So does putting it away. */
    mine_init(&m);
    mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, ITEM_WOOD_PICKAXE, 1.0f);
    CHECK_EQ_INT(mine_step(&m, true, true, 1, 2, 3, BLOCK_STONE, HAND, 0.25f), 0);
    CHECK_NEAR(m.done, 0.25, 1e-6);
    CHECK_EQ_INT(mine_stage(&m), 0);
}

void test_mine(void)
{
    test_times();
    test_step();
    test_stage();
    test_cracks();
    test_tools();
}
