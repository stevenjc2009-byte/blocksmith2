#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "save.h"
#include "test.h"

/* Row 5-02: world.dat version 5 keeps the bag; a version 4 file (saved
 * before it) reads with an empty bag, and says which version it was.
 * Version 6 (row 5-04, test_save_life.c) keeps it the same way. */

#define BAG_AT (48 + HOTBAR_SLOTS) /* the bag's first byte in world.dat */
#define BAG_COUNT_AT (BAG_AT + BAG_SLOTS + 6 + HOTBAR_SLOTS) /* its counts (row 5-05) */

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
    info->seed = 31337u;
    info->x = 4.5f;
    info->y = 66.0f;
    info->z = -8.25f;
    info->yaw = 1.0f;
    info->pitch = 0.25f;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = (uint8_t)((k + 2) % BLOCK_COUNT);
    info->chosen = 3;
    info->daytime = 0.75f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_ONE_CHANCE;
    for (k = 0; k < BAG_SLOTS; k++) /* every block there is, then again */
        info->bag[k] = (uint8_t)((k * 5 + 3) % BLOCK_COUNT);
    for (k = 0; k < HOTBAR_SLOTS; k++) /* one of each (row 5-05) */
        info->hotbar_count[k] = info->hotbar[k] != BLOCK_AIR;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag_count[k] = info->bag[k] != BLOCK_AIR;
}

static void test_bag_kept(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], bad[SAVE_INFO_SIZE];
    /* blk-: past the last block, whatever BLOCK_COUNT is (none past it at 256) */
    static const uint8_t wrong[3] = { (uint8_t)BLOCK_COUNT, (uint8_t)((BLOCK_COUNT + 255) / 2), 255 };
    int k, n, refused = 0, expect = 0;

    CHECK_EQ_INT(SAVE_INFO_SIZE_V5, 88);
    CHECK_EQ_INT(BAG_AT + BAG_SLOTS + 4, SAVE_INFO_SIZE_V5);
    sample(&in);
    in.version = 1; /* not packed: every file says 10 */
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 12); /* sto-: version 11 */
    for (k = 0, n = 0; k < BAG_SLOTS; k++) /* the ids' low bytes (overnight 11-30: ids) */
        n += buf[BAG_AT + k] == (in.bag[k] & 0xFF);
    CHECK_EQ_INT(n, BAG_SLOTS);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(memcmp(out.bag, in.bag, sizeof in.bag), 0);
    CHECK_EQ_INT(out.version, 12);
    CHECK_EQ_INT(out.rules.death, DEATH_ONE_CHANCE);
    CHECK_EQ_INT(memcmp(out.hotbar, in.hotbar, sizeof in.hotbar) == 0 && out.chosen == 3, 1);
    /* Water in a bag slot is a block like any other here: bag_load() takes
     * it out. */
    in.bag[9] = BLOCK_WATER;
    in.bag_count[9] = 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out) && out.bag[9] == BLOCK_WATER, 1);
    /* A bag slot with no such block, first, middle or last: refused, even
     * with a good CRC. */
    for (k = 0; k < BAG_SLOTS; k += 13)
        for (n = 0; n < 3; n++) {
            memcpy(bad, buf, sizeof bad);
            bad[BAG_AT + k] = wrong[n];
            reseal(bad, sizeof bad);
            refused += !save_info_unpack(bad, sizeof bad, &out);
            expect += !block_id_ok(wrong[n]) || wrong[n] == BLOCK_AIR; /* WORLD-3: 256 wraps to air, which no counted slot holds */
        }
    CHECK_EQ_INT(refused, expect);
    CHECK_EQ_INT(expect == 9 || BLOCK_COUNT == 256, 1);
    /* The highest block there is still reads. */
    memcpy(bad, buf, sizeof bad);
    bad[BAG_AT + 26] = BLOCK_COUNT - 1;
    bad[BAG_COUNT_AT + 26] = 1;
    reseal(bad, sizeof bad);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out) && out.bag[26] == BLOCK_COUNT - 1, 1);
}

/* A world.dat saved before row 5-02: version 4, no bag. */
static void test_v4(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE_V4];
    int k, empty = 1;
    size_t n;

    sample(&in);
    save_info_pack(&in, buf);
    memcpy(old, buf, SAVE_INFO_SIZE_V4 - 4); /* all but the bag and CRC */
    old[4] = 4;
    reseal(old, sizeof old);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 1);
    for (k = 0; k < BAG_SLOTS; k++)
        empty &= out.bag[k] == BLOCK_AIR;
    CHECK_EQ_INT(empty, 1);
    CHECK_EQ_INT(out.version, 4);
    CHECK_EQ_INT(out.rules.mode == GAMEMODE_SURVIVAL && out.rules.death == DEATH_ONE_CHANCE, 1);
    CHECK_EQ_INT(out.seed == in.seed && out.chosen == 3 && out.daytime == 0.75f, 1);
    CHECK_EQ_INT(memcmp(out.hotbar, in.hotbar, sizeof in.hotbar), 0);
    /* Version 5 at version 4's size, version 4 at version 7's, and the
     * sizes between version 4's and 5's: refused. */
    old[4] = 5;
    reseal(old, sizeof old);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 0);
    buf[4] = 4;
    reseal(buf, sizeof buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    for (n = SAVE_INFO_SIZE_V4 + 1; n < SAVE_INFO_SIZE_V5; n++) {
        buf[4] = 5;
        reseal(buf, n);
        CHECK_EQ_INT(save_info_unpack(buf, n, &out), 0);
    }
}

/* Every older version says which it was. */
static void test_versions(void)
{
    static const size_t sizes[4] = { SAVE_INFO_SIZE_V1, SAVE_INFO_SIZE_V2, SAVE_INFO_SIZE_V3,
                                     SAVE_INFO_SIZE_V4 };
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE];
    int v, right = 0;

    sample(&in);
    in.weather.left = 10.0f; /* a spell any version can hold */
    save_info_pack(&in, buf);
    for (v = 1; v <= 4; v++) {
        memcpy(old, buf, sizes[v - 1] - 4);
        old[4] = (uint8_t)v;
        reseal(old, sizes[v - 1]);
        out.version = 0;
        right += save_info_unpack(old, sizes[v - 1], &out) && out.version == v &&
                 out.bag[0] == BLOCK_AIR && out.bag[BAG_SLOTS - 1] == BLOCK_AIR;
    }
    CHECK_EQ_INT(right, 4);
}

void test_save_bag(void)
{
    test_bag_kept();
    test_v4();
    test_versions();
}
