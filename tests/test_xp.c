#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "creature.h"
#include "hotbar.h"
#include "gamemode.h"
#include "hud.h"
#include "item.h"
#include "save.h"
#include "save_internal.h"
#include "test.h"
#include "use.h"
#include "xp.h"

/* sto-: experience (xp.h), kept over a respawn unless the items go, and
 * saved in world.dat version 11; a version 10 file still reads, with none. */

#define XP_AT (SAVE_INFO_SIZE_V10 - 4) /* version 11: the level, then the points */

static void levels(void)
{
    Survival s;

    survival_init(&s, 70.0f);
    CHECK_EQ_INT(s.xp_level == 0 && s.xp_points == 0, 1);
    CHECK_EQ_INT(xp_need(0), 7);
    CHECK_EQ_INT(xp_need(1), 9);
    CHECK_EQ_INT(xp_need(10), 27);
    xp_add(&s, 6);
    CHECK_EQ_INT(s.xp_level == 0 && s.xp_points == 6, 1);
    xp_add(&s, 1); /* exactly the 7 */
    CHECK_EQ_INT(s.xp_level == 1 && s.xp_points == 0, 1);
    xp_add(&s, 9 + 11 + 3); /* two levels at once, 3 over */
    CHECK_EQ_INT(s.xp_level == 3 && s.xp_points == 3, 1);
    xp_add(&s, 0);
    xp_add(&s, -50);
    CHECK_EQ_INT(s.xp_level == 3 && s.xp_points == 3, 1);
    CHECK_EQ_INT((int)(xp_fill(&s) * 13.0f + 0.5f), 3); /* 3 of level 3's 13 */
    xp_add(&s, 2000000); /* the top level, never past it */
    CHECK_EQ_INT(s.xp_level == XP_LEVEL_MAX && s.xp_points == 0, 1);
    CHECK_EQ_INT(xp_fill(&s) == 1.0f, 1);
}

static void spending(void)
{
    Survival s;

    survival_init(&s, 70.0f);
    s.xp_level = 2;
    s.xp_points = 10; /* of 11 toward level 3 */
    CHECK_EQ_INT(xp_spend(&s, 3), 0);
    CHECK_EQ_INT(s.xp_level == 2 && s.xp_points == 10, 1);
    CHECK_EQ_INT(xp_spend(&s, -1), 0);
    CHECK_EQ_INT(xp_spend(&s, 2), 1);
    CHECK_EQ_INT(s.xp_level, 0);
    CHECK_EQ_INT(s.xp_points, 6); /* level 0's bar is 7 long */
    CHECK_EQ_INT(xp_spend(&s, 0), 1);
    CHECK_EQ_INT(xp_for_kill(CREATURE_GHOUL), XP_KILL_MONSTER);
    CHECK_EQ_INT(xp_for_kill(CREATURE_CRAWLER), XP_KILL_MONSTER);
    CHECK_EQ_INT(xp_for_kill(CREATURE_PIG), XP_KILL_ANIMAL);
    CHECK_EQ_INT(xp_for_kill(CREATURE_CHICKEN), XP_KILL_ANIMAL);
    CHECK_EQ_INT(XP_KILL_MONSTER > XP_KILL_ANIMAL, 1);
    CHECK_EQ_INT(xp_ok(0, 0), 1);
    CHECK_EQ_INT(xp_ok(0, 6), 1);
    CHECK_EQ_INT(xp_ok(0, 7), 0);
    CHECK_EQ_INT(xp_ok(-1, 0), 0);
    CHECK_EQ_INT(xp_ok(XP_LEVEL_MAX, 0), 1);
    CHECK_EQ_INT(xp_ok(XP_LEVEL_MAX, 1), 0);
    CHECK_EQ_INT(xp_ok(XP_LEVEL_MAX + 1, 0), 0);
}

/* A respawn keeps it, unless the death rule takes the items. */
static void dying(void)
{
    Survival s;
    Hotbar hb;
    Bag bag;
    GameRules r;

    gamerules_new(&r);
    r.mode = GAMEMODE_SURVIVAL;
    hotbar_init(&hb);
    bag_init(&bag);
    survival_init(&s, 70.0f);
    s.xp_level = 5;
    s.xp_points = 4;
    survival_respawn(&s, 80.0f);
    CHECK_EQ_INT(s.xp_level == 5 && s.xp_points == 4, 1);
    r.death = DEATH_KEEP_ITEMS;
    use_respawn(&hb, &bag, &s, &r, 80.0f);
    CHECK_EQ_INT(s.xp_level == 5 && s.xp_points == 4, 1);
    r.death = DEATH_NORMAL;
    use_respawn(&hb, &bag, &s, &r, 80.0f);
    CHECK_EQ_INT(s.xp_level == 0 && s.xp_points == 0, 1);
}

