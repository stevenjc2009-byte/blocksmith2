#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "item.h"
#include "save.h"
#include "test.h"
#include "tool.h"

/* Row 5-09: the items moved from 64 to 128 (item.h) to make room for the
 * blocks to come. world.dat version 8 keeps them there; a version 7 file
 * (or older) keeps them from 64 and reads as today's ids, and an id past
 * the old items in such a file is refused. */

#define BAG_AT (48 + HOTBAR_SLOTS)
#define COUNT_AT (BAG_AT + BAG_SLOTS + 6)

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void reseal(uint8_t *p, size_t size)
{
    put32(p + size - 4, save_crc32(p, size - 4));
}

static int old_id(int id)
{
    return item_is(id) ? id - ITEM_FIRST + ITEM_FIRST_V7 : id;
}

static void sample(SaveInfo *info)
{
    int k;

    memset(info, 0, sizeof *info);
    info->seed = 5u;
    info->y = 70.0f;
    info->daytime = 0.5f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_NORMAL;
    info->health = 20;
    info->food = 20;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = BLOCK_AIR;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = BLOCK_AIR;
    info->hotbar[0] = ITEM_STICK;
    info->hotbar_count[0] = 12;
    info->hotbar[1] = BLOCK_CRAFTING_TABLE;
    info->hotbar_count[1] = 1;
    info->hotbar[8] = ITEM_STONE_SHOVEL;
    info->hotbar_count[8] = TOOL_STONE_USES;
    info->bag[0] = ITEM_APPLE;
    info->bag_count[0] = 2;
    info->bag[BAG_SLOTS - 1] = ITEM_STONE_PICKAXE;
    info->bag_count[BAG_SLOTS - 1] = 100;
}

static void test_ids(void)
{
    CHECK_EQ_INT(ITEM_FIRST, 128);
    CHECK_EQ_INT(ITEM_END <= 256 && BLOCK_COUNT <= 128, 1);
    CHECK_EQ_INT(ITEM_END_V7 - ITEM_FIRST_V7, ITEM_CHARCOAL - ITEM_FIRST); /* the same items; charcoal since (row 5-09) */
    CHECK_EQ_INT(item_slot_ok(ITEM_FIRST_V7), 1); /* 64 is a door's id now (row 5-10); a version 7 save still reads it as the old item */
    CHECK_EQ_INT(item_slot_ok(BLOCK_COUNT), 0);
    CHECK_EQ_INT(item_slot_ok(ITEM_FIRST - 1), 0);
}

static void test_v7(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], v7[SAVE_INFO_SIZE_V8];
    int k;

    sample(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 9);
    CHECK_EQ_INT(buf[32] == ITEM_STICK && buf[BAG_AT] == ITEM_APPLE, 1);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[0] == ITEM_STICK && out.bag[BAG_SLOTS - 1] == ITEM_STONE_PICKAXE, 1);

    /* The same world saved by version 7: the items from 64, no bed. */
    memcpy(v7, buf, sizeof v7 - 4);
    v7[4] = 7;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        v7[32 + k] = (uint8_t)old_id(in.hotbar[k]);
    for (k = 0; k < BAG_SLOTS; k++)
        v7[BAG_AT + k] = (uint8_t)old_id(in.bag[k]);
    CHECK_EQ_INT(v7[32], 65); /* a stick was 65 */
    reseal(v7, sizeof v7);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 1);
    CHECK_EQ_INT(out.version, 7);
    CHECK_EQ_INT(memcmp(out.hotbar, in.hotbar, HOTBAR_SLOTS), 0);
    CHECK_EQ_INT(memcmp(out.bag, in.bag, BAG_SLOTS), 0);
    CHECK_EQ_INT(memcmp(out.hotbar_count, in.hotbar_count, HOTBAR_SLOTS), 0);
    CHECK_EQ_INT(out.bag_count[BAG_SLOTS - 1], 100);

    /* One more in the fourth hotbar slot (count 1): 72, past the old
     * items, or today's 128 is refused; 65 reads as a stick. */
    v7[COUNT_AT + 3] = 1;
    v7[32 + 3] = ITEM_END_V7;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
    v7[32 + 3] = ITEM_FIRST;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
    v7[32 + 3] = 65;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out) && out.hotbar[3] == ITEM_STICK, 1);
    /* The same in the bag: 128 refused, 66 a wood pickaxe. */
    v7[COUNT_AT + HOTBAR_SLOTS + 4] = 1;
    v7[BAG_AT + 4] = ITEM_FIRST;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
    v7[BAG_AT + 4] = 66;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out) && out.bag[4] == ITEM_WOOD_PICKAXE, 1);
    /* Version 8 with an old id: refused (65 is nothing now). */
    v7[4] = 8;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
}

void test_save_ids(void)
{
    test_ids();
    test_v7();
}
