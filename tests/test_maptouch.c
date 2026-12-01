#include <string.h>

#include "block.h"
#include "dropped.h"
#include "item.h"
#include "maptouch.h"
#include "raycast.h"
#include "survival.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* Row 9-11: touch the map to build: touch to column, the column's top,
 * reach, using blocks up, the drops of a break, drags. */

#define FLOOR_Y 10

static World s_w;
static MapTab s_map;
static Player s_p;
static Camera s_cam;
static Hotbar s_hb;
static Survival s_surv;
static Dropped s_d;
static const GameRules k_surv = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_crea = { GAMEMODE_CREATIVE, DEATH_NORMAL };

/* A flat stone floor at FLOOR_Y over the whole small world, the player
 * standing at (px + 0.5, pz + 0.5) on it, holding `count` of `id`. */
static void setup(int px, int pz, int id, int count)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -32; z < 32; z++)
        for (x = -32; x < 32; x++)
            world_set(&s_w, x, FLOOR_Y, z, BLOCK_STONE);
    memset(&s_p, 0, sizeof s_p);
    s_p.x = (float)px + 0.5f;
    s_p.y = (float)FLOOR_Y + 1.0f;
    s_p.z = (float)pz + 0.5f;
    memset(&s_cam, 0, sizeof s_cam);
    s_cam.x = s_p.x;
    s_cam.y = s_p.y + PLAYER_EYE;
    s_cam.z = s_p.z;
    hotbar_init(&s_hb);
    s_hb.chosen = 0;
    s_hb.block[0] = id;
    s_hb.count[0] = count;
    survival_init(&s_surv, 64.0f);
    dropped_init(&s_d);
}

static MapTouchResult edit(const GameRules *r, bool brk, int x, int z)
{
    MapTouchCtx c = { &s_w, &s_p, &s_cam, &s_hb, r, &s_surv, &s_d };

    return maptouch_apply(&c, brk, x, z);
}

static int held_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

static void test_cell_mapping(void)
{
    int x = 99, z = 99;
    int xs[2] = { 0, -3 };
    int k;

    memset(&s_map, 0, sizeof s_map);
    s_map.x = 0.5f;
    s_map.z = 0.5f;
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X, MAP_VIEW_Y, &x, &z), 1); /* top left */
    CHECK_EQ_INT(x, -76);
    CHECK_EQ_INT(z, -32);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X + 303, MAP_VIEW_Y + 127, &x, &z), 1); /* bottom right */
    CHECK_EQ_INT(x, 75);
    CHECK_EQ_INT(z, 31);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_ARROW_X, MAP_ARROW_Y, &x, &z), 1); /* the player's own */
    CHECK_EQ_INT(x, 0);
    CHECK_EQ_INT(z, 0);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X + 1, MAP_VIEW_Y + 1, &x, &z), 1); /* 2 px a cell */
    CHECK_EQ_INT(x, -76);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X + 2, MAP_VIEW_Y, &x, &z), 1);
    CHECK_EQ_INT(x, -75);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X - 1, MAP_VIEW_Y, &x, &z), 0); /* outside */
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X + 304, MAP_VIEW_Y, &x, &z), 0);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X, MAP_VIEW_Y - 1, &x, &z), 0);
    CHECK_EQ_INT(maptouch_cell(&s_map, MAP_VIEW_X, MAP_VIEW_Y + 128, &x, &z), 0);
    for (k = 0; k < 2; k++) { /* negative world positions: the map's floor() */
        s_map.x = (float)xs[k] - 0.2f;
        s_map.z = -40.7f;
        CHECK_EQ_INT(maptouch_cell(&s_map, MAP_ARROW_X, MAP_ARROW_Y, &x, &z), 1);
        CHECK_EQ_INT(x, xs[k] - 1);
        CHECK_EQ_INT(z, -41);
    }
}