static void sample(SaveInfo *info)
{
    int k;

    memset(info, 0, sizeof *info);
    info->seed = 9u;
    info->y = 70.0f;
    info->daytime = 0.25f;
    weather_init(&info->weather, info->seed);
    info->rules.mode = GAMEMODE_SURVIVAL;
    info->rules.death = DEATH_NORMAL;
    info->health = 20;
    info->food = 20;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = BLOCK_AIR;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = BLOCK_AIR;
    info->xp_level = 300;
    info->xp_points = 600; /* of 607 */
}

static void saving(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE_V10];

    CHECK_EQ_INT(SAVE_INFO_SIZE, SAVE_INFO_SIZE_V10 + 4 + 2);
    sample(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(get32(buf + 4), 12); /* MECH-1/27 */
    CHECK_EQ_INT(buf[XP_AT] | buf[XP_AT + 1] << 8, 300);
    CHECK_EQ_INT(buf[XP_AT + 2] | buf[XP_AT + 3] << 8, 600);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.version, 12);
    CHECK_EQ_INT(out.xp_level == 300 && out.xp_points == 600, 1);

    /* Version 10: no experience, reads as none. */
    memcpy(old, buf, sizeof old - 4);
    seal_as(old, sizeof old, "BS2W", 10u);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 1);
    CHECK_EQ_INT(out.version, 10);
    CHECK_EQ_INT(out.xp_level == 0 && out.xp_points == 0, 1);
    CHECK_EQ_INT(out.health == 20 && out.seed == 9u, 1);
    /* ...but not as version 11, nor a version 11 file as 10. */
    seal_as(old, sizeof old, "BS2W", 11u);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 0);
    seal_as(buf, sizeof buf, "BS2W", 10u);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);

    /* Points as many as the bar, or a level past the top: refused. */
    in.xp_points = 607;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    in.xp_points = 0;
    in.xp_level = XP_LEVEL_MAX + 1;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 0);
    in.xp_level = XP_LEVEL_MAX;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.xp_level, XP_LEVEL_MAX);
}

#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];

/* Is (x, y) of the HUD's picture this colour? */
static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

/* The bar on the HUD: lit from the left as far as the level is filled. */
static void bar(void)
{
    Survival s;
    int y = HUD_XP_Y + 1;

    survival_init(&s, 70.0f);
    memset(s_pic, 0, sizeof s_pic);
    hud_xp_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(is_rgb(HUD_HEART_X0, y, 30, 60, 24), 1); /* none: not even the first lit */
    xp_add(&s, 7 + 9 + 11 + 6); /* level 3, 6 of 13 */
    hud_xp_draw_bgr8(s_pic, BW, BH, &s);
    CHECK_EQ_INT(is_rgb(HUD_HEART_X0, y, 120, 230, 60) && is_rgb(HUD_HEART_X0 + 200, y, 30, 60, 24),
                 1);
    CHECK_EQ_INT(is_rgb(HUD_HEART_X0 - 1, y, 0, 0, 0), 1);
}

/* fxi-: ores give experience as they are mined, as in Minecraft: coal and
 * iron 1, gold 2, diamond 4; only to a tool that gets their drop, only in a
 * survival world. */
static void ores(void)
{
    GameRules r;
    Survival s;
    int b, other = 0;

    CHECK_EQ_INT(xp_for_block(BLOCK_COAL_ORE), 1);
    CHECK_EQ_INT(xp_for_block(BLOCK_IRON_ORE), 1);
    CHECK_EQ_INT(xp_for_block(BLOCK_GOLD_ORE), 2);
    CHECK_EQ_INT(xp_for_block(BLOCK_DIAMOND_ORE), 4);
    for (b = 0; b < BLOCK_COUNT; b++)
        other += !block_is_ore(b) && xp_for_block(b) != 0;
    CHECK_EQ_INT(other, 0);
    gamerules_new(&r); /* survival */
    survival_init(&s, 70.0f);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_DIAMOND_ORE, ITEM_IRON_PICKAXE), 4);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_COAL_ORE, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(s.xp_level == 0 && s.xp_points == 5, 1);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_DIAMOND_ORE, ITEM_STONE_PICKAXE), 0); /* no drop, no points */
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_COAL_ORE, BLOCK_AIR), 0);
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_STONE, ITEM_WOOD_PICKAXE), 0);
    CHECK_EQ_INT(s.xp_points, 5);
    r.mode = GAMEMODE_CREATIVE;
    CHECK_EQ_INT(use_broke_xp(&s, &r, BLOCK_GOLD_ORE, ITEM_IRON_PICKAXE), 0);
    CHECK_EQ_INT(s.xp_points, 5);
}

void test_xp(void)
{
    levels();
    spending();
    dying();
    saving();
    bar();
    ores();
}
