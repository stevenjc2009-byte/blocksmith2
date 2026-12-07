#include <string.h>

#include "block.h"
#include "box.h"
#include "bucket.h"
#include "lava_rules.h"
#include "picker.h"
#include "recipe.h"
#include "save.h"
#include "save_boxes.h"
#include "test.h"
#include "water_flow.h"
#include "world.h"

/* bkt- group: buckets and the rest of the game (bucket.h): a poured
 * source wakes the flow, and lava and water poured from buckets meet by
 * water_flow.h's rules (obsidian, cobblestone: a cobblestone generator
 * works); the recipe; world.dat and the chests keep buckets; creative's
 * picker hands them out. The buckets' rays too. */

#define FLOOR 10
#define AT (FLOOR + 1)
#define RUN 9 /* the channel's cells, x 0 .. RUN - 1 at z 0 */

static World s_w;
static WaterFlow s_f;
static Hotbar s_hb;
static Bag s_bag;
static Dropped s_d;
static GameRules s_r;
static Player s_p;
static Boxes s_ba, s_bb;
static uint8_t s_buf[SAVE_BOXES_SIZE(2)];

static int at(int x, int y, int z)
{
    return world_get(&s_w, x, y, z);
}

/* A stone floor, a channel one wide walled in stone along x at z 0, the
 * flow watching, a survival world, the player well away. */
static void scene(void)
{
    int x, y, z, s;

    test_world_cleared(&s_w);
    for (y = 0; y <= AT + 1; y++)
        for (z = -4; z < 4; z++)
            for (x = -4; x < RUN + 4; x++)
                world_set(&s_w, x, y, z, y > FLOOR && z == 0 && x >= 0 && x < RUN ? BLOCK_AIR : BLOCK_STONE);
    for (x = 0; x < RUN; x++)
        world_set(&s_w, x, AT + 1, 0, BLOCK_AIR); /* open above, to aim in */
    water_flow_init(&s_f);
    water_flow_attach(&s_f, &s_w);
    hotbar_init(&s_hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        s_hb.block[s] = BLOCK_AIR;
        s_hb.count[s] = 0;
    }
    bag_init(&s_bag);
    dropped_init(&s_d);
    gamerules_new(&s_r);
    memset(&s_p, 0, sizeof s_p);
    s_p.x = -20.5f;
    s_p.y = (float)AT;
    s_p.z = -20.5f;
}

static void steps(int n)
{
    int guard;

    while (n-- > 0) {
        water_flow_update(&s_f, &s_w, WATER_FLOW_STEP);
        guard = 0;
        while (water_flow_due(&s_f) && guard++ < 1000)
            water_flow_update(&s_f, &s_w, 0.0f);
    }
}

/* Pour bucket id onto the channel's floor at x, as aimed from above. */
static int pour(int id, int x)
{
    RayHit h;
    int cell[3];

    s_hb.block[s_hb.chosen] = id;
    s_hb.count[s_hb.chosen] = 1;
    if (!bucket_aim(&s_w, id, x + 0.5f, AT + 2.5f, 0.5f, 0.0f, -1.0f, 0.0f, &h))
        return BUCKET_NONE;
    return bucket_use(&s_w, &s_hb, &s_bag, &s_d, &s_r, &s_p, &h, cell);
}

static int count(int b)
{
    int x, n = 0;

    for (x = 0; x < RUN; x++)
        n += at(x, AT, 0) == b;
    return n;
}

/* A poured source wakes the flow: it spreads along the channel; taken
 * up again, what it fed dries up. */
static void test_wakes(void)
{
    scene();
    CHECK_EQ_INT(pour(ITEM_WATER_BUCKET, 4), BUCKET_POURED);
    CHECK_EQ_INT(at(4, AT, 0), BLOCK_WATER);
    steps(3);
    CHECK_EQ_INT(at(3, AT, 0) == BLOCK_FLOW_1 && at(5, AT, 0) == BLOCK_FLOW_1, 1);
    CHECK_EQ_INT(at(4, AT + 1, 0), BLOCK_AIR);
    CHECK_EQ_INT(pour(ITEM_BUCKET, 4), BUCKET_TOOK);
    CHECK_EQ_INT(hotbar_block(&s_hb), ITEM_WATER_BUCKET);
    steps(20);
    CHECK_EQ_INT(count(BLOCK_AIR), RUN);
    CHECK_EQ_INT(pour(ITEM_LAVA_BUCKET, 4), BUCKET_POURED); /* lava spreads too, slower */
    steps(LAVA_FLOW_STEPS * 2);
    CHECK_EQ_INT(at(3, AT, 0) == BLOCK_LAVA_FLOW_1 && at(5, AT, 0) == BLOCK_LAVA_FLOW_1, 1);
}

/* Water poured beside a lava source hardens it to obsidian; lava poured
 * beside a water source the same. */
