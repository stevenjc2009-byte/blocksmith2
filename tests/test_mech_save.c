#include "test.h"
#include "test_mech.h"

#include <stdio.h>
#include <string.h>

#include "bag.h"
#include "camera.h"
#include "hotbar.h"
#include "mech_rules.h"
#include "newworld.h"
#include "player.h"
#include "playsave.h"
#include "save.h"
#include "save_internal.h"
#include "srv.h"
#include "survival.h"
#include "weather.h"

/* MECH-1/27 kept with the world: world.dat version 12 (a version 11 file
 * reads as NORMAL, every rule on), the game's gather and restore, the
 * new-world screen, and server.cfg's words. */

#define MECH_AT (SAVE_INFO_SIZE - 4 - 2) /* the difficulty, then the rules off; the seal after */

static void sample(SaveInfo *info)
{
    int k;

    memset(info, 0, sizeof *info);
    info->seed = 5u;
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
    info->diff = MECH_HARD;
    info->rules_off = MECH_RULE_WEATHER | MECH_RULE_DAYCYCLE;
}

static void test_world_dat(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE], old[SAVE_INFO_SIZE_V11], bad[SAVE_INFO_SIZE];

    CHECK_EQ_INT(SAVE_INFO_SIZE, SAVE_INFO_SIZE_V11 + 2);
    sample(&in);
    save_info_pack(&in, buf);
    CHECK_EQ_INT(buf[MECH_AT], MECH_HARD);
    CHECK_EQ_INT(buf[MECH_AT + 1], MECH_RULE_WEATHER | MECH_RULE_DAYCYCLE);
    /* A struct left with junk in the two fields (a fixture that never set them) still writes a file that reads. */
    in.diff = 200;
    in.rules_off = 0xF8;
    save_info_pack(&in, bad);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 1);
    CHECK_EQ_INT(out.diff, MECH_NORMAL);
    CHECK_EQ_INT(out.rules_off, 0);
    sample(&in);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.version, 12);
    CHECK_EQ_INT(out.diff, MECH_HARD);
    CHECK_EQ_INT(out.rules_off, MECH_RULE_WEATHER | MECH_RULE_DAYCYCLE);

    /* A version 11 file (183 bytes) still reads: NORMAL, every rule on, the rest as saved. */
    memcpy(old, buf, SAVE_INFO_SIZE_V11 - 4);
    seal_as(old, sizeof old, "BS2W", 11u);
    memset(&out, 0x5A, sizeof out);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 1);
    CHECK_EQ_INT(out.version, 11);
    CHECK_EQ_INT(out.diff, MECH_NORMAL);
    CHECK_EQ_INT(out.rules_off, 0);
    CHECK_EQ_INT(out.seed == 5u && out.health == 20, 1);
    /* ...but not a 183-byte file called version 12, nor a 185-byte one called 11. */
    seal_as(old, sizeof old, "BS2W", 12u);
    CHECK_EQ_INT(save_info_unpack(old, sizeof old, &out), 0);
    memcpy(bad, buf, sizeof bad);
    seal_as(bad, sizeof bad, "BS2W", 11u);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);

    /* A difficulty past HARD, or a rule bit past the three: refused. */
    memcpy(bad, buf, sizeof bad);
    bad[MECH_AT] = MECH_DIFF_COUNT;
    seal_as(bad, sizeof bad, "BS2W", 12u);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
    bad[MECH_AT] = MECH_PEACEFUL;
    seal_as(bad, sizeof bad, "BS2W", 12u);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 1);
    bad[MECH_AT + 1] = 8;
    seal_as(bad, sizeof bad, "BS2W", 12u);
    CHECK_EQ_INT(save_info_unpack(bad, sizeof bad, &out), 0);
}

typedef struct {
    Player player;
    Camera cam;
    Hotbar hotbar;
    Bag bag;
    float daytime;
    Weather weather;
    GameRules rules;
    Survival survival;
    PlayParts pp;
} Game;