static void test_column_top(void)
{
    setup(0, 0, BLOCK_STONE, 5);
    world_set(&s_w, 3, 12, 3, BLOCK_GLASS);
    world_set(&s_w, 3, 13, 3, BLOCK_TORCH);
    world_set(&s_w, 3, 14, 3, BLOCK_WATER);
    CHECK_EQ_INT(maptouch_place_y(&s_w, 3, 3), 12);  /* the torch and water are not solid */
    CHECK_EQ_INT(maptouch_break_y(&s_w, 3, 3), 13);  /* the torch is the top; the water is skipped */
    CHECK_EQ_INT(maptouch_place_y(&s_w, 5, 5), FLOOR_Y);
    CHECK_EQ_INT(maptouch_break_y(&s_w, 5, 5), FLOOR_Y);
    world_set(&s_w, 6, FLOOR_Y, 6, BLOCK_AIR);
    CHECK_EQ_INT(maptouch_place_y(&s_w, 6, 6), -1);   /* nothing at all */
    CHECK_EQ_INT(maptouch_break_y(&s_w, 6, 6), -1);
    CHECK_EQ_INT(maptouch_place_y(&s_w, 500, 500), -1); /* not loaded */
}

static void test_reach(void)
{
    setup(0, 0, BLOCK_STONE, 5);
    CHECK_EQ_INT(maptouch_in_reach(RAY_REACH, &s_p, 4, FLOOR_Y, 0), 1);
    CHECK_EQ_INT(maptouch_in_reach(RAY_REACH, &s_p, 5, FLOOR_Y, 0), 0);
    CHECK_EQ_INT(maptouch_in_reach(RAY_REACH, &s_p, 0, FLOOR_Y + 30, 0), 0); /* far above */
    CHECK_NEAR(maptouch_reach(&k_surv), RAY_REACH, 1e-6);
    CHECK_NEAR(maptouch_reach(&k_crea), MAPTOUCH_CREATIVE_REACH, 1e-6);
}

