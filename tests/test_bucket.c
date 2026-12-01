#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "bucket.h"
#include "craft.h"
#include "dropped.h"
#include "light.h"
#include "test.h"
#include "world.h"

/* bkt- group: buckets (bucket.h): an empty one takes up a water or lava
 * source, never flowing or falling water or lava; a full one pours a
 * source out; in a survival world the bucket empties and a stack fills one
 * at a time, the full one dropping with no room; in a creative world a
 * full bucket stays full. Empty buckets stack to 16, full ones alone.
 * The rays, flow, recipe, save and picker: test_bucket_flow.c. */

#define FLOOR 10
#define AT (FLOOR + 1)

static World s_w;
static Hotbar s_hb;
static Bag s_bag;
static Dropped s_d;
static GameRules s_r;
static Player s_p;
static int s_at[3]; /* the cell bucket_use() last changed */

/* A stone floor (top at AT) round the middle, empty slots, a survival
 * world, the player standing well away. */
static void scene(int mode)
{
    int x, y, z, s;

    test_world_cleared(&s_w);
    for (y = 0; y <= FLOOR; y++)
        for (z = -8; z < 8; z++)
            for (x = -8; x < 8; x++)
                world_set(&s_w, x, y, z, BLOCK_STONE);
    hotbar_init(&s_hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        s_hb.block[s] = BLOCK_AIR;
        s_hb.count[s] = 0;
    }
    s_hb.chosen = 2;
    bag_init(&s_bag);
    dropped_init(&s_d);
    gamerules_new(&s_r);
    s_r.mode = mode;
    memset(&s_p, 0, sizeof s_p);
    s_p.x = 6.5f;
    s_p.y = (float)AT;
    s_p.z = 6.5f;
}

static void hold(int id, int n)
{
    s_hb.block[s_hb.chosen] = id;
    s_hb.count[s_hb.chosen] = n;
}

static RayHit hit_at(int x, int y, int z, int face)
{
    RayHit h;

    h.x = x;
    h.y = y;
    h.z = z;
    h.face = face;
    h.dist = 1.0f;
    return h;
}