static void test_meet(void)
{
    scene();
    CHECK_EQ_INT(pour(ITEM_LAVA_BUCKET, 2), BUCKET_POURED);
    CHECK_EQ_INT(pour(ITEM_WATER_BUCKET, 3), BUCKET_POURED);
    steps(3);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_OBSIDIAN);
    CHECK_EQ_INT(at(3, AT, 0), BLOCK_WATER);
    scene();
    CHECK_EQ_INT(pour(ITEM_WATER_BUCKET, 2), BUCKET_POURED);
    CHECK_EQ_INT(pour(ITEM_LAVA_BUCKET, 3), BUCKET_POURED);
    steps(LAVA_FLOW_STEPS * 2);
    CHECK_EQ_INT(at(3, AT, 0), BLOCK_OBSIDIAN);
    CHECK_EQ_INT(at(2, AT, 0), BLOCK_WATER);
    CHECK_EQ_INT(count(BLOCK_LAVA), 0);
    CHECK_EQ_INT(count(BLOCK_OBSIDIAN), 1);
}

/* A cobblestone generator: lava from a bucket at one end of the channel
 * runs out its three cells; water from a bucket at the other end runs into
 * that flowing lava, which turns to cobblestone, the source kept. Mined,
 * the cobblestone comes again. */
static void test_generator(void)
{
    int x, cobble = -1, again = -1;

    scene();
    CHECK_EQ_INT(pour(ITEM_LAVA_BUCKET, 0), BUCKET_POURED);
    steps(LAVA_FLOW_STEPS * 6);
    CHECK_EQ_INT(at(3, AT, 0), BLOCK_LAVA_FLOW_3); /* as far as it goes */
    CHECK_EQ_INT(at(4, AT, 0), BLOCK_AIR);
    CHECK_EQ_INT(pour(ITEM_WATER_BUCKET, RUN - 1), BUCKET_POURED);
    steps(LAVA_FLOW_STEPS * 6);
    for (x = 0; x < RUN; x++)
        if (at(x, AT, 0) == BLOCK_COBBLESTONE)
            cobble = x;
    CHECK_EQ_INT(cobble >= 1 && cobble <= 4, 1);
    CHECK_EQ_INT(count(BLOCK_COBBLESTONE), 1);
    CHECK_EQ_INT(count(BLOCK_OBSIDIAN), 0);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_LAVA);
    CHECK_EQ_INT(at(RUN - 1, AT, 0), BLOCK_WATER);
    world_set(&s_w, cobble < 0 ? 0 : cobble, AT, 0, BLOCK_AIR); /* mined */
    steps(LAVA_FLOW_STEPS * 6);
    for (x = 0; x < RUN; x++)
        if (at(x, AT, 0) == BLOCK_COBBLESTONE)
            again = x;
    CHECK_EQ_INT(again >= 1 && again <= 4, 1);
    CHECK_EQ_INT(count(BLOCK_OBSIDIAN), 0);
    CHECK_EQ_INT(at(0, AT, 0), BLOCK_LAVA);
}

/* The rays: an empty bucket's past flowing water to the source under it;
 * a full one's through its own fluid to the floor, and at the other. */
static void test_aim(void)
{
    RayHit h;

    scene(); /* the channel at z 0: air over the floor at x 0 */
    world_set(&s_w, 0, AT, 0, BLOCK_WATER);
    world_set(&s_w, 0, AT + 1, 0, BLOCK_FALL);
    world_set(&s_w, 0, AT + 2, 0, BLOCK_LAVA_FALL);
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.x == 0 && h.y == AT && h.z == 0 && h.face == FACE_POS_Y, 1);
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_WATER_BUCKET, 0.5f, AT + 1.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.y, FLOOR); /* through the water */
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_WATER_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.y, AT + 2); /* at the lava */
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_LAVA_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.y, AT + 1); /* through lava, at the water */
    world_set(&s_w, 0, AT + 1, 0, BLOCK_LAVA);
    world_set(&s_w, 0, AT, 0, BLOCK_LAVA_FLOW_2);
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_LAVA_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.y, FLOOR);
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.y, AT + 1); /* the still lava, past the falling */
    world_set(&s_w, 0, AT + 1, 0, BLOCK_AIR);
    world_set(&s_w, 0, AT + 2, 0, BLOCK_AIR);
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 1);
    CHECK_EQ_INT(h.y, FLOOR); /* past flowing lava to the floor */
    CHECK_EQ_INT(bucket_aim(&s_w, BLOCK_STONE, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, &h), 0);
    CHECK_EQ_INT(bucket_aim(&s_w, ITEM_BUCKET, 0.5f, AT + 3.5f, 0.5f, 0, 1, 0, &h), 0);
    /* raycast() keeps its own rule: through water, at lava. */
    world_set(&s_w, 0, AT, 0, BLOCK_WATER);
    CHECK_EQ_INT(raycast(&s_w, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, RAY_REACH, &h) && h.y == FLOOR, 1);
    world_set(&s_w, 0, AT, 0, BLOCK_LAVA_FLOW_1);
    CHECK_EQ_INT(raycast(&s_w, 0.5f, AT + 3.5f, 0.5f, 0, -1, 0, RAY_REACH, &h) && h.y == AT, 1);
}

/* Three iron ingots in a V, anywhere in the grid, either way round: one
 * empty bucket. */
