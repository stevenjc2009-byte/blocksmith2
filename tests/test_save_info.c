#include <math.h>
#include <stdint.h>
#include <string.h>

#include "block.h"
#include "item.h"
#include "save.h"
#include "sky.h"
#include "test.h"

/* Row 2-04: world.dat packed and read back, and refused when it is wrong;
 * rows 2-06, 3-06, 5-01 and 5-02: its older versions still read (split from
 * test_save.c, 400-line rule). */

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* A new CRC on the end of a packed file, after a test changed it. */
static void reseal(uint8_t *p, size_t size)
{
    put32(p + size - 4, save_crc32(p, size - 4));
}

static void sample_info(SaveInfo *info)
{
    int k;

    info->seed = 0xDEADBEEFu;
    info->x = -1234.5f;
    info->y = 67.25f;
    info->z = 89012.125f;
    info->yaw = 5.5f;
    info->pitch = -1.25f;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = (uint8_t)(k % BLOCK_COUNT);
    info->chosen = 8;
    info->daytime = 0.6875f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_KEEP_ITEMS; /* not a new world's, so a lost one shows */
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = (uint8_t)((k * 7 + 1) % BLOCK_COUNT);
    info->health = 13; /* row 5-04: not a new world's either */
    info->food = 7;
    info->hunger = 21.5f;
    for (k = 0; k < HOTBAR_SLOTS; k++) /* row 5-05: a different count in each */
        info->hotbar_count[k] = info->hotbar[k] == BLOCK_AIR ? 0 : (uint8_t)(k * 7 % STACK_MAX + 1);
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag_count[k] = info->bag[k] == BLOCK_AIR ? 0 : (uint8_t)(k * 5 % STACK_MAX + 1);
    info->bed = 1; /* row 5-10: a bed far off */
    info->bed_x = -70001;
    info->bed_y = 61;
    info->bed_z = 123456;
    info->xp_level = 12; /* sto-: of 31 to level 13 */
    info->xp_points = 30;
}

/* The bag of a world.dat saved before row 5-02: empty. */
static void no_bag(SaveInfo *info)
{
    memset(info->bag, BLOCK_AIR, sizeof info->bag);
    memset(info->bag_count, 0, sizeof info->bag_count);
}

/* Health and food of a world.dat saved before row 5-04: full, the
 * hunger clock at 0. */
static void full_life(SaveInfo *info)
{
    int k;

    info->health = 20;
    info->food = 20;
    info->hunger = 0.0f;
    for (k = 0; k < HOTBAR_SLOTS; k++) /* and no counts before row 5-05: full stacks */
        info->hotbar_count[k] = info->hotbar[k] == BLOCK_AIR ? 0 : STACK_MAX;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag_count[k] = info->bag[k] == BLOCK_AIR ? 0 : STACK_MAX;
    info->bed = 0; /* nor a bed before row 5-10 */
    info->bed_x = info->bed_y = info->bed_z = 0;
    info->xp_level = info->xp_points = 0; /* sto- */
}

static int info_equal(const SaveInfo *a, const SaveInfo *b)
{
    return a->seed == b->seed && a->x == b->x && a->y == b->y && a->z == b->z &&
           a->yaw == b->yaw && a->pitch == b->pitch &&
           memcmp(a->hotbar, b->hotbar, sizeof a->hotbar) == 0 && a->chosen == b->chosen &&
           a->daytime == b->daytime && a->rules.mode == b->rules.mode &&
           a->rules.death == b->rules.death && memcmp(a->bag, b->bag, sizeof a->bag) == 0 &&
           a->health == b->health && a->food == b->food && a->hunger == b->hunger &&
           memcmp(a->hotbar_count, b->hotbar_count, HOTBAR_SLOTS) == 0 &&
           memcmp(a->bag_count, b->bag_count, BAG_SLOTS) == 0 && a->bed == b->bed &&
           a->bed_x == b->bed_x && a->bed_y == b->bed_y && a->bed_z == b->bed_z;
}

