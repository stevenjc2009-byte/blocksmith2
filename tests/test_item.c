#include <stdint.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "hotbar.h"
#include "item.h"
#include "item_more.h"
#include "tool.h"
#include "test.h"

/* Row 5-04: items, the things a slot holds that are not blocks; the
 * apple, dropped by oak and dark oak leaves, is the first. */

static void test_ids(void)
{
    int id;

    CHECK_EQ_INT(BLOCK_COUNT <= ITEM_FIRST, 1); /* no block id is an item's */
    CHECK_EQ_INT(ITEM_APPLE, ITEM_FIRST);
    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD, 1);     /* a slot's 16 bits in world.dat (overnight 11-30: ids) */
    for (id = -1; id <= ITEM_END; id++) {
        int want_item = id >= ITEM_FIRST && id < ITEM_END;

        CHECK_EQ_INT(item_is(id), want_item);
        CHECK_EQ_INT(item_slot_ok(id), want_item || (id >= BLOCK_AIR && id < BLOCK_COUNT));
        CHECK_EQ_INT(item_food(id), id == ITEM_APPLE      ? ITEM_APPLE_FOOD
                                    : id == ITEM_RAW_PORK ? ITEM_RAW_PORK_FOOD /* row 6-01d */
                                    : id == ITEM_COOKED_PORK ? ITEM_COOKED_PORK_FOOD /* row 6-01e */
                                    : id == ITEM_RAW_BEEF ? ITEM_RAW_BEEF_FOOD /* row 6-01f */
                                    : id == ITEM_COOKED_BEEF ? ITEM_COOKED_BEEF_FOOD
                                    : id == ITEM_RAW_MUTTON ? ITEM_RAW_MUTTON_FOOD /* row 6-01g */
                                    : id == ITEM_COOKED_MUTTON ? ITEM_COOKED_MUTTON_FOOD
                                    : id == ITEM_RAW_CHICKEN ? ITEM_RAW_CHICKEN_FOOD /* row 6-01h */
                                    : id == ITEM_COOKED_CHICKEN ? ITEM_COOKED_CHICKEN_FOOD
                                    : id == ITEM_BREAD ? ITEM_BREAD_FOOD /* row 6-03 */
                                    : id == ITEM_RAW_FISH ? ITEM_RAW_FISH_FOOD /* sto- */
                                    : id == ITEM_COOKED_FISH ? ITEM_COOKED_FISH_FOOD
                                    : id == ITEM_MELON_SLICE ? ITEM_MELON_SLICE_FOOD /* mel- */
                                    : item_more_is(id) ? item_more_food(id)
                                                          : 0);
        CHECK_EQ_INT(item_tile(id), id == ITEM_APPLE   ? TILE_APPLE
                                    : id == ITEM_STICK ? TILE_STICK
                                    : id == ITEM_CHARCOAL ? TILE_CHARCOAL /* row 5-09 */
                                    : id == ITEM_RAW_PORK ? TILE_RAW_PORK /* row 6-01d */
                                    : id == ITEM_COOKED_PORK ? TILE_COOKED_PORK /* row 6-01e */
                                    : id == ITEM_RAW_BEEF ? TILE_RAW_BEEF /* row 6-01f */
                                    : id == ITEM_COOKED_BEEF ? TILE_COOKED_BEEF
                                    : id == ITEM_RAW_MUTTON ? TILE_RAW_MUTTON /* row 6-01g */
                                    : id == ITEM_COOKED_MUTTON ? TILE_COOKED_MUTTON
                                    : id == ITEM_RAW_CHICKEN ? TILE_RAW_CHICKEN /* row 6-01h */
                                    : id == ITEM_COOKED_CHICKEN ? TILE_COOKED_CHICKEN
                                    : id == ITEM_SEEDS ? TILE_SEEDS /* row 6-03 */
                                    : id == ITEM_WHEAT ? TILE_WHEAT
                                    : id == ITEM_BREAD ? TILE_BREAD
                                    : id == ITEM_FISHING_ROD ? TILE_FISHING_ROD /* sto- */
                                    : id == ITEM_STRING ? TILE_STRING
                                    : id == ITEM_RAW_FISH ? TILE_RAW_FISH
                                    : id == ITEM_COOKED_FISH ? TILE_COOKED_FISH
                                    : id == ITEM_BONE ? TILE_BONE /* pets- */
                                    : id == ITEM_EMERALD ? TILE_EMERALD /* vil- */
                                    : id == ITEM_PUMPKIN_SEEDS ? TILE_PUMPKIN_SEEDS /* mel- */
                                    : id == ITEM_MELON_SEEDS ? TILE_MELON_SEEDS
                                    : id == ITEM_MELON_SLICE ? TILE_MELON_SLICE
                                    : tool_base(id) == ITEM_WOOD_HOE ? TILE_WOOD_HOE /* row 6-07: upgrades too */
                                    : tool_base(id) == ITEM_STONE_HOE ? TILE_STONE_HOE
                                    : id == ITEM_BOAT ? TILE_BOAT /* row 6-06 */
                                    : id == ITEM_MINECART ? TILE_MINECART
                                    : id == ITEM_COAL ? TILE_COAL /* cav- group */
                                    : id == ITEM_IRON_INGOT ? TILE_IRON_INGOT
                                    : id == ITEM_GOLD_INGOT ? TILE_GOLD_INGOT
                                    : id == ITEM_DIAMOND ? TILE_DIAMOND
                                    : tool_base(id) == ITEM_IRON_PICKAXE ? TILE_IRON_PICKAXE /* swd-: enchanted too */
                                    : tool_base(id) == ITEM_WOOD_SWORD ? TILE_WOOD_SWORD /* swd-: enchanted too */
                                    : tool_base(id) == ITEM_STONE_SWORD ? TILE_STONE_SWORD
                                    : tool_base(id) == ITEM_IRON_SWORD ? TILE_IRON_SWORD /* 9-08 */
                                    : tool_base(id) == ITEM_GOLD_SWORD ? TILE_GOLD_SWORD
                                    : tool_base(id) == ITEM_DIAMOND_SWORD ? TILE_DIAMOND_SWORD
                                    : id == ITEM_BUCKET ? TILE_EMPTY_BUCKET /* bkt- group */
                                    : id == ITEM_WATER_BUCKET ? TILE_WATER_BUCKET
                                    : id == ITEM_LAVA_BUCKET ? TILE_LAVA_BUCKET
                                    : id == ITEM_LEATHER ? TILE_LEATHER /* itm- group */
                                    : id == ITEM_PAPER ? TILE_PAPER
                                    : id == ITEM_BOOK ? TILE_BOOK
                                    : id == ITEM_IRON_NUGGET ? TILE_IRON_NUGGET
                                    : id == ITEM_INK_SAC ? TILE_INK_SAC /* dye- group */
                                    : id == ITEM_COCOA_BEANS ? TILE_COCOA
                                    : id == ITEM_LAPIS_LAZULI ? TILE_LAPIS
                                    : id >= ITEM_DYE_WHITE && id < ITEM_DYE_END ? TILE_DYE /* one, tinted */
                                    : id >= ITEM_ARMOR && id < ITEM_ARMOR_END ? TILE_ARMOR_FIRST + (id - ITEM_ARMOR) /* PLAY-1 */
                                    : id == ITEM_FLINT ? TILE_BOW_FIRST + 3 : id == ITEM_FLINT_STEEL ? TILE_FLINT_STEEL /* PLAY-3 */ : id == ITEM_SHEARS ? TILE_SHEARS /* ITM-1 */ : id >= ITEM_BOW && id <= ITEM_ARROW ? TILE_BOW_FIRST + (id - ITEM_BOW) /* PLAY-2 */
                                    : id >= ITEM_FORTUNE && id < ITEM_SWORD_ENCH3_END ? item_tile(tool_base(id)) /* PLAY-9: as its plain tool */
                                    : item_more_is(id) ? item_more_tile(id) /* the v0.4.0 item picks (test_item_more.c) */
                                    : want_item        ? TILE_WOOD_PICKAXE + (tool_base(id) - ITEM_WOOD_PICKAXE)
                                                       : -1); /* the tools: row 5-08 */
    }
    CHECK_EQ_INT(ITEM_APPLE_FOOD, 4);
    CHECK_EQ_INT(ITEM_RAW_PORK_FOOD, 3);
    CHECK_EQ_INT(ITEM_COOKED_PORK_FOOD > ITEM_APPLE_FOOD, 1); /* steve: cooked fills more than an apple */
    CHECK_EQ_INT(ITEM_RAW_BEEF_FOOD, 3);
    CHECK_EQ_INT(ITEM_COOKED_BEEF_FOOD, 8);
    CHECK_EQ_INT(ITEM_RAW_MUTTON_FOOD, 2);
    CHECK_EQ_INT(ITEM_COOKED_MUTTON_FOOD, 6);
    CHECK_EQ_INT(ITEM_COOKED_MUTTON_FOOD > ITEM_APPLE_FOOD, 1);
    CHECK_EQ_INT(ITEM_RAW_CHICKEN_FOOD, 2);
    CHECK_EQ_INT(ITEM_COOKED_CHICKEN_FOOD, 6);
    CHECK_EQ_INT(ITEM_COOKED_CHICKEN_FOOD > ITEM_APPLE_FOOD, 1);
    CHECK_EQ_INT(TILE_APPLE < BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW, 1); /* in the picture */
}