static void test_place_survival(void)
{
    MapTouchResult r;

    setup(0, 0, BLOCK_COBBLESTONE, 5);
    r = edit(&k_surv, false, 3, 0);
    CHECK_EQ_INT(r.kind, MAPTOUCH_PLACED);
    CHECK_EQ_INT(r.x, 3);
    CHECK_EQ_INT(r.y, FLOOR_Y + 1);
    CHECK_EQ_INT(r.z, 0);
    CHECK_EQ_INT(world_get(&s_w, 3, FLOOR_Y + 1, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(world_get(&s_w, 2, FLOOR_Y + 1, 0), BLOCK_AIR); /* only that cell */
    CHECK_EQ_INT(world_get(&s_w, 4, FLOOR_Y + 1, 0), BLOCK_AIR);
    CHECK_EQ_INT(s_hb.count[0], 4); /* one used up */
    /* A second tap in the same column stacks on top of it. */
    r = edit(&k_surv, false, 3, 0);
    CHECK_EQ_INT(r.kind, MAPTOUCH_PLACED);
    CHECK_EQ_INT(world_get(&s_w, 3, FLOOR_Y + 2, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(s_hb.count[0], 3);
    /* Beyond reach: nothing, and nothing used. */
    r = edit(&k_surv, false, 6, 0);
    CHECK_EQ_INT(r.kind, MAPTOUCH_NOTHING);
    CHECK_EQ_INT(world_get(&s_w, 6, FLOOR_Y + 1, 0), BLOCK_AIR);
    CHECK_EQ_INT(s_hb.count[0], 3);
    /* The last block empties the slot, and then nothing is placed. */
    s_hb.count[0] = 1;
    CHECK_EQ_INT(edit(&k_surv, false, 2, 1).kind, MAPTOUCH_PLACED);
    CHECK_EQ_INT(s_hb.block[0], BLOCK_AIR);
    CHECK_EQ_INT(edit(&k_surv, false, 1, 1).kind, MAPTOUCH_NOTHING);
    /* A tool in the hand is not a block. */
    setup(0, 0, ITEM_WOOD_PICKAXE, tool_uses(ITEM_WOOD_PICKAXE));
    CHECK_EQ_INT(edit(&k_surv, false, 2, 0).kind, MAPTOUCH_NOTHING);
}

static void test_place_creative(void)
{
    setup(-20, 0, BLOCK_COBBLESTONE, 5);
    CHECK_EQ_INT(edit(&k_crea, false, 8, 0).kind, MAPTOUCH_PLACED); /* 28 away */
    CHECK_EQ_INT(world_get(&s_w, 8, FLOOR_Y + 1, 0), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(s_hb.count[0], 5); /* nothing used up */
    CHECK_EQ_INT(edit(&k_crea, false, 15, 0).kind, MAPTOUCH_NOTHING); /* 35 away */
    CHECK_EQ_INT(world_get(&s_w, 15, FLOOR_Y + 1, 0), BLOCK_AIR);
}

static void test_place_rules(void)
{
    MapTouchResult r;

    /* Not into the player: the cell the feet stand in. */
    setup(0, 0, BLOCK_COBBLESTONE, 5);
    CHECK_EQ_INT(edit(&k_surv, false, 0, 0).kind, MAPTOUCH_NOTHING);
    CHECK_EQ_INT(world_get(&s_w, 0, FLOOR_Y + 1, 0), BLOCK_AIR);
    CHECK_EQ_INT(s_hb.count[0], 5);
    CHECK_EQ_INT(edit(&k_surv, false, 1, 0).kind, MAPTOUCH_PLACED); /* the next column is fine */
    /* Water takes the block's place. */
    setup(0, 0, BLOCK_COBBLESTONE, 5);
    world_set(&s_w, 2, FLOOR_Y + 1, 2, BLOCK_WATER);
    r = edit(&k_surv, false, 2, 2);
    CHECK_EQ_INT(r.kind, MAPTOUCH_PLACED);
    CHECK_EQ_INT(r.y, FLOOR_Y + 1);
    CHECK_EQ_INT(world_get(&s_w, 2, FLOOR_Y + 1, 2), BLOCK_COBBLESTONE);
    /* A door is two blocks high. */
    setup(0, 0, BLOCK_DOOR, 2);
    r = edit(&k_surv, false, 2, 2);
    CHECK_EQ_INT(r.kind, MAPTOUCH_PLACED);
    CHECK_EQ_INT(block_is_door(world_get(&s_w, 2, FLOOR_Y + 1, 2)), 1);
    CHECK_EQ_INT(block_door_upper(world_get(&s_w, 2, FLOOR_Y + 2, 2)), 1);
    CHECK_EQ_INT(s_hb.count[0], 1);
    /* Water is not a block to put down. */
    setup(0, 0, BLOCK_WATER, 5);
    CHECK_EQ_INT(edit(&k_crea, false, 2, 2).kind, MAPTOUCH_NOTHING);
}

static void test_mbreak(void)
{
    int wear = tool_uses(ITEM_WOOD_PICKAXE);
    MapTouchResult r;
    HandBroke br;
    Dropped d2;
    Hotbar hb2;

    /* Survival, a pickaxe in the hand: the stone gives its cobblestone and
     * the tool wears one use, as mining does. */
    setup(0, 0, ITEM_WOOD_PICKAXE, wear);
    r = edit(&k_surv, true, 3, 0);
    CHECK_EQ_INT(r.kind, MAPTOUCH_BROKE);
    CHECK_EQ_INT(r.y, FLOOR_Y);
    CHECK_EQ_INT(world_get(&s_w, 3, FLOOR_Y, 0), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 4, FLOOR_Y, 0), BLOCK_STONE);
    CHECK_EQ_INT(held_of(BLOCK_COBBLESTONE), 1);
    CHECK_EQ_INT(s_hb.count[0], wear - 1);
    /* The same by the mining path (break_cell(), use_mined()) elsewhere. */
    memcpy(&hb2, &s_hb, sizeof hb2);
    hb2.count[0] = wear;
    dropped_init(&d2);
    CHECK_EQ_INT(break_cell(&s_w, 4, FLOOR_Y, 0, &br), 1);
    use_mined(&d2, &s_w, &k_surv, &s_surv, &hb2, &br, hb2.block[0]);
    CHECK_EQ_INT(hb2.count[0], s_hb.count[0]);
    CHECK_EQ_INT(d2.d[0].live == s_d.d[0].live && d2.d[0].id == s_d.d[0].id &&
                     d2.d[0].count == s_d.d[0].count, 1);
    /* Beyond reach: nothing breaks. */
    CHECK_EQ_INT(edit(&k_surv, true, 6, 0).kind, MAPTOUCH_NOTHING);
    CHECK_EQ_INT(world_get(&s_w, 6, FLOOR_Y, 0), BLOCK_STONE);
    /* The top block of a column is the one that goes: a block over the floor. */
    setup(0, 0, BLOCK_AIR, 0);
    world_set(&s_w, 2, FLOOR_Y + 1, 0, BLOCK_STONE);
    CHECK_EQ_INT(edit(&k_surv, true, 2, 0).kind, MAPTOUCH_BROKE);
    CHECK_EQ_INT(world_get(&s_w, 2, FLOOR_Y + 1, 0), BLOCK_AIR);
    CHECK_EQ_INT(world_get(&s_w, 2, FLOOR_Y, 0), BLOCK_STONE);
    /* Creative: gone at once, no drops, an empty hand does not matter. */
    setup(0, 0, BLOCK_AIR, 0);
    CHECK_EQ_INT(edit(&k_crea, true, 3, 0).kind, MAPTOUCH_BROKE);
    CHECK_EQ_INT(world_get(&s_w, 3, FLOOR_Y, 0), BLOCK_AIR);
    CHECK_EQ_INT(held_of(BLOCK_COBBLESTONE), 0);
    /* Water on top is skipped, lava is never dug in survival, and the
     * world's floor (y 0) stays. */
    setup(0, 0, BLOCK_AIR, 0);
    world_set(&s_w, 2, FLOOR_Y + 1, 0, BLOCK_WATER);
    CHECK_EQ_INT(edit(&k_surv, true, 2, 0).kind, MAPTOUCH_BROKE);
    CHECK_EQ_INT(world_get(&s_w, 2, FLOOR_Y, 0), BLOCK_AIR);
    world_set(&s_w, 2, FLOOR_Y + 1, 1, BLOCK_LAVA);
    CHECK_EQ_INT(edit(&k_surv, true, 2, 1).kind, MAPTOUCH_NOTHING);
    world_set(&s_w, 1, FLOOR_Y, 1, BLOCK_AIR);
    world_set(&s_w, 1, 0, 1, BLOCK_STONE);
    CHECK_EQ_INT(edit(&k_crea, true, 1, 1).kind, MAPTOUCH_NOTHING);
    CHECK_EQ_INT(world_get(&s_w, 1, 0, 1), BLOCK_STONE);
}

/* A touch point in the middle of world column (x, z), the map centred on
 * column (0, 0). */
static int tx(int x) { return MAP_VIEW_X + (x + MAP_COLS / 2) * MAP_PX + 1; }
static int ty(int z) { return MAP_VIEW_Y + (z + MAP_ROWS / 2) * MAP_PX + 1; }

static void test_input(void)
{
    int i, j;

    memset(&s_map, 0, sizeof s_map);
    s_map.x = 0.5f;
    s_map.z = 0.5f;
    s_map.open = true;
    /* Building is off: a touch on the map is not the map's. */
    CHECK_EQ_INT(maptouch_input(&s_map, true, true, tx(3), ty(2)), 0);
    CHECK_EQ_INT(s_map.qn, 0);
    /* BUILD on, then a tap queues exactly the cell tapped. */
    CHECK_EQ_INT(maptouch_input(&s_map, true, true, MAP_BUILD_X + 1, MAP_BTN_Y + 1), 1);
    CHECK_EQ_INT(s_map.build, 1);
    CHECK_EQ_INT(maptouch_input(&s_map, true, true, tx(3), ty(2)), 1);
    CHECK_EQ_INT(s_map.qn, 1);
    CHECK_EQ_INT(s_map.qx[0], 3);
    CHECK_EQ_INT(s_map.qz[0], 2);
    CHECK_EQ_INT(maptouch_input(&s_map, false, true, tx(3) - 1, ty(2)), 1); /* still in the cell */
    CHECK_EQ_INT(s_map.qn, 1);
    CHECK_EQ_INT(maptouch_input(&s_map, false, false, 0, 0), 0); /* lifted */
    CHECK_EQ_INT(s_map.touching, 0);
    /* BREAK toggles. */
    CHECK_EQ_INT(maptouch_input(&s_map, true, true, MAP_BREAK_X + 1, MAP_BTN_Y + 1), 1);
    CHECK_EQ_INT(s_map.brk, 1);
    /* A drag along a row, then a jump over cells: every cell once, no gaps. */
    s_map.qn = 0;
    maptouch_input(&s_map, true, true, tx(0), ty(0));
    maptouch_input(&s_map, false, true, tx(1), ty(0));
    maptouch_input(&s_map, false, true, tx(1), ty(0)); /* waiting in a cell */
    maptouch_input(&s_map, false, true, tx(2), ty(0));
    maptouch_input(&s_map, false, true, tx(6), ty(3)); /* a quick flick */
    CHECK_EQ_INT(s_map.qn, 7);
    for (i = 0; i < s_map.qn; i++) {
        for (j = i + 1; j < s_map.qn; j++)
            CHECK_EQ_INT(s_map.qx[i] == s_map.qx[j] && s_map.qz[i] == s_map.qz[j], 0);
        if (i > 0) { /* next to the one before */
            int dx = s_map.qx[i] - s_map.qx[i - 1], dz = s_map.qz[i] - s_map.qz[i - 1];

            CHECK_EQ_INT(dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1, 1);
        }
    }
    CHECK_EQ_INT(s_map.qx[s_map.qn - 1], 6);
    CHECK_EQ_INT(s_map.qz[s_map.qn - 1], 3);
    /* Lifted and put down again in the same cell: a new stroke edits it again. */
    maptouch_input(&s_map, false, false, 0, 0);
    s_map.qn = 0;
    maptouch_input(&s_map, true, true, tx(6), ty(3));
    CHECK_EQ_INT(s_map.qn, 1);
    /* Shut: nothing is the map's, and shutting turns building off. */
    s_map.open = false;
    CHECK_EQ_INT(maptouch_input(&s_map, true, true, tx(1), ty(1)), 0);
    maptouch_shut(&s_map);
    CHECK_EQ_INT(s_map.build, 0);
    CHECK_EQ_INT(s_map.qn, 0);
}

static void test_drag_wall(void)
{
    int i, placed = 0;

    /* A drag along a row, applied as the game does: a wall, one block each. */
    setup(0, 0, BLOCK_COBBLESTONE, 20);
    memset(&s_map, 0, sizeof s_map);
    s_map.open = true;
    s_map.build = true;
    s_map.x = s_p.x;
    s_map.z = s_p.z;
    maptouch_input(&s_map, true, true, tx(-2), ty(3));
    maptouch_input(&s_map, false, true, tx(1), ty(3));
    maptouch_input(&s_map, false, true, tx(3), ty(3));
    for (i = 0; i < s_map.qn; i++)
        if (edit(&k_surv, false, s_map.qx[i], s_map.qz[i]).kind == MAPTOUCH_PLACED)
            placed++;
    CHECK_EQ_INT(s_map.qn, 6); /* x -2 .. 3 */
    CHECK_EQ_INT(placed, 6);
    CHECK_EQ_INT(s_hb.count[0], 14);
    for (i = -2; i <= 3; i++) {
        CHECK_EQ_INT(world_get(&s_w, i, FLOOR_Y + 1, 3), BLOCK_COBBLESTONE);
        CHECK_EQ_INT(world_get(&s_w, i, FLOOR_Y + 2, 3), BLOCK_AIR); /* never twice */
    }
}

void test_maptouch(void)
{
    test_cell_mapping();
    test_column_top();
    test_reach();
    test_place_survival();
    test_place_creative();
    test_place_rules();
    test_mbreak();
    test_input();
    test_drag_wall();
}
