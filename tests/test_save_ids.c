#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "item.h"
#include "save.h"
#include "test.h"
#include "tool.h"

/* Row 5-09: the items moved from 64 to 128 (item.h) to make room for the
 * blocks to come; overnight 11-30 (ids) moved them again, to 256, so a
 * block may be any byte, and world.dat version 10 keeps each slot's id in
 * 16 bits. A version 8 or 9 file keeps them from 128, a version 7 file (or
 * older) from 64; both read as today's ids, and an id past the old items
 * in such a file is refused. */

#define BAG_AT (48 + HOTBAR_SLOTS)
#define COUNT_AT (BAG_AT + BAG_SLOTS + 6)
#define HIGH_AT (SAVE_INFO_SIZE_V9 - 4) /* version 10: the ids' high bytes */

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

/* id as a file that kept the items from first saved it. */
static int old_id(int id, int first)
{
    return item_is(id) ? id - ITEM_FIRST + first : id;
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

/* in's world as an older version saved it into old (size bytes): buf's
 * bytes up to there, the version, each slot's id a byte with the items
 * from first. */
static void older(const SaveInfo *in, const uint8_t *buf, uint8_t *old, size_t size, int version, int first)
{
    int k;

    memcpy(old, buf, size - 4);
    old[4] = (uint8_t)version;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        old[32 + k] = (uint8_t)old_id(in->hotbar[k], first);
    for (k = 0; k < BAG_SLOTS; k++)
        old[BAG_AT + k] = (uint8_t)old_id(in->bag[k], first);
    reseal(old, size);
}

static int same_slots(const SaveInfo *a, const SaveInfo *b)
{
    return memcmp(a->hotbar, b->hotbar, sizeof a->hotbar) == 0 && memcmp(a->bag, b->bag, sizeof a->bag) == 0 &&
           memcmp(a->hotbar_count, b->hotbar_count, sizeof a->hotbar_count) == 0 &&
           memcmp(a->bag_count, b->bag_count, sizeof a->bag_count) == 0;
}

static void test_ids(void)
{
    CHECK_EQ_INT(ITEM_FIRST, 256);
    CHECK_EQ_INT(BLOCK_COUNT <= 256 && ITEM_END < ITEM_ID_BAD, 1);
    CHECK_EQ_INT(ITEM_END_V7 - ITEM_FIRST_V7, ITEM_CHARCOAL - ITEM_FIRST); /* the same items; charcoal since (row 5-09) */
    CHECK_EQ_INT(ITEM_END_V9 - ITEM_FIRST_V9, ITEM_FISHING_ROD - ITEM_FIRST); /* every item there was then was saved from 128 (sto-: the rod and after since) */
    CHECK_EQ_INT(item_slot_ok(ITEM_FIRST_V7), 1); /* 64 is a door's id now (row 5-10); a version 7 save still reads it as the old item */
    CHECK_EQ_INT(item_slot_ok(BLOCK_COUNT), BLOCK_COUNT == ITEM_FIRST);
    CHECK_EQ_INT(item_slot_ok(ITEM_FIRST - 1), ITEM_FIRST - 1 < BLOCK_COUNT);
    CHECK_EQ_INT(item_slot_ok(ITEM_END) || item_slot_ok(ITEM_ID_BAD), 0);
    CHECK_EQ_INT(item_slot_from_byte(BLOCK_DIRT, ITEM_FIRST_V9, ITEM_END_V9), BLOCK_DIRT);
    CHECK_EQ_INT(item_slot_from_byte(127, ITEM_FIRST_V9, ITEM_END_V9), 127);
    CHECK_EQ_INT(item_slot_from_byte(128, ITEM_FIRST_V9, ITEM_END_V9), ITEM_APPLE);
    CHECK_EQ_INT(item_slot_from_byte(167, ITEM_FIRST_V9, ITEM_END_V9), ITEM_FISHING_ROD - 1);
    CHECK_EQ_INT(item_slot_from_byte(168, ITEM_FIRST_V9, ITEM_END_V9), ITEM_ID_BAD);
    CHECK_EQ_INT(item_slot_from_byte(255, ITEM_FIRST_V9, ITEM_END_V9), ITEM_ID_BAD);
    CHECK_EQ_INT(item_slot_from_byte(65, ITEM_FIRST_V7, ITEM_END_V7), ITEM_STICK);
}

/* Version 10: every id in 16 bits, its low byte where version 9 kept the
 * byte and its high byte after the bed. */
static void test_v10(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE];
    int big = BLOCK_COUNT > 200 ? 200 : BLOCK_COUNT - 1; /* the highest block there is, 200 once there are that many */
    int k, hi = 0;

    sample(&in);
    in.hotbar[2] = (uint16_t)big;
    in.hotbar_count[2] = 1;
    in.bag[7] = ITEM_END - 1;
    in.bag_count[7] = 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 11); /* sto-: version 11 keeps them as 10 did */
    CHECK_EQ_INT(buf[32] == (ITEM_STICK & 0xFF) && buf[HIGH_AT] == ITEM_STICK >> 8, 1);
    CHECK_EQ_INT(buf[34] == big && buf[HIGH_AT + 2] == 0, 1);
    CHECK_EQ_INT(buf[BAG_AT + 7] == ((ITEM_END - 1) & 0xFF) && buf[HIGH_AT + HOTBAR_SLOTS + 7] == (ITEM_END - 1) >> 8, 1);
    for (k = 0; k < HOTBAR_SLOTS + BAG_SLOTS; k++)
        hi += buf[HIGH_AT + k];
    CHECK_EQ_INT(hi, 4 + ((ITEM_END - 1) >> 8)); /* the stick, shovel, apple, pickaxe and the last item */
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.version, 11);
    CHECK_EQ_INT(same_slots(&in, &out), 1);
    CHECK_EQ_INT(out.hotbar[2] == big && out.bag[7] == ITEM_END - 1, 1);

    /* Block 200, saved before there is one: never an old item, refused. */
    in.hotbar[2] = 200;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[34] == 200 && buf[HIGH_AT + 2] == 0, 1);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 200 < BLOCK_COUNT);
    /* A high byte that makes an id past the items: refused. */
    buf[34] = (uint8_t)ITEM_END;
    buf[HIGH_AT + 2] = (uint8_t)(ITEM_END >> 8);
    reseal(buf, sizeof buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    buf[34] = 0xFF;
    buf[HIGH_AT + 2] = 0xFF; /* ITEM_ID_BAD */
    reseal(buf, sizeof buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
}

/* Versions 8 and 9: the items from 128, a byte each. */
static void test_v9(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], v9[SAVE_INFO_SIZE_V9], v8[SAVE_INFO_SIZE_V8];

    sample(&in);
    in.bag[6] = ITEM_FISHING_ROD - 1; /* the twice-upgraded stone hoe was 167 */
    in.bag_count[6] = 1;
    save_info_pack(&in, buf);
    older(&in, buf, v9, sizeof v9, 9, ITEM_FIRST_V9);
    CHECK_EQ_INT(v9[32] == 129 && v9[BAG_AT + 6] == 167, 1); /* a stick was 129 */
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(v9, sizeof v9, &out), 1);
    CHECK_EQ_INT(out.version, 9);
    CHECK_EQ_INT(same_slots(&in, &out), 1);
    older(&in, buf, v8, sizeof v8, 8, ITEM_FIRST_V9);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(v8, sizeof v8, &out), 1);
    CHECK_EQ_INT(out.version, 8);
    CHECK_EQ_INT(same_slots(&in, &out), 1);

    /* 168, past the old items, refused; and so is 255. */
    v9[COUNT_AT + 3] = 1;
    v9[32 + 3] = ITEM_END_V9;
    reseal(v9, sizeof v9);
    CHECK_EQ_INT(save_info_unpack(v9, sizeof v9, &out), 0);
    v9[32 + 3] = 255;
    reseal(v9, sizeof v9);
    CHECK_EQ_INT(save_info_unpack(v9, sizeof v9, &out), 0);
    v9[32 + 3] = 133; /* a stone pickaxe */
    reseal(v9, sizeof v9);
    CHECK_EQ_INT(save_info_unpack(v9, sizeof v9, &out) && out.hotbar[3] == ITEM_STONE_PICKAXE, 1);
    /* Version 10 at version 9's size: refused. */
    v9[4] = 10;
    reseal(v9, sizeof v9);
    CHECK_EQ_INT(save_info_unpack(v9, sizeof v9, &out), 0);
}