/* About one oak or dark oak leaf block in ITEM_APPLE_CHANCE drops an
 * apple, spread over places and seeds; nothing else ever does; the same
 * place and seed give the same answer every time. */
static void test_apple_drops(void)
{
    int x, y, z, b, oak = 0, dark = 0, n = 0, other = 0, seed2 = 0, same = 1;

    for (x = -20; x < 20; x++)
        for (z = -20; z < 20; z++)
            for (y = 60; y < 66; y++) {
                int a = item_apple_drops(1234u, x, y, z, BLOCK_OAK_LEAVES);

                n++;
                oak += a;
                dark += item_apple_drops(1234u, x, y, z, BLOCK_DARK_OAK_LEAVES);
                seed2 += item_apple_drops(99u, x, y, z, BLOCK_OAK_LEAVES);
                same &= a == item_apple_drops(1234u, x, y, z, BLOCK_OAK_LEAVES);
                for (b = BLOCK_AIR; b < BLOCK_COUNT; b++)
                    if (b != BLOCK_OAK_LEAVES && b != BLOCK_DARK_OAK_LEAVES)
                        other += item_apple_drops(1234u, x, y, z, b);
            }
    /* 9600 places: one in ten is 960; allow a wide band either way. */
    CHECK_EQ_INT(oak > n / ITEM_APPLE_CHANCE * 8 / 10 && oak < n / ITEM_APPLE_CHANCE * 12 / 10, 1);
    CHECK_EQ_INT(dark > n / ITEM_APPLE_CHANCE * 8 / 10 && dark < n / ITEM_APPLE_CHANCE * 12 / 10, 1);
    CHECK_EQ_INT(seed2 > n / ITEM_APPLE_CHANCE * 8 / 10 && seed2 < n / ITEM_APPLE_CHANCE * 12 / 10, 1);
    CHECK_EQ_INT(other, 0);
    CHECK_EQ_INT(same, 1);
    /* The seed matters: not the same leaves drop under another seed. */
    {
        int differ = 0;

        for (x = 0; x < 200; x++)
            differ += item_apple_drops(1234u, x, 64, 0, BLOCK_OAK_LEAVES) !=
                      item_apple_drops(99u, x, 64, 0, BLOCK_OAK_LEAVES);
        CHECK_EQ_INT(differ > 10, 1);
    }
}