/* bucket_use() on cell (x, y, z) through face. */
static int use(int x, int y, int z, int face)
{
    RayHit h = hit_at(x, y, z, face);

    s_at[0] = s_at[1] = s_at[2] = -99;
    return bucket_use(&s_w, &s_hb, &s_bag, &s_d, &s_r, &s_p, &h, s_at);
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

static void test_ids(void)
{
    static const int k_id[3] = { ITEM_BUCKET, ITEM_WATER_BUCKET, ITEM_LAVA_BUCKET };
    int k;

    for (k = 0; k < 3; k++) {
        CHECK_EQ_INT(bucket_is(k_id[k]), 1);
        CHECK_EQ_INT(item_is(k_id[k]) && item_slot_ok(k_id[k]), 1);
        CHECK_EQ_INT(item_tile(k_id[k]), TILE_EMPTY_BUCKET + k);
        CHECK_EQ_INT(item_food(k_id[k]), 0);
    }
    CHECK_EQ_INT(TILE_LAVA_BUCKET < 206, 1); /* clear of the sun and moon's tiles */
    CHECK_EQ_INT(bucket_is(ITEM_IRON_INGOT) || bucket_is(BLOCK_WATER) || bucket_is(BLOCK_AIR), 0);
    CHECK_EQ_INT(item_count_max(ITEM_BUCKET), BUCKET_STACK);
    CHECK_EQ_INT(BUCKET_STACK, 16);
    CHECK_EQ_INT(item_count_max(ITEM_WATER_BUCKET), 1);
    CHECK_EQ_INT(item_count_max(ITEM_LAVA_BUCKET), 1);
    CHECK_EQ_INT(item_count_max(BLOCK_STONE), STACK_MAX);
    CHECK_EQ_INT(bucket_of(BLOCK_WATER), ITEM_WATER_BUCKET);
    CHECK_EQ_INT(bucket_of(BLOCK_LAVA), ITEM_LAVA_BUCKET);
    CHECK_EQ_INT(bucket_fluid(ITEM_WATER_BUCKET), BLOCK_WATER);
    CHECK_EQ_INT(bucket_fluid(ITEM_LAVA_BUCKET), BLOCK_LAVA);
    CHECK_EQ_INT(bucket_fluid(ITEM_BUCKET), BLOCK_AIR);
    CHECK_EQ_INT(bucket_fluid(BLOCK_STONE), BLOCK_AIR);
    CHECK_EQ_INT(bucket_of(BLOCK_FLOW_1) | bucket_of(BLOCK_FALL) | bucket_of(BLOCK_LAVA_FLOW_1) |
                     bucket_of(BLOCK_LAVA_FALL) | bucket_of(BLOCK_STONE), BLOCK_AIR);
}

/* An empty bucket takes a water and a lava source up: the cell is air,
 * the bucket full; lava gone is a light change. */
static void test_take(void)
{
    unsigned before;

    scene(GAMEMODE_SURVIVAL);
    world_set(&s_w, 0, AT, 0, BLOCK_WATER);
    hold(ITEM_BUCKET, 1);
    CHECK_EQ_INT(use(0, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_WATER_BUCKET);
    CHECK_EQ_INT(s_hb.count[s_hb.chosen], 1);
    CHECK_EQ_INT(s_at[0] == 0 && s_at[1] == AT && s_at[2] == 0, 1);
    world_set(&s_w, 1, AT, 0, BLOCK_LAVA);
    hold(ITEM_BUCKET, 1);
    before = s_w.torch_edits;
    CHECK_EQ_INT(use(1, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(world_get(&s_w, 1, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_LAVA_BUCKET);
    CHECK_EQ_INT(s_w.torch_edits, before + 1);
    CHECK_EQ_INT(dropped_live(&s_d), 0);
    /* Nothing but a source: stone, air, a full bucket on a source. */
    hold(ITEM_BUCKET, 1);
    CHECK_EQ_INT(use(0, FLOOR, 0, FACE_POS_Y), BUCKET_NONE);
    CHECK_EQ_INT(world_get(&s_w, 0, FLOOR, 0), BLOCK_STONE);
    CHECK_EQ_INT(use(0, AT + 3, 0, FACE_POS_Y), BUCKET_NONE);
    world_set(&s_w, 2, AT, 0, BLOCK_WATER);
    hold(ITEM_LAVA_BUCKET, 1);
    CHECK_EQ_INT(use(2, AT + 1, 0, FACE_NEG_Y), BUCKET_NONE); /* water in the spot */
    CHECK_EQ_INT(world_get(&s_w, 2, AT, 0), BLOCK_WATER);
    hold(BLOCK_STONE, 5); /* no bucket: nothing */
    CHECK_EQ_INT(use(2, AT, 0, FACE_POS_Y), BUCKET_NONE);
    CHECK_EQ_INT(world_get(&s_w, 2, AT, 0), BLOCK_WATER);
}

/* Flowing and falling water and lava are never taken up. */
static void test_flowing(void)
{
    static const int k_flow[6] = { BLOCK_FLOW_1, BLOCK_FLOW_7, BLOCK_FALL, BLOCK_LAVA_FLOW_1,
                                   BLOCK_LAVA_FLOW_3, BLOCK_LAVA_FALL };
    int k;

    for (k = 0; k < 6; k++) {
        scene(k & 1 ? GAMEMODE_CREATIVE : GAMEMODE_SURVIVAL);
        world_set(&s_w, 0, AT, 0, k_flow[k]);
        hold(ITEM_BUCKET, 3);
        CHECK_EQ_INT(use(0, AT, 0, FACE_POS_Y), BUCKET_NONE);
        CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), k_flow[k]);
        CHECK_EQ_INT(hotbar_block(&s_hb) == ITEM_BUCKET && s_hb.count[s_hb.chosen] == 3, 1);
    }
}

/* A stack of empties fills one at a time; full ones never stack. */
static void test_stack(void)
{
    int total;

    scene(GAMEMODE_SURVIVAL);
    world_set(&s_w, 0, AT, 0, BLOCK_WATER);
    world_set(&s_w, 1, AT, 0, BLOCK_WATER);
    world_set(&s_w, 2, AT, 0, BLOCK_LAVA);
    hold(ITEM_BUCKET, 5);
    CHECK_EQ_INT(use(0, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(hotbar_block(&s_hb) == ITEM_BUCKET && s_hb.count[s_hb.chosen] == 4, 1);
    CHECK_EQ_INT(use(1, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(use(2, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(s_hb.count[s_hb.chosen], 2);
    CHECK_EQ_INT(slots_of(ITEM_WATER_BUCKET, &total), 2); /* each alone */
    CHECK_EQ_INT(total, 2);
    CHECK_EQ_INT(slots_of(ITEM_LAVA_BUCKET, &total), 1);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0) | world_get(&s_w, 1, AT, 0) | world_get(&s_w, 2, AT, 0),
                 BLOCK_AIR);
    /* Given: empties 16 to a slot, full ones one. */
    scene(GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(item_give_n(&s_hb, &s_bag, ITEM_BUCKET, 20), 20);
    CHECK_EQ_INT(s_hb.count[0] == 16 && s_hb.count[1] == 4, 1);
    CHECK_EQ_INT(item_give_n(&s_hb, &s_bag, ITEM_LAVA_BUCKET, 2), 2);
    CHECK_EQ_INT(slots_of(ITEM_LAVA_BUCKET, &total) == 2 && total == 2, 1);
}

/* Slot to slot (bag_move_stack()), the crafting grid and drops keep
 * the same limits. */
static void test_stack_moves(void)
{
    int p = ITEM_BUCKET, pn = 10, q = ITEM_BUCKET, qn = 10, k, most = 0;
    Craft c;

    bag_move_stack(&p, &pn, &q, &qn);
    CHECK_EQ_INT(qn == 16 && pn == 4 && p == ITEM_BUCKET, 1);
    p = q = ITEM_WATER_BUCKET;
    pn = qn = 1;
    bag_move_stack(&p, &pn, &q, &qn);
    CHECK_EQ_INT(pn == 1 && qn == 1 && p == ITEM_WATER_BUCKET, 1);
    scene(GAMEMODE_SURVIVAL);
    hold(ITEM_BUCKET, 5);
    craft_init(&c);
    craft_press(&c, &s_hb, &s_bag, CRAFT_TAB_X + CRAFT_TAB_W / 2, CRAFT_TAB_Y + CRAFT_TAB_H / 2);
    c.cell[4] = ITEM_BUCKET;
    c.count[4] = 16;
    craft_press(&c, &s_hb, &s_bag, HOTBAR_X0 + 2 * HOTBAR_PITCH + HOTBAR_PITCH / 2,
                HOTBAR_Y0 + HOTBAR_PITCH / 2);
    craft_move(&c, CRAFT_X0 + HOTBAR_PITCH + HOTBAR_PITCH / 2, CRAFT_Y0 + HOTBAR_PITCH + HOTBAR_PITCH / 2);
    craft_release(&c, &s_hb);
    CHECK_EQ_INT(c.count[4], 16);
    CHECK_EQ_INT(s_hb.count[2], 5);
    c.count[4] = 15;
    craft_press(&c, &s_hb, &s_bag, HOTBAR_X0 + 2 * HOTBAR_PITCH + HOTBAR_PITCH / 2,
                HOTBAR_Y0 + HOTBAR_PITCH / 2);
    craft_move(&c, CRAFT_X0 + HOTBAR_PITCH + HOTBAR_PITCH / 2, CRAFT_Y0 + HOTBAR_PITCH + HOTBAR_PITCH / 2);
    craft_release(&c, &s_hb);
    CHECK_EQ_INT(c.count[4] == 16 && s_hb.count[2] == 4, 1); /* the drag still works under it */
    dropped_init(&s_d);
    dropped_pop(&s_d, 0.5f, (float)AT, 0.5f, ITEM_WATER_BUCKET, 1);
    dropped_pop(&s_d, 0.5f, (float)AT, 0.5f, ITEM_WATER_BUCKET, 1);
    dropped_pop(&s_d, 0.5f, (float)AT, 0.5f, ITEM_BUCKET, 20);
    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == ITEM_WATER_BUCKET)
            most = s_d.d[k].count > most ? s_d.d[k].count : most;
    CHECK_EQ_INT(most, 1);
    for (k = 0, most = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == ITEM_BUCKET)
            most = s_d.d[k].count > most ? s_d.d[k].count : most;
    CHECK_EQ_INT(most, 16);
    CHECK_EQ_INT(dropped_live(&s_d), 4);
}

/* With no room, the full bucket drops at the player's feet. */
static void test_full_bag(void)
{
    int s, k, n = 0;

    scene(GAMEMODE_SURVIVAL);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        s_hb.block[s] = BLOCK_STONE;
        s_hb.count[s] = STACK_MAX;
    }
    for (s = 0; s < BAG_SLOTS; s++) {
        s_bag.block[s] = BLOCK_DIRT;
        s_bag.count[s] = STACK_MAX;
    }
    hold(ITEM_BUCKET, 3);
    world_set(&s_w, 0, AT, 0, BLOCK_WATER);
    world_set(&s_w, 1, AT, 0, BLOCK_WATER);
    CHECK_EQ_INT(use(0, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(use(1, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(hotbar_block(&s_hb) == ITEM_BUCKET && s_hb.count[s_hb.chosen] == 1, 1);
    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live) {
            n++;
            CHECK_EQ_INT(s_d.d[k].id == ITEM_WATER_BUCKET && s_d.d[k].count == 1, 1);
            CHECK_NEAR(s_d.d[k].x, s_p.x, 0.01);
            CHECK_NEAR(s_d.d[k].z, s_p.z, 0.01);
        }
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), BLOCK_AIR);
    /* The last empty one fills in its own slot: nothing drops. */
    world_set(&s_w, 2, AT, 0, BLOCK_LAVA);
    CHECK_EQ_INT(use(2, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_LAVA_BUCKET);
    CHECK_EQ_INT(dropped_live(&s_d), 2);
}

/* A full bucket pours a source where the hit face opens: empty after in
 * survival; lava put down lights round it. */
static void test_pour(void)
{
    unsigned before;

    scene(GAMEMODE_SURVIVAL);
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(0, FLOOR, 0, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), BLOCK_WATER);
    CHECK_EQ_INT(s_at[0] == 0 && s_at[1] == AT && s_at[2] == 0, 1);
    CHECK_EQ_INT(hotbar_block(&s_hb) == ITEM_BUCKET && s_hb.count[s_hb.chosen] == 1, 1);
    CHECK_EQ_INT(use(0, FLOOR, 2, FACE_POS_Y), BUCKET_NONE); /* empty now: pours nothing */
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 2), BLOCK_AIR);
    hold(ITEM_LAVA_BUCKET, 1);
    before = s_w.torch_edits;
    CHECK_EQ_INT(use(4, FLOOR, 0, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(world_get(&s_w, 4, AT, 0), BLOCK_LAVA);
    CHECK_EQ_INT(s_w.torch_edits, before + 1); /* meshes.c relights on this */
    CHECK_EQ_INT(light_world_level(&s_w, 4, AT + 1, 0), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_world_level(&s_w, 4, AT + 3, 0), LIGHT_TORCH - 3);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_BUCKET);
    /* Into its own fluid's flowing cell: a source again. */
    world_set(&s_w, -3, AT, 0, BLOCK_FLOW_3);
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(-3, FLOOR, 0, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(world_get(&s_w, -3, AT, 0), BLOCK_WATER);
    /* Aimed at short grass, it takes the grass's place. */
    world_set(&s_w, -5, AT, 0, BLOCK_SHORT_GRASS);
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(-5, AT, 0, FACE_POS_X), BUCKET_POURED);
    CHECK_EQ_INT(world_get(&s_w, -5, AT, 0), BLOCK_WATER);
    CHECK_EQ_INT(world_get(&s_w, -4, AT, 0), BLOCK_AIR);
}

/* Where a full bucket pours nothing, and keeps its fluid. */
static void test_pour_refused(void)
{
    scene(GAMEMODE_SURVIVAL);
    world_set(&s_w, 0, AT, 0, BLOCK_STONE);
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(0, FLOOR, 0, FACE_POS_Y), BUCKET_NONE); /* stone in the spot */
    world_set(&s_w, 2, AT, 0, BLOCK_LAVA);
    CHECK_EQ_INT(use(2, FLOOR, 0, FACE_POS_Y), BUCKET_NONE); /* the other fluid in it */
    CHECK_EQ_INT(world_get(&s_w, 2, AT, 0), BLOCK_LAVA);
    CHECK_EQ_INT(use(2, WORLD_HEIGHT - 1, 0, FACE_POS_Y), BUCKET_NONE); /* over the world's top */
    hold(ITEM_WATER_BUCKET, 1); /* each its own check: a pour above would empty it */
    CHECK_EQ_INT(use(0, 0, 0, FACE_NEG_Y), BUCKET_NONE); /* under its bottom */
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(200, AT, 200, FACE_POS_Y), BUCKET_NONE); /* no chunk loaded there */
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_WATER_BUCKET);
    /* Lava never where the player stands (it is solid); water may go. */
    s_p.x = 3.5f;
    s_p.z = 3.5f;
    hold(ITEM_LAVA_BUCKET, 1);
    CHECK_EQ_INT(use(3, FLOOR, 3, FACE_POS_Y), BUCKET_NONE);
    CHECK_EQ_INT(world_get(&s_w, 3, AT, 3), BLOCK_AIR);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_LAVA_BUCKET);
    CHECK_EQ_INT(use(3, FLOOR, 4, FACE_POS_Y), BUCKET_POURED); /* beside them it goes */
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(3, FLOOR, 3, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(world_get(&s_w, 3, AT, 3), BLOCK_WATER);
}

/* Creative: a full bucket stays full; an empty one stays empty, a full one
 * going into an empty hotbar slot if none holds one. */
static void test_creative(void)
{
    int total;

    scene(GAMEMODE_CREATIVE);
    hold(ITEM_WATER_BUCKET, 1);
    CHECK_EQ_INT(use(0, FLOOR, 0, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(use(2, FLOOR, 0, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0) == BLOCK_WATER && world_get(&s_w, 2, AT, 0) == BLOCK_WATER, 1);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_WATER_BUCKET);
    hold(ITEM_LAVA_BUCKET, 1);
    CHECK_EQ_INT(use(4, FLOOR, 0, FACE_POS_Y), BUCKET_POURED);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_LAVA_BUCKET);
    hold(ITEM_BUCKET, 1);
    CHECK_EQ_INT(use(0, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(world_get(&s_w, 0, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(hotbar_block(&s_hb) == ITEM_BUCKET && s_hb.count[s_hb.chosen] == 1, 1);
    CHECK_EQ_INT(s_hb.block[0], ITEM_WATER_BUCKET);
    CHECK_EQ_INT(use(2, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(slots_of(ITEM_WATER_BUCKET, &total), 1); /* one is enough */
    CHECK_EQ_INT(use(4, AT, 0, FACE_POS_Y), BUCKET_TOOK);
    CHECK_EQ_INT(s_hb.block[1], ITEM_LAVA_BUCKET);
    CHECK_EQ_INT(dropped_live(&s_d), 0);
}

void test_bucket(void)
{
    test_ids();
    test_take();
    test_flowing();
    test_stack();
    test_stack_moves();
    test_full_bag();
    test_pour();
    test_pour_refused();
    test_creative();
}
