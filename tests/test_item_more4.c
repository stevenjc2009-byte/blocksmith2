#include <string.h>

#include "bag.h"
#include "blocktex.h"
#include "creature.h"
#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "item_milk.h"
#include "item_more.h"
#include "survival.h"
#include "test.h"
#include "test_item_more.h"
#include "use.h"

/* The v0.4.0 item picks, the milk bucket: ITM-6. */

static Hotbar s_hb;
static Bag s_bag;
static Dropped s_d;
static GameRules s_r;
static Player s_p;
static Creature s_cow;

/* Empty slots, the empty bucket x n chosen in slot 2, a live cow, a mode. */
static void scene(int mode, int n)
{
    int s;

    hotbar_init(&s_hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        s_hb.block[s] = BLOCK_AIR;
        s_hb.count[s] = 0;
    }
    s_hb.chosen = 2;
    s_hb.block[2] = ITEM_BUCKET;
    s_hb.count[2] = (uint8_t)n;
    bag_init(&s_bag);
    dropped_init(&s_d);
    gamerules_new(&s_r);
    s_r.mode = mode;
    memset(&s_p, 0, sizeof s_p);
    memset(&s_cow, 0, sizeof s_cow);
    s_cow.live = true;
    s_cow.kind = CREATURE_COW;
}

static int milk_count(void)
{
    int s, n = 0;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        n += s_hb.block[s] == ITEM_MILK_BUCKET ? s_hb.count[s] : 0;
    return n;
}

static void item_facts(void)
{
    int x, y, rgb[3], white = 0;

    CHECK_EQ_INT(ITEM_MILK_BUCKET, 629);
    CHECK_EQ_INT(item_tile(ITEM_MILK_BUCKET), TILE_MILK_BUCKET);
    CHECK_EQ_INT(im_tile_solid(TILE_MILK_BUCKET) > 100, 1);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(TILE_MILK_BUCKET, x, y, rgb);
            white += rgb[0] > 225 && rgb[1] > 225 && rgb[2] > 215; /* the milk in the mouth */
        }
    CHECK_EQ_INT(white > 25, 1);
    CHECK_EQ_INT(item_count_max(ITEM_MILK_BUCKET), 1); /* a full bucket stacks alone */
    CHECK_EQ_INT(im_listed(ITEM_MILK_BUCKET), 1);
    CHECK_EQ_INT(item_food(ITEM_MILK_BUCKET), ITEM_MILK_FOOD);
    CHECK_EQ_INT(item_more_eaten(ITEM_MILK_BUCKET), ITEM_BUCKET);
    CHECK_EQ_INT(item_more_eaten(ITEM_COOKIE), BLOCK_AIR);
}

static void milking(void)
{
    scene(GAMEMODE_SURVIVAL, 1); /* a lone bucket fills where it is */
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 1);
    CHECK_EQ_INT(s_hb.block[2], ITEM_MILK_BUCKET);
    CHECK_EQ_INT(s_hb.count[2], 1);
    scene(GAMEMODE_SURVIVAL, 3); /* one of a stack: two stay, one milk beside them */
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 1);
    CHECK_EQ_INT(s_hb.block[2], ITEM_BUCKET);
    CHECK_EQ_INT(s_hb.count[2], 2);
    CHECK_EQ_INT(milk_count(), 1);
    scene(GAMEMODE_SURVIVAL, 2); /* no room anywhere: it drops, the stack loses one */
    {
        int s;

        for (s = 0; s < HOTBAR_SLOTS; s++)
            if (s != 2) {
                s_hb.block[s] = BLOCK_STONE;
                s_hb.count[s] = 1;
            }
        for (s = 0; s < BAG_SLOTS; s++) {
            s_bag.block[s] = BLOCK_STONE;
            s_bag.count[s] = 1;
        }
    }
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 1);
    CHECK_EQ_INT(s_hb.count[2], 1);
    CHECK_EQ_INT(milk_count(), 0);
    CHECK_EQ_INT(dropped_live(&s_d), 1);
    scene(GAMEMODE_CREATIVE, 1); /* the empty bucket stays, one milk to hand, only one */
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 1);
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 1);
    CHECK_EQ_INT(s_hb.block[2], ITEM_BUCKET);
    CHECK_EQ_INT(milk_count(), 1);
}

static void not_milk(void)
{
    scene(GAMEMODE_SURVIVAL, 1);
    s_cow.kind = CREATURE_SHEEP; /* only a cow gives it */
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 0);
    s_cow.kind = CREATURE_COW;
    s_cow.live = false; /* nor a dead one */
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 0);
    s_cow.live = true;
    s_hb.block[2] = ITEM_WATER_BUCKET; /* a full bucket, or anything else, does not */
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 0);
    s_hb.block[2] = ITEM_MILK_BUCKET;
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 0);
    s_hb.block[2] = BLOCK_AIR;
    CHECK_EQ_INT(milk_use(&s_cow, &s_hb, &s_bag, &s_d, &s_r, &s_p), 0);
    CHECK_EQ_INT(milk_use(NULL, &s_hb, &s_bag, &s_d, &s_r, &s_p), 0);
    CHECK_EQ_INT(milk_count(), 0);
}

static void drinking(void)
{
    Survival s;

    scene(GAMEMODE_SURVIVAL, 1);
    s_hb.block[2] = ITEM_MILK_BUCKET;
    survival_init(&s, 64.0f);
    s.food = 10;
    CHECK_EQ_INT(use_food(&s_hb, &s, &s_r), 1);
    CHECK_EQ_INT(s.food, 10 + ITEM_MILK_FOOD);
    CHECK_EQ_INT(s_hb.block[2], ITEM_BUCKET); /* the pail comes back */
    CHECK_EQ_INT(s_hb.count[2], 1);
    s_hb.block[2] = ITEM_MILK_BUCKET; /* a full food bar: not drunk, still milk */
    s.food = 20;
    use_food(&s_hb, &s, &s_r);
    CHECK_EQ_INT(s_hb.block[2], ITEM_MILK_BUCKET);
    s.food = 10; /* creative: never spent */
    s_r.mode = GAMEMODE_CREATIVE;
    use_food(&s_hb, &s, &s_r);
    CHECK_EQ_INT(s_hb.block[2], ITEM_MILK_BUCKET);
    CHECK_EQ_INT(s.food, 10);
    scene(GAMEMODE_SURVIVAL, 1); /* a cookie leaves nothing */
    s_hb.block[2] = ITEM_COOKIE;
    survival_init(&s, 64.0f);
    s.food = 10;
    use_food(&s_hb, &s, &s_r);
    CHECK_EQ_INT(s_hb.block[2], BLOCK_AIR);
}

void test_item_more4(void)
{
    item_facts();
    milking();
    not_milk();
    drinking();
}