static void test_give(void)
{
    Hotbar hb;
    Bag bag;
    int s;

    hotbar_init(&hb); /* one each of grass, dirt, stone, torch, sand, then empty */
    bag_init(&bag);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_APPLE, 1), 1);
    CHECK_EQ_INT(hb.block[5] == ITEM_APPLE && hb.count[5] == 1, 1); /* the first empty slot */
    CHECK_EQ_INT(hb.block[4] == BLOCK_SAND && hb.count[4] == 1, 1);
    CHECK_EQ_INT(bag.block[0], BLOCK_AIR);
    CHECK_EQ_INT(hb.chosen, 0); /* the chosen slot stays */
    /* Onto the stack of the same, not into a new slot. */
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_APPLE, 3), 3);
    CHECK_EQ_INT(hb.count[5], 4);
    CHECK_EQ_INT(hb.block[6], BLOCK_AIR);
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_DIRT, 10), 10);
    CHECK_EQ_INT(hb.count[1], 11);
    /* A stack fills to STACK_MAX and the rest goes to the first empty slot. */
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_DIRT, 60), 60);
    CHECK_EQ_INT(hb.count[1], STACK_MAX);
    CHECK_EQ_INT(hb.block[6] == BLOCK_DIRT && hb.count[6] == 7, 1);
    /* More than a stack at once: two slots. */
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_GRAVEL, 100), 100);
    CHECK_EQ_INT(hb.block[7] == BLOCK_GRAVEL && hb.count[7] == STACK_MAX, 1);
    CHECK_EQ_INT(hb.block[8] == BLOCK_GRAVEL && hb.count[8] == 36, 1);
    /* A stack in the bag is filled before an empty slot is used. */
    hb.block[8] = BLOCK_AIR;
    hb.count[8] = 0;
    bag.block[4] = BLOCK_LOG;
    bag.count[4] = 5;
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_LOG, 2), 2);
    CHECK_EQ_INT(bag.count[4], 7);
    CHECK_EQ_INT(hb.block[8], BLOCK_AIR);
    /* The hotbar is full now: the rest goes to the first empty bag slot. */
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_SAND, 64), 64);
    CHECK_EQ_INT(hb.count[4], STACK_MAX);
    CHECK_EQ_INT(hb.block[8] == BLOCK_SAND && hb.count[8] == 1, 1); /* the one past a full stack */
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_APPLE, 61), 61);
    CHECK_EQ_INT(hb.count[5], STACK_MAX);
    CHECK_EQ_INT(bag.block[0] == ITEM_APPLE && bag.count[0] == 1, 1);
    /* All full: what fits goes in, the rest is left. */
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb.block[s] = BLOCK_STONE;
        hb.count[s] = STACK_MAX;
    }
    hb.count[3] = 60;
    for (s = 0; s < BAG_SLOTS; s++) {
        bag.block[s] = BLOCK_DIRT;
        bag.count[s] = STACK_MAX;
    }
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_STONE, 10), 4);
    CHECK_EQ_INT(hb.count[3], STACK_MAX);
    CHECK_EQ_INT(item_give_n(&hb, &bag, ITEM_APPLE, 1), 0);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        CHECK_EQ_INT(hb.block[s] == BLOCK_STONE && hb.count[s] == STACK_MAX, 1);
    for (s = 0; s < BAG_SLOTS; s++)
        CHECK_EQ_INT(bag.block[s] == BLOCK_DIRT && bag.count[s] == STACK_MAX, 1);
    /* Nothing for none, or for air. */
    hb.block[0] = BLOCK_AIR;
    hb.count[0] = 0;
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_STONE, 0), 0);
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_STONE, -3), 0);
    CHECK_EQ_INT(item_give_n(&hb, &bag, BLOCK_AIR, 5), 0);
    CHECK_EQ_INT(hb.block[0] == BLOCK_AIR && hb.count[0] == 0, 1);
}

