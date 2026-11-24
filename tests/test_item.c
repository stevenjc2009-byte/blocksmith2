#include <stdint.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "hotbar.h"
#include "item.h"
#include "test.h"

/* Row 5-04: items, the things a slot holds that are not blocks; the
 * apple, dropped by oak and dark oak leaves, is the first. */

static void test_ids(void)
{
    int id;

    CHECK_EQ_INT(BLOCK_COUNT <= ITEM_FIRST, 1); /* no block id is an item's */
    CHECK_EQ_INT(ITEM_APPLE, ITEM_FIRST);
    CHECK_EQ_INT(ITEM_END <= 256, 1);            /* a slot's byte in world.dat */
    for (id = -1; id < 256; id++) {
        int want_item = id >= ITEM_FIRST && id < ITEM_END;

        CHECK_EQ_INT(item_is(id), want_item);
        CHECK_EQ_INT(item_slot_ok(id), want_item || (id >= BLOCK_AIR && id < BLOCK_COUNT));
        CHECK_EQ_INT(item_food(id), id == ITEM_APPLE ? ITEM_APPLE_FOOD : 0);
        CHECK_EQ_INT(item_tile(id), id == ITEM_APPLE ? TILE_APPLE : -1);
    }
    CHECK_EQ_INT(ITEM_APPLE_FOOD, 4);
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

    hotbar_init(&hb); /* grass, dirt, stone, torch, sand, then empty */
    bag_init(&bag);
    CHECK_EQ_INT(item_give(&hb, &bag, ITEM_APPLE), 1);
    CHECK_EQ_INT(hb.block[5], ITEM_APPLE); /* the first empty hotbar slot */
    CHECK_EQ_INT(hb.block[4], BLOCK_SAND);
    CHECK_EQ_INT(bag.block[0], BLOCK_AIR);
    CHECK_EQ_INT(hb.chosen, 0); /* the chosen slot stays */
    for (s = 0; s < HOTBAR_SLOTS; s++)
        hb.block[s] = BLOCK_STONE;
    hb.block[2] = BLOCK_AIR;
    CHECK_EQ_INT(item_give(&hb, &bag, ITEM_APPLE), 1);
    CHECK_EQ_INT(hb.block[2], ITEM_APPLE);
    /* A full hotbar: the first empty bag slot. */
    bag.block[0] = BLOCK_LOG;
    CHECK_EQ_INT(item_give(&hb, &bag, ITEM_APPLE), 1);
    CHECK_EQ_INT(bag.block[1], ITEM_APPLE);
    CHECK_EQ_INT(bag.block[2], BLOCK_AIR);
    /* All full: nothing changes. */
    for (s = 0; s < BAG_SLOTS; s++)
        bag.block[s] = BLOCK_DIRT;
    CHECK_EQ_INT(item_give(&hb, &bag, ITEM_APPLE), 0);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        CHECK_EQ_INT(hb.block[s], s == 2 ? ITEM_APPLE : BLOCK_STONE);
    for (s = 0; s < BAG_SLOTS; s++)
        CHECK_EQ_INT(bag.block[s], BLOCK_DIRT);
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
    test_lose_all();
}
