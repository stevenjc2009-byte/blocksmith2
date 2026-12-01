#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "item.h"
#include "save.h"
#include "test.h"

/* Row 5-05: world.dat version 7 keeps how many each slot holds, after
 * health and food; a version 6 file (saved before it) reads with a full
 * stack in every slot that holds something. */

#define BAG_AT (48 + HOTBAR_SLOTS)
#define COUNT_AT (BAG_AT + BAG_SLOTS + 6) /* the hotbar's counts, then the bag's */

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

static void sample(SaveInfo *info)
{
    int k;

    memset(info, 0, sizeof *info);
    info->seed = 77u;
    info->x = 1.5f;
    info->y = 66.0f;
    info->z = -2.0f;
    for (k = 0; k < HOTBAR_SLOTS; k++) {
        info->hotbar[k] = (uint8_t)(k + 1);
        info->hotbar_count[k] = (uint8_t)(k * 9 + 1);
    }
    info->hotbar[8] = BLOCK_AIR; /* an empty slot */
    info->hotbar_count[8] = 0;
    info->hotbar[2] = ITEM_APPLE;
    info->hotbar_count[2] = 3;
    info->daytime = 0.25f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_NORMAL;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = BLOCK_AIR;
    info->bag[5] = BLOCK_LOG;
    info->bag_count[5] = STACK_MAX;
    info->bag[26] = BLOCK_COBBLESTONE;
    info->bag_count[26] = 17;
    info->health = 20;
    info->food = 20;
}

/* buf with byte at set to v and the CRC put right: does it read? */
static int reads_with(const uint8_t *buf, int at, uint8_t v)
{
    uint8_t bad[SAVE_INFO_SIZE];
    SaveInfo out;

    memcpy(bad, buf, SAVE_INFO_SIZE);
    bad[at] = v;
    reseal(bad, SAVE_INFO_SIZE);
    return save_info_unpack(bad, SAVE_INFO_SIZE, &out);
}

static void test_round_trip(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE];
    int k, same = 0;

    CHECK_EQ_INT(COUNT_AT, 90);
    CHECK_EQ_INT(COUNT_AT + HOTBAR_SLOTS + BAG_SLOTS + 4, SAVE_INFO_SIZE_V8);
    sample(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 11); /* sto-: version 11 */
    for (k = 0; k < HOTBAR_SLOTS; k++)
        same += buf[COUNT_AT + k] == in.hotbar_count[k];
    for (k = 0; k < BAG_SLOTS; k++)
        same += buf[COUNT_AT + HOTBAR_SLOTS + k] == in.bag_count[k];
    CHECK_EQ_INT(same, HOTBAR_SLOTS + BAG_SLOTS);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.version, 11);
    CHECK_EQ_INT(memcmp(out.hotbar_count, in.hotbar_count, HOTBAR_SLOTS), 0);
    CHECK_EQ_INT(memcmp(out.bag_count, in.bag_count, BAG_SLOTS), 0);
    CHECK_EQ_INT(out.health == 20 && out.food == 20 && out.bag[26] == BLOCK_COBBLESTONE, 1);
}

static void test_counts_checked(void)
{
    SaveInfo in;
    uint8_t buf[SAVE_INFO_SIZE];

    sample(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 0, STACK_MAX), 1);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 0, 1), 1);
    /* Past a full stack, or none in a slot that holds something: refused. */
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 0, STACK_MAX + 1), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 0, 255), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 0, 0), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 2, 0), 0); /* the apple */
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + HOTBAR_SLOTS + 5, STACK_MAX + 1), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + HOTBAR_SLOTS + 5, 0), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + HOTBAR_SLOTS + 26, 0), 0);
    /* Any in an empty slot: refused. */
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + 8, 1), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + HOTBAR_SLOTS + 0, 1), 0);
    CHECK_EQ_INT(reads_with(buf, COUNT_AT + HOTBAR_SLOTS + 25, 3), 0);
}

static void test_version_6(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], v6[SAVE_INFO_SIZE];
    int k, full = 0;
    size_t n;

    sample(&in);
    save_info_pack(&in, buf);
    /* Version 6: the same file up to the counts. Every slot that holds
     * something reads as a full stack, empty ones as none. */
    memcpy(v6, buf, COUNT_AT);
    v6[4] = 6;
    v6[32 + 2] = ITEM_FIRST_V7 + (ITEM_APPLE - ITEM_FIRST); /* its id then */
    reseal(v6, SAVE_INFO_SIZE_V6);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(v6, SAVE_INFO_SIZE_V6, &out), 1);
    CHECK_EQ_INT(out.version, 6);
    for (k = 0; k < HOTBAR_SLOTS; k++)
        full += out.hotbar_count[k] == (in.hotbar[k] == BLOCK_AIR ? 0 : STACK_MAX);
    for (k = 0; k < BAG_SLOTS; k++)
        full += out.bag_count[k] == (in.bag[k] == BLOCK_AIR ? 0 : STACK_MAX);
    CHECK_EQ_INT(full, HOTBAR_SLOTS + BAG_SLOTS);
    CHECK_EQ_INT(memcmp(out.hotbar, in.hotbar, sizeof in.hotbar) == 0 &&
                     memcmp(out.bag, in.bag, sizeof in.bag) == 0,
                 1);
    CHECK_EQ_INT(out.health == 20 && out.food == 20, 1);
    /* Version 7 at version 6's size, version 6 at version 7's, and the
     * sizes between: refused. */
    v6[4] = 7;
    reseal(v6, SAVE_INFO_SIZE_V6);
    CHECK_EQ_INT(save_info_unpack(v6, SAVE_INFO_SIZE_V6, &out), 0);
    memcpy(v6, buf, SAVE_INFO_SIZE);
    v6[4] = 6;
    reseal(v6, SAVE_INFO_SIZE);
    CHECK_EQ_INT(save_info_unpack(v6, SAVE_INFO_SIZE, &out), 0);
    for (n = SAVE_INFO_SIZE_V6 + 1; n < SAVE_INFO_SIZE; n++) {
        memcpy(v6, buf, SAVE_INFO_SIZE);
        reseal(v6, n);
        CHECK_EQ_INT(save_info_unpack(v6, n, &out), 0);
    }
}

void test_save_stacks(void)
{
    test_round_trip();
    test_counts_checked();
    test_version_6();
}