static void test_drop_of(void)
{
    int b;

    CHECK_EQ_INT(item_drop_of(BLOCK_GRASS), BLOCK_DIRT);
    CHECK_EQ_INT(item_drop_of(BLOCK_SNOWY_GRASS), BLOCK_DIRT);
    CHECK_EQ_INT(item_drop_of(BLOCK_STONE), BLOCK_COBBLESTONE);
    CHECK_EQ_INT(item_drop_of(BLOCK_OAK_LEAVES), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_ACACIA_LEAVES), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_SHORT_GRASS), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_FERN), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_DEAD_BUSH), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_ICE), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_AIR), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_WATER), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(-1), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_COUNT), BLOCK_AIR);
    CHECK_EQ_INT(item_drop_of(BLOCK_DIRT), BLOCK_DIRT);
    CHECK_EQ_INT(item_drop_of(BLOCK_LOG), BLOCK_LOG);
    CHECK_EQ_INT(item_drop_of(BLOCK_TORCH), BLOCK_TORCH);
    CHECK_EQ_INT(item_drop_of(BLOCK_SAND), BLOCK_SAND);
    /* Whatever drops, a slot can hold it and it is never water. */
    for (b = 0; b < BLOCK_COUNT; b++) {
        CHECK_EQ_INT(item_slot_ok(item_drop_of(b)), 1);
        CHECK_EQ_INT(block_is_water(item_drop_of(b)), 0);
    }
}

static void test_lose_all(void)
{
    Hotbar hb;
    Bag bag;
    int s;

    hotbar_init(&hb);
    hb.block[7] = ITEM_APPLE;
    hb.chosen = 3;
    bag_init(&bag);
    for (s = 0; s < BAG_SLOTS; s++)
        bag.block[s] = BLOCK_PLANKS;
    bag.open = true;
    bag.held = 4;
    item_lose_all(&hb, &bag);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        CHECK_EQ_INT(hb.block[s], BLOCK_AIR);
    CHECK_EQ_INT(hb.chosen, 3);
    for (s = 0; s < BAG_SLOTS; s++)
        CHECK_EQ_INT(bag.block[s], BLOCK_AIR);
    CHECK_EQ_INT(bag.open, 0);
    CHECK_EQ_INT(bag.held, BAG_NONE);
}

void test_item(void)
{
    test_ids();
    test_apple_drops();
    test_give();
    test_drop_of();
    test_lose_all();
}
