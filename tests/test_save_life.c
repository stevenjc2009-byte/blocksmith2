#include <math.h>
#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "item.h"
#include "save.h"
#include "survival.h"
#include "test.h"

/* Row 5-04: world.dat version 6 keeps health, food and the hunger clock,
 * and a slot may hold an item; a version 5 file (saved before it) reads
 * with both bars full. Row 5-05 put the stack counts after them, as
 * version 7 (test_save_stacks.c). */

#define BAG_AT (48 + HOTBAR_SLOTS)
#define LIFE_AT (BAG_AT + BAG_SLOTS) /* health, food, the hunger clock */

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static void put_float(uint8_t *p, float f)
{
    uint32_t v;

    memcpy(&v, &f, 4);
    put32(p, v);
}

static void reseal(uint8_t *p, size_t size)
{
    put32(p + size - 4, save_crc32(p, size - 4));
}

static void sample(SaveInfo *info)
{
    int k;

    memset(info, 0, sizeof *info);
    info->seed = 2026u;
    info->x = -3.5f;
    info->y = 70.0f;
    info->z = 12.0f;
    info->yaw = 0.5f;
    info->pitch = -0.25f;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = (uint8_t)(k + 1);
    info->hotbar[7] = ITEM_APPLE;
    info->chosen = 7;
    info->daytime = 0.5f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_KEEP_ITEMS;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = BLOCK_AIR;
    info->bag[4] = ITEM_APPLE;
    info->bag[5] = BLOCK_LOG;
    info->bag[20] = BLOCK_DIRT;
    info->health = 7;
    info->food = 13;
    info->hunger = 33.5f;
    for (k = 0; k < HOTBAR_SLOTS; k++) /* row 5-05 */
        info->hotbar_count[k] = info->hotbar[k] != BLOCK_AIR;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag_count[k] = info->bag[k] != BLOCK_AIR;
    info->bag_count[4] = 2;
    info->bag_count[5] = 64;
}

/* buf with byte at set to v and the CRC put right: does it read? */
static int reads_with(const uint8_t *buf, int at, uint8_t v)
{
    uint8_t bad[SAVE_INFO_SIZE];
    SaveInfo out;

    memcpy(bad, buf, sizeof bad);
    bad[at] = v;
    reseal(bad, sizeof bad);
    return save_info_unpack(bad, sizeof bad, &out);
}

/* buf with slot k's id (its low byte at lo, its high byte after the bed)
 * set to id and the CRC put right: does it read? (overnight 11-30: ids) */
static int reads_with_id(const uint8_t *buf, int lo, int k, int id)
{
    uint8_t bad[SAVE_INFO_SIZE];
    SaveInfo out;

    memcpy(bad, buf, sizeof bad);
    bad[lo] = (uint8_t)id;
    bad[SAVE_INFO_SIZE_V9 - 4 + k] = (uint8_t)(id >> 8);
    reseal(bad, sizeof bad);
    return save_info_unpack(bad, sizeof bad, &out);
}

static int reads_with_hunger(const uint8_t *buf, float hunger)
{
    uint8_t bad[SAVE_INFO_SIZE];
    SaveInfo out;

    memcpy(bad, buf, sizeof bad);
    put_float(bad + LIFE_AT + 2, hunger);
    reseal(bad, sizeof bad);
    return save_info_unpack(bad, sizeof bad, &out);
}