static void test_info(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], bad[SAVE_INFO_SIZE];
    float nan = NAN, inf = INFINITY;
    size_t i;
    int flips_caught = 0;
    const float times[4] = { NAN, -0.01f, 8.0f, 9.5f }; /* overnight 11-30: 8 moon days */

    sample_info(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(memcmp(buf, "BS2W", 4), 0);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(info_equal(&in, &out), 1);
    /* Every single bit flipped is caught. */
    for (i = 0; i < SAVE_INFO_SIZE * 8; i++) {
        memcpy(bad, buf, sizeof bad);
        bad[i / 8] ^= (uint8_t)(1u << (i % 8));
        flips_caught += !save_info_unpack(bad, sizeof bad, &out);
    }
    CHECK_EQ_INT(flips_caught, SAVE_INFO_SIZE * 8);
    /* With a good CRC: resealing alone still reads... */
    memcpy(bad, buf, sizeof bad);
    reseal(bad, sizeof bad);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 1);
    /* ...but another version, a chosen slot past the last, a slot with no
     * such block, or a number that is not finite does not. */
    for (i = 1; i <= 11; i++) { /* versions 1 to 11 at version 12's size (MECH-1/27) */
        memcpy(bad, buf, sizeof bad);
        bad[4] = (uint8_t)i;
        reseal(bad, sizeof bad);
        CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    }
    memcpy(bad, buf, sizeof bad);
    bad[3] = 'S'; /* another file's mark, "BS2S" */
    reseal(bad, sizeof bad);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    memcpy(bad, buf, sizeof bad);
    bad[32 + HOTBAR_SLOTS] = HOTBAR_SLOTS;
    reseal(bad, sizeof bad);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    memcpy(bad, buf, sizeof bad);
    bad[32 + 4] = (uint8_t)ITEM_END; /* id 255 is a block now (WORLD-3): an id past every item */
    bad[SAVE_INFO_SIZE_V9 - 4 + 4] = (uint8_t)(ITEM_END >> 8); /* its high byte (save_info.c's HIGH_AT) */
    reseal(bad, sizeof bad);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    for (i = 0; i < 5; i++) {
        memcpy(bad, buf, sizeof bad);
        memcpy(bad + 12 + 4 * i, i % 2 ? &inf : &nan, 4);
        reseal(bad, sizeof bad);
        CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    }
    /* The time of day: 0 (sunrise) and 7.5 (the moon's last day, overnight
     * 11-30) read; not a number, below 0, or SKY_MOON_DAYS and up does not. */
    memcpy(bad, buf, sizeof bad);
    memset(bad + 33 + HOTBAR_SLOTS, 0, 4);
    reseal(bad, sizeof bad);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out) && out.daytime == 0.0f, 1);
    {
        const float last = 7.5f;

        memcpy(bad + 33 + HOTBAR_SLOTS, &last, 4);
        reseal(bad, sizeof bad);
        CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out) && out.daytime == 7.5f, 1);
    }
    for (i = 0; i < 4; i++) {
        memcpy(bad, buf, sizeof bad);
        memcpy(bad + 33 + HOTBAR_SLOTS, &times[i], 4);
        reseal(bad, sizeof bad);
        CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    }
    /* A failed read leaves *info as it was. */
    memset(&out, 0, sizeof out);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    CHECK_EQ_INT(out.seed == 0 && out.chosen == 0, 1);
}

/* A world.dat saved before row 3-02: version 1, SAVE_INFO_SIZE_V1 bytes,
 * no time of day. It reads, at a new world's time of day; version 2 at its
 * size, a size between, a version 2 file cut short and nothing do not. */
static void test_info_v1(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE_V1];

    sample_info(&in);
    save_info_pack(&in, buf);
    memcpy(old, buf, SAVE_INFO_SIZE_V1 - 4); /* all but the time of day and CRC */
    old[4] = 1;
    reseal(old, sizeof old);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 1);
    CHECK_NEAR(out.daytime, SKY_NEW_WORLD, 0.0);
    CHECK_EQ_INT(out.rules.mode == GAMEMODE_SURVIVAL && out.rules.death == DEATH_NORMAL, 1);
    in.daytime = SKY_NEW_WORLD;
    gamerules_new(&in.rules);
    no_bag(&in);
    full_life(&in);
    CHECK_EQ_INT(info_equal(&in, &out), 1);
    old[4] = 2;
    reseal(old, sizeof old);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 0);
    CHECK_EQ_INT(save_info_unpack(buf, SAVE_INFO_SIZE_V1 + 1, &out), 0);
    CHECK_EQ_INT(save_info_unpack(buf, SAVE_INFO_SIZE_V1, &out), 0);
    CHECK_EQ_INT(save_info_unpack(buf, 0, &out), 0);
}

