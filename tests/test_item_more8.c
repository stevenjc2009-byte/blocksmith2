#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "item_bottle.h"
#include "item_more.h"
#include "survival.h"
#include "test.h"
#include "test_item_more.h"
#include "use.h"

/* The v0.4.0 item picks, ITM-20: the glass bottle (item_bottle.h). */

#define FLOOR 10
#define AT (FLOOR + 1)

static World s_w;
static Hotbar s_hb;
static Bag s_bag;
static Dropped s_d;
static GameRules s_r;
static Player s_p;

/* A stone floor, a pool of still water at (0, AT, 0), empty slots, the
 * player well away. */
static void scene(int mode, int id, int n)
{
    int x, y, z, s;

    test_world_cleared(&s_w);
    for (y = 0; y <= FLOOR; y++)
        for (z = -8; z < 8; z++)
            for (x = -8; x < 8; x++)
                world_set(&s_w, x, y, z, BLOCK_STONE);
    world_set(&s_w, 0, AT, 0, BLOCK_WATER);
    hotbar_init(&s_hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        s_hb.block[s] = BLOCK_AIR;
        s_hb.count[s] = 0;
    }
    s_hb.chosen = 2;
    s_hb.block[2] = id;
    s_hb.count[2] = n;
    bag_init(&s_bag);
    dropped_init(&s_d);
    gamerules_new(&s_r);
    s_r.mode = mode;
    memset(&s_p, 0, sizeof s_p);
    s_p.x = 6.5f;
    s_p.y = (float)AT;
    s_p.z = 6.5f;
}

static int fill(int x, int y, int z)
{
    RayHit h;

    h.x = x;
    h.y = y;
    h.z = z;
    h.face = 4;
    h.dist = 1.0f;
    return bottle_fill(&s_w, &h, &s_hb, &s_bag, &s_d, &s_r, &s_p);
}

/* How many hotbar and bag slots hold id, and how many of it in all. */
static int slots_of(int id, int *total)
{
    int s, n = 0;

    *total = 0;
    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (s_hb.block[s] == id) {
            n++;
            *total += s_hb.count[s];
        }
    for (s = 0; s < BAG_SLOTS; s++)
        if (s_bag.block[s] == id) {
            n++;
            *total += s_bag.count[s];
        }
    return n;
}

/* The two items: ids, picture, stacks, the V of glass that makes three. */
static void item(void)
{
    int g[9], n, x, y, k, c[3], blue = 0;
    const int id[2] = { ITEM_GLASS_BOTTLE, ITEM_WATER_BOTTLE };

    CHECK_EQ_INT(ITEM_GLASS_BOTTLE > ITEM_ZOOM_LENS && ITEM_WATER_BOTTLE > ITEM_GLASS_BOTTLE, 1);
    CHECK_EQ_INT(ITEM_WATER_BOTTLE < ITEM_END, 1);
    for (k = 0; k < 2; k++) {
        CHECK_EQ_INT(item_more_is(id[k]), 1);
        CHECK_EQ_INT(item_tile(id[k]), k == 0 ? TILE_GLASS_BOTTLE : TILE_WATER_BOTTLE);
        CHECK_EQ_INT(im_listed(id[k]), 1);
        CHECK_EQ_INT(im_tile_solid(item_tile(id[k])) > 20, 1);
    }
    CHECK_EQ_INT(item_count_max(ITEM_GLASS_BOTTLE), STACK_MAX);
    CHECK_EQ_INT(item_count_max(ITEM_WATER_BOTTLE), 1);
    /* The water bottle is bluer in the belly than the empty one. */
    for (y = 8; y < 15; y++)
        for (x = 4; x < 12; x++) {
            im_texel(TILE_WATER_BOTTLE, x, y, c);
            blue += c[2] > c[0] + 60;
            im_texel(TILE_GLASS_BOTTLE, x, y, c);
            blue -= c[2] > c[0] + 60;
        }
    CHECK_EQ_INT(blue >= 30, 1);
    im_grid(g, BLOCK_AIR, -1, 0); /* a V of glass: three bottles */
    g[0] = g[2] = g[4] = BLOCK_GLASS;
    CHECK_EQ_INT(im_makes(g, &n), ITEM_GLASS_BOTTLE);
    CHECK_EQ_INT(n, 3);
    im_grid(g, BLOCK_AIR, -1, 0); /* a V of stone: nothing */
    g[0] = g[2] = g[4] = BLOCK_STONE;
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    im_grid(g, BLOCK_AIR, -1, 0); /* a V of iron ingots is still the bucket */
    g[0] = g[2] = g[4] = ITEM_IRON_INGOT;
    CHECK_EQ_INT(im_makes(g, &n), ITEM_BUCKET);
    im_grid(g, BLOCK_AIR, -1, 0); /* a row of glass: no */
    g[0] = g[1] = g[2] = BLOCK_GLASS;
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
}

/* The aim: a source stops the ray, flowing water and lava do not hit it. */
static void aim(void)
{
    RayHit h;

    scene(GAMEMODE_SURVIVAL, ITEM_GLASS_BOTTLE, 1);
    CHECK_EQ_INT(bottle_aim(&s_w, 0.5f, AT + 2.5f, 0.5f, 0.0f, -1.0f, 0.0f, &h), 1);
    CHECK_EQ_INT(h.x == 0 && h.y == AT && h.z == 0, 1); /* the source, not the floor under it */
    world_set(&s_w, 0, AT, 0, BLOCK_FLOW_1); /* flowing: through to the floor */
    CHECK_EQ_INT(bottle_aim(&s_w, 0.5f, AT + 2.5f, 0.5f, 0.0f, -1.0f, 0.0f, &h), 1);
    CHECK_EQ_INT(h.y, FLOOR);
}