static void test_life_kept(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE];

    CHECK_EQ_INT(SAVE_INFO_SIZE_V6, 94);
    CHECK_EQ_INT(LIFE_AT + 6 + 4, SAVE_INFO_SIZE_V6);
    CHECK_EQ_INT(LIFE_AT + 6 + HOTBAR_SLOTS + BAG_SLOTS + 4, SAVE_INFO_SIZE_V8);
    sample(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 12); /* sto-: version 11 */
    CHECK_EQ_INT(buf[LIFE_AT] == 7 && buf[LIFE_AT + 1] == 13, 1);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.version, 12);
    CHECK_EQ_INT(out.health == 7 && out.food == 13 && out.hunger == 33.5f, 1);
    /* An apple in a slot of each reads back as one. */
    CHECK_EQ_INT(out.hotbar[7] == ITEM_APPLE && out.chosen == 7, 1);
    CHECK_EQ_INT(out.bag[4] == ITEM_APPLE && out.bag[5] == BLOCK_LOG, 1);
    CHECK_EQ_INT(out.rules.death, DEATH_KEEP_ITEMS);
    /* Dead (health 0, as a ONE CHANCE world is left) and starving read. */
    CHECK_EQ_INT(reads_with(buf, LIFE_AT, 0), 1);
    CHECK_EQ_INT(reads_with(buf, LIFE_AT + 1, 0), 1);
    CHECK_EQ_INT(reads_with(buf, LIFE_AT, SURVIVAL_MAX), 1);
    /* Past full, either: refused. */
    CHECK_EQ_INT(reads_with(buf, LIFE_AT, SURVIVAL_MAX + 1), 0);
    CHECK_EQ_INT(reads_with(buf, LIFE_AT, 255), 0);
    CHECK_EQ_INT(reads_with(buf, LIFE_AT + 1, SURVIVAL_MAX + 1), 0);
    /* The hunger clock: 0 up to a minute, not a minute, not below 0, not NaN. */
    CHECK_EQ_INT(reads_with_hunger(buf, 0.0f), 1);
    CHECK_EQ_INT(reads_with_hunger(buf, 59.9f), 1);
    CHECK_EQ_INT(reads_with_hunger(buf, SURVIVAL_HUNGER_S), 0);
    CHECK_EQ_INT(reads_with_hunger(buf, -0.5f), 0);
    CHECK_EQ_INT(reads_with_hunger(buf, NAN), 0);
    /* Slot bytes: the items there are, and blocks, read; others don't. */
    CHECK_EQ_INT(reads_with_id(buf, 32 + 2, 2, ITEM_END - 1), 1);
    CHECK_EQ_INT(reads_with_id(buf, 32 + 2, 2, ITEM_END), 0);
    CHECK_EQ_INT(reads_with_id(buf, 32 + 2, 2, ITEM_FIRST - 1), ITEM_FIRST - 1 < BLOCK_COUNT);
    CHECK_EQ_INT(reads_with_id(buf, 32 + 2, 2, TEST_NO_BLOCK), 0); /* blk- */
    CHECK_EQ_INT(reads_with_id(buf, BAG_AT + 20, HOTBAR_SLOTS + 20, ITEM_APPLE), 1);
    CHECK_EQ_INT(reads_with_id(buf, BAG_AT + 20, HOTBAR_SLOTS + 20, ITEM_END), 0);
    CHECK_EQ_INT(reads_with_id(buf, BAG_AT + 20, HOTBAR_SLOTS + 20, TEST_NO_BLOCK), 0);
}

/* A world.dat saved before row 5-04: version 5, no health or food. */
static void test_v5(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE_V5];
    size_t n;

    sample(&in);
    in.hotbar[7] = BLOCK_DIRT; /* no items before row 5-04 */
    in.bag[4] = BLOCK_DIRT;
    save_info_pack(&in, buf);
    memcpy(old, buf, SAVE_INFO_SIZE_V5 - 4); /* all but health, food and CRC */
    old[4] = 5;
    reseal(old, sizeof old);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 1);
    CHECK_EQ_INT(out.version, 5);
    CHECK_EQ_INT(out.health == SURVIVAL_MAX && out.food == SURVIVAL_MAX && out.hunger == 0.0f, 1);
    CHECK_EQ_INT(out.bag[5] == BLOCK_LOG && out.bag[4] == BLOCK_DIRT, 1);
    CHECK_EQ_INT(out.rules.death == DEATH_KEEP_ITEMS && out.chosen == 7, 1);
    /* Version 6 at version 5's size, version 5 at version 6's, and the
     * sizes between: refused (version 7, row 5-05: test_save_stacks.c). */
    old[4] = 6;
    reseal(old, sizeof old);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 0);
    buf[4] = 5;
    reseal(buf, SAVE_INFO_SIZE_V6);
    CHECK_EQ_INT(save_info_unpack(buf, SAVE_INFO_SIZE_V6, &out), 0);
    for (n = SAVE_INFO_SIZE_V5 + 1; n < SAVE_INFO_SIZE_V6; n++) {
        buf[4] = 6;
        reseal(buf, n);
        CHECK_EQ_INT(save_info_unpack(buf, n, &out), 0);
    }
}

void test_save_life(void)
{
    test_life_kept();
    test_v5();
}