/* Row 5-01: world.dat keeps the game mode and death rule (from version 4). */
static void test_info_rules(void)
{
    static const uint8_t bad_mode[3] = { GAMEMODE_COUNT, 7, 255 };
    static const uint8_t bad_death[3] = { DEATH_COUNT, 4, 255 };
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE_V3];
    int m, d, kept = 0, refused = 0;
    size_t n;

    CHECK_EQ_INT(SAVE_INFO_SIZE_V4, 61);
    CHECK_EQ_INT(SAVE_INFO_SIZE_V3, 59);
    sample_info(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[4], 12); /* MECH-1/27 */
    CHECK_EQ_INT(buf[46 + HOTBAR_SLOTS], GAMEMODE_SURVIVAL);
    CHECK_EQ_INT(buf[47 + HOTBAR_SLOTS], DEATH_KEEP_ITEMS);
    /* Every mode and rule reads back as it was, but a creative world's
     * rule, which reads as NORMAL (it is never hurt). */
    for (m = 0; m < GAMEMODE_COUNT; m++)
        for (d = 0; d < DEATH_COUNT; d++) {
            in.rules.mode = (GameMode)m;
            in.rules.death = (DeathRule)d;
            save_info_pack(&in, buf);
            memset(&out, 0x5A, sizeof out);
            if (!save_info_unpack(buf, sizeof buf, &out))
                continue;
            in.rules.death = m == GAMEMODE_CREATIVE ? DEATH_NORMAL : (DeathRule)d;
            kept += info_equal(&in, &out);
        }
    CHECK_EQ_INT(kept, GAMEMODE_COUNT * DEATH_COUNT);
    /* No such mode or rule: refused, even with a good CRC. */
    sample_info(&in);
    save_info_pack(&in, buf);
    for (n = 0; n < 3; n++) {
        uint8_t bad[SAVE_INFO_SIZE];

        memcpy(bad, buf, sizeof bad);
        bad[46 + HOTBAR_SLOTS] = bad_mode[n];
        reseal(bad, sizeof bad);
        refused += !save_info_unpack(bad, sizeof bad, &out);
        memcpy(bad, buf, sizeof bad);
        bad[47 + HOTBAR_SLOTS] = bad_death[n];
        reseal(bad, sizeof bad);
        refused += !save_info_unpack(bad, sizeof bad, &out);
    }
    CHECK_EQ_INT(refused, 6);
    /* A world.dat saved before row 5-01 (version 3): survival, NORMAL,
     * everything else as it was, the weather too. */
    in.weather.raining = true;
    in.weather.left = 33.5f;
    in.weather.rng = 0x12345678u;
    save_info_pack(&in, buf);
    memcpy(old, buf, SAVE_INFO_SIZE_V3 - 4); /* all but the rules and CRC */
    old[4] = 3;
    reseal(old, sizeof old);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 1);
    CHECK_EQ_INT(out.rules.mode == GAMEMODE_SURVIVAL && out.rules.death == DEATH_NORMAL, 1);
    CHECK_EQ_INT(out.weather.raining && out.weather.left == 33.5f && out.weather.rng == 0x12345678u,
                 1);
    gamerules_new(&in.rules);
    no_bag(&in);
    full_life(&in);
    CHECK_EQ_INT(info_equal(&in, &out), 1);
    /* Version 4 at version 3's size, and the sizes between: refused. */
    old[4] = 4;
    reseal(old, sizeof old);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 0);
    for (n = SAVE_INFO_SIZE_V3 + 1; n < SAVE_INFO_SIZE_V4; n++) {
        buf[4] = 4;
        reseal(buf, n);
        CHECK_EQ_INT(save_info_unpack(buf, n, &out), 0);
    }
}

void test_save_info(void)
{
    test_info();
    test_info_v1();
    test_info_rules();
}