static void test_v7(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], v7[SAVE_INFO_SIZE_V8];

    sample(&in);
    save_info_pack(&in, buf);
    /* The same world saved by version 7: the items from 64, no bed. */
    older(&in, buf, v7, sizeof v7, 7, ITEM_FIRST_V7);
    CHECK_EQ_INT(v7[32], 65); /* a stick was 65 */
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 1);
    CHECK_EQ_INT(out.version, 7);
    CHECK_EQ_INT(same_slots(&in, &out), 1);

    /* One more in the fourth hotbar slot (count 1): 72, past the old
     * items, or 128 (where version 9 kept them) is refused; 65 reads as a
     * stick. */
    v7[COUNT_AT + 3] = 1;
    v7[32 + 3] = ITEM_END_V7;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
    v7[32 + 3] = ITEM_FIRST_V9;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
    v7[32 + 3] = 65;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out) && out.hotbar[3] == ITEM_STICK, 1);
    /* The same in the bag: 128 refused, 66 a wood pickaxe. */
    v7[COUNT_AT + HOTBAR_SLOTS + 4] = 1;
    v7[BAG_AT + 4] = ITEM_FIRST_V9;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out), 0);
    v7[BAG_AT + 4] = 66;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(save_info_unpack(v7, sizeof v7, &out) && out.bag[4] == ITEM_WOOD_PICKAXE, 1);
    /* Version 8 with 65: block 65 if one can be held there, never a stick. */
    v7[4] = 8;
    reseal(v7, sizeof v7);
    CHECK_EQ_INT(!save_info_unpack(v7, sizeof v7, &out) || out.hotbar[3] == 65, 1);
}

void test_save_ids(void)
{
    test_ids();
    test_v10();
    test_v9();
    test_v7();
}