/* Filling: only a still source; the source stays; one of a stack at a time. */
static void filling(void)
{
    static const int NOT[5] = { BLOCK_FLOW_1, BLOCK_FALL, BLOCK_LAVA, BLOCK_STONE, BLOCK_AIR };
    int k, total;

    scene(GAMEMODE_SURVIVAL, ITEM_GLASS_BOTTLE, 1);
    CHECK_EQ_INT(fill(0, AT, 0), 1);
    CHECK_EQ_INT(s_hb.block[2], ITEM_WATER_BOTTLE); /* a lone bottle fills where it is */
    CHECK_EQ_INT(s_hb.count[2], 1);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), BLOCK_WATER); /* the pool is not drained */
    CHECK_EQ_INT(fill(0, AT, 0), 0); /* the water bottle fills no more */
    CHECK_EQ_INT(s_hb.block[2], ITEM_WATER_BOTTLE);
    for (k = 0; k < 5; k++) {
        scene(GAMEMODE_SURVIVAL, ITEM_GLASS_BOTTLE, 1);
        world_set(&s_w, 0, AT, 0, NOT[k]);
        CHECK_EQ_INT(fill(0, AT, 0), 0);
        CHECK_EQ_INT(s_hb.block[2], ITEM_GLASS_BOTTLE);
        CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), NOT[k]);
    }
    scene(GAMEMODE_SURVIVAL, ITEM_APPLE, 3); /* another item: nothing */
    CHECK_EQ_INT(fill(0, AT, 0), 0);
    CHECK_EQ_INT(s_hb.block[2], ITEM_APPLE);
    scene(GAMEMODE_SURVIVAL, ITEM_GLASS_BOTTLE, 5); /* a stack: one fills, the rest stay */
    CHECK_EQ_INT(fill(0, AT, 0), 1);
    CHECK_EQ_INT(s_hb.block[2], ITEM_GLASS_BOTTLE);
    CHECK_EQ_INT(s_hb.count[2], 4);
    CHECK_EQ_INT(slots_of(ITEM_WATER_BOTTLE, &total), 1);
    CHECK_EQ_INT(total, 1);
    CHECK_EQ_INT(fill(0, AT, 0), 1);
    CHECK_EQ_INT(s_hb.count[2], 3);
    CHECK_EQ_INT(slots_of(ITEM_WATER_BOTTLE, &total), 2); /* water bottles do not stack */
    CHECK_EQ_INT(total, 2);
}

/* No room: the water bottle drops at the player's feet. */
static void full(void)
{
    int s, total;

    scene(GAMEMODE_SURVIVAL, ITEM_GLASS_BOTTLE, 5);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        if (s != 2) {
            s_hb.block[s] = BLOCK_STONE;
            s_hb.count[s] = STACK_MAX;
        }
    for (s = 0; s < BAG_SLOTS; s++) {
        s_bag.block[s] = BLOCK_STONE;
        s_bag.count[s] = STACK_MAX;
    }
    CHECK_EQ_INT(fill(0, AT, 0), 1);
    CHECK_EQ_INT(s_hb.count[2], 4);
    CHECK_EQ_INT(slots_of(ITEM_WATER_BOTTLE, &total), 0);
    CHECK_EQ_INT(dropped_live(&s_d), 1);
}

/* Creative: the empty bottle stays; one water bottle to the first free slot, once. */
static void creative(void)
{
    int total;

    scene(GAMEMODE_CREATIVE, ITEM_GLASS_BOTTLE, 1);
    CHECK_EQ_INT(fill(0, AT, 0), 1);
    CHECK_EQ_INT(s_hb.block[2], ITEM_GLASS_BOTTLE);
    CHECK_EQ_INT(s_hb.block[0], ITEM_WATER_BOTTLE);
    CHECK_EQ_INT(s_hb.count[0], 1);
    CHECK_EQ_INT(fill(0, AT, 0), 1);
    CHECK_EQ_INT(slots_of(ITEM_WATER_BOTTLE, &total), 1); /* not one more */
    CHECK_EQ_INT(total, 1);
}

/* Drinking: a food point and the glass bottle back; not at a full bar; never spent in creative. */
static void drinking(void)
{
    Survival s;

    scene(GAMEMODE_SURVIVAL, ITEM_WATER_BOTTLE, 1);
    survival_init(&s, 64.0f);
    s.food = 10;
    CHECK_EQ_INT(use_food(&s_hb, &s, &s_r), 1);
    CHECK_EQ_INT(s.food, 11); /* one point */
    CHECK_EQ_INT(s_hb.block[2], ITEM_GLASS_BOTTLE);
    CHECK_EQ_INT(s_hb.count[2], 1);
    s_hb.block[2] = ITEM_WATER_BOTTLE;
    s.food = 20;
    use_food(&s_hb, &s, &s_r);
    CHECK_EQ_INT(s_hb.block[2], ITEM_WATER_BOTTLE);
    s.food = 10;
    s_r.mode = GAMEMODE_CREATIVE;
    use_food(&s_hb, &s, &s_r);
    CHECK_EQ_INT(s_hb.block[2], ITEM_WATER_BOTTLE);
    CHECK_EQ_INT(s.food, 10);
    CHECK_EQ_INT(item_more_eaten(ITEM_GLASS_BOTTLE), BLOCK_AIR); /* an empty bottle is not drunk */
    CHECK_EQ_INT(item_more_food(ITEM_GLASS_BOTTLE), 0);
}

void test_item_more8(void)
{
    item();
    aim();
    filling();
    full();
    creative();
    drinking();
}