static void game_new(Game *g)
{
    memset(g, 0, sizeof *g);
    g->pp.player = &g->player;
    g->pp.cam = &g->cam;
    g->pp.hotbar = &g->hotbar;
    g->pp.bag = &g->bag;
    g->pp.daytime = &g->daytime;
    g->pp.weather = &g->weather;
    g->pp.rules = &g->rules;
    g->pp.survival = &g->survival;
    hotbar_init(&g->hotbar);
    bag_init(&g->bag);
    weather_init(&g->weather, 1u);
    gamerules_new(&g->rules);
    survival_init(&g->survival, 70.0f);
}

static void test_gather_restore(void)
{
    Game g;
    SaveInfo info;
    uint8_t buf[SAVE_INFO_SIZE];

    game_new(&g);
    mech_rules_reset();
    mech_set_diff(MECH_EASY);
    mech_set_rules_off(MECH_RULE_MONSTERS);
    playsave_gather(&g.pp, 7u, &info);
    CHECK_EQ_INT(info.diff, MECH_EASY);
    CHECK_EQ_INT(info.rules_off, MECH_RULE_MONSTERS);
    save_info_pack(&info, buf);
    mech_rules_reset(); /* another world was played since */
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &info), 1);
    playsave_restore(&g.pp, &info);
    CHECK_EQ_INT(mech_diff(), MECH_EASY);
    CHECK_EQ_INT(mech_rules_off(), MECH_RULE_MONSTERS);
    info.diff = MECH_NORMAL; /* an old world: NORMAL again, not what the last one was */
    info.rules_off = 0;
    playsave_restore(&g.pp, &info);
    CHECK_EQ_INT(mech_diff(), MECH_NORMAL);
    CHECK_EQ_INT(mech_rules_off(), 0);
    mech_rules_reset();
}

#define BW 320
#define BH 240
static unsigned char s_a[BW * BH * 3], s_b[BW * BH * 3];

static void test_screen(void)
{
    GameRules surv = { GAMEMODE_SURVIVAL, DEATH_NORMAL }, crea = { GAMEMODE_CREATIVE, DEATH_NORMAL };

    mech_rules_reset();
    newworld_draw_bgr8(s_a, BW, BH, 1u, &surv, true);
    mech_set_diff(MECH_HARD);
    newworld_draw_bgr8(s_b, BW, BH, 1u, &surv, true);
    CHECK_EQ_INT(memcmp(s_a, s_b, sizeof s_a) != 0, 1); /* the difficulty shows */
    mech_rules_reset();
    mech_rules_next();
    newworld_draw_bgr8(s_b, BW, BH, 1u, &surv, true);
    CHECK_EQ_INT(memcmp(s_a, s_b, sizeof s_a) != 0, 1); /* so do the rules */
    mech_rules_reset();
    newworld_draw_bgr8(s_a, BW, BH, 1u, &crea, true);
    mech_set_diff(MECH_HARD);
    mech_rules_next();
    newworld_draw_bgr8(s_b, BW, BH, 1u, &crea, true);
    CHECK_EQ_INT(memcmp(s_a, s_b, sizeof s_a), 0); /* a creative world has neither */
    mech_rules_reset();
}

static void test_server_cfg(void)
{
    SrvConfig cfg;
    FILE *f;
    const char *path = "build-host/mech-server.cfg";

    srv_mkdir("build-host");
    srv_config_default(&cfg);
    CHECK_EQ_INT(cfg.diff, MECH_NORMAL);
    CHECK_EQ_INT(cfg.rules_off, 0);
    f = fopen(path, "wb");
    CHECK_EQ_INT(f != NULL, 1);
    if (f == NULL)
        return;
    fputs("difficulty = hard\nweather = off\ndaycycle = off\nmonsters = on\n", f);
    fclose(f);
    CHECK_EQ_INT(srv_config_read(&cfg, path), 1);
    CHECK_EQ_INT(cfg.diff, MECH_HARD);
    CHECK_EQ_INT(cfg.rules_off, MECH_RULE_WEATHER | MECH_RULE_DAYCYCLE);
    remove(path);
}

void test_mech_save(void)
{
    test_world_dat();
    test_gather_restore();
    test_screen();
    test_server_cfg();
}