static void test_bucket_recipe(void)
{
    int g[CRAFT_CELLS], k;
    const Recipe *r;

    for (k = 0; k < 2; k++) {
        memset(g, 0, sizeof g);
        g[k * 3 + 0] = g[k * 3 + 2] = g[k * 3 + 4] = ITEM_IRON_INGOT;
        r = recipe_match(g);
        CHECK_EQ_INT(r != NULL && r->out == ITEM_BUCKET && r->n == 1, 1);
    }
    g[7] = BLOCK_AIR; /* two ingots: nothing */
    CHECK_EQ_INT(recipe_match(g) == NULL, 1);
    g[7] = ITEM_GOLD_INGOT;
    CHECK_EQ_INT(recipe_match(g) == NULL, 1);
}

/* world.dat keeps buckets in the hotbar and the bag, with the same
 * version as before (no change to the file); a stack past a bucket's
 * limit is refused as any too-full slot is. A chest keeps them too. */
static void test_bucket_save(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE];
    Box *b;
    size_t n;

    memset(&in, 0, sizeof in);
    in.seed = 77u;
    in.x = 4.5f;
    in.y = 66.0f;
    in.z = -8.25f;
    weather_init(&in.weather, in.seed);
    in.rules.mode = GAMEMODE_SURVIVAL;
    in.hotbar[0] = ITEM_BUCKET;
    in.hotbar_count[0] = 16;
    in.hotbar[1] = ITEM_WATER_BUCKET;
    in.hotbar_count[1] = 1;
    in.bag[26] = ITEM_LAVA_BUCKET;
    in.bag_count[26] = 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 12); /* world.dat's version unchanged */
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[0] == ITEM_BUCKET && out.hotbar_count[0] == 16, 1);
    CHECK_EQ_INT(out.hotbar[1] == ITEM_WATER_BUCKET && out.hotbar_count[1] == 1, 1);
    CHECK_EQ_INT(out.bag[26] == ITEM_LAVA_BUCKET && out.bag_count[26] == 1, 1);
    in.hotbar_count[1] = 2; /* two full buckets in a slot: never */
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    in.hotbar_count[1] = 1;
    in.hotbar_count[0] = 17;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    box_init(&s_ba);
    b = box_get(&s_ba, 1, 20, 2);
    b->block[0] = ITEM_LAVA_BUCKET;
    b->count[0] = 1;
    b->block[3] = ITEM_BUCKET;
    b->count[3] = 16;
    n = save_boxes_pack(&s_ba, s_buf);
    box_init(&s_bb);
    CHECK_EQ_INT(save_boxes_unpack(s_buf, (long)n, &s_bb), 1);
    b = box_at(&s_bb, 1, 20, 2);
    CHECK_EQ_INT(b != NULL && b->block[0] == ITEM_LAVA_BUCKET && b->count[0] == 1 &&
                     b->block[3] == ITEM_BUCKET && b->count[3] == 16, 1);
    box_at(&s_ba, 1, 20, 2)->count[0] = 2;
    n = save_boxes_pack(&s_ba, s_buf);
    CHECK_EQ_INT(save_boxes_ok(s_buf, (long)n), 0);
}

/* Creative's picker: the three buckets after every block, in item.h's
 * order; a tap puts one in the chosen slot. */
static void test_bucket_picker(void)
{
    Picker pk;
    Hotbar hb;
    int k, n = picker_count(), i;

    CHECK_EQ_INT(picker_block(n - picker_item_count() - 1), BLOCK_SNOW_LAYER); /* WORLD-3: the snow layer (BUILD-4: the item frame (BUILD-6: the note block) (BUILD-5: the sticky piston, its heads not in it); itm-: the last block id (dye-: the lily; circ-: the repeater; und-: ember glow, then vil-: emerald ore, then the v0.4.0 blocks); row 9-06: every item after it */
    CHECK_EQ_INT(picker_block(n), BLOCK_AIR);
    for (i = 0; i < n && picker_block(i) != ITEM_BUCKET; i++)
        ;
    for (k = 0; k < 3; k++)
        CHECK_EQ_INT(picker_block(i + k), ITEM_BUCKET + k); /* the three buckets, in item.h's order */
    picker_init(&pk);
    hotbar_init(&hb);
    hb.chosen = 4;
    pk.open = true;
    i += 2; /* the lava bucket */
    pk.page = i / PICKER_PER_PAGE;
    i %= PICKER_PER_PAGE;
    CHECK_EQ_INT(picker_touch(&pk, &hb, BAG_X0 + (i % BAG_COLS) * HOTBAR_PITCH + HOTBAR_PITCH / 2,
                              BAG_Y0 + (i / BAG_COLS) * HOTBAR_PITCH + HOTBAR_PITCH / 2), 1);
    CHECK_EQ_INT(hb.block[4] == ITEM_LAVA_BUCKET && hb.count[4] == 1, 1);
}

void test_bucket_flow(void)
{
    test_aim();
    test_wakes();
    test_meet();
    test_generator();
    test_bucket_recipe();
    test_bucket_save();
    test_bucket_picker();
}
