#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "camera.h"
#include "craft.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "player.h"
#include "playsave.h"
#include "save.h"
#include "survival.h"
#include "test.h"
#include "weather.h"

/* Row 5-02: the game gathered into world.dat and put back from it
 * (playsave.c, moved out of main.c), the bag with it; a torch or sand moved
 * into the bag stays there and is not given again. */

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
    memset(g, 0x5A, sizeof *g);
    g->pp.player = &g->player;
    g->pp.cam = &g->cam;
    g->pp.hotbar = &g->hotbar;
    g->pp.bag = &g->bag;
    g->pp.daytime = &g->daytime;
    g->pp.weather = &g->weather;
    g->pp.rules = &g->rules;
    g->pp.survival = &g->survival;
    g->pp.craft = 0;
}

/* A game part way through: moved, turned, blocks moved about. */
static void game_played(Game *g)
{
    int s;

    game_new(g);
    g->player.x = 12.5f;
    g->player.y = 71.0f;
    g->player.z = -40.25f;
    g->player.vy = -3.0f;
    g->player.on_ground = true;
    g->cam.yaw = 2.5f;
    g->cam.pitch = -0.5f;
    hotbar_init(&g->hotbar);
    g->hotbar.chosen = 6;
    bag_init(&g->bag);
    for (s = 0; s < BAG_SLOTS; s += 4) {
        g->bag.block[s] = BLOCK_LOG;
        g->bag.count[s] = 1; /* row 5-05 */
    }
    g->daytime = 0.875f;
    weather_init(&g->weather, 99u);
    g->weather.raining = true;
    g->weather.left = 77.0f;
    g->weather.strength = 1.0f;
    g->weather.clock = 0.0f;
    g->rules.mode = GAMEMODE_SURVIVAL;
    g->rules.death = DEATH_KEEP_ITEMS;
    survival_init(&g->survival, 90.0f);
    g->survival.health = 9; /* row 5-04 */
    g->survival.food = 14;
    g->survival.hunger = 21.5f;
    g->survival.tick = 3.0f;
}

static int count(const Game *g, int block)
{
    int k, n = 0;

    for (k = 0; k < HOTBAR_SLOTS; k++)
        n += g->hotbar.block[k] == block;
    for (k = 0; k < BAG_SLOTS; k++)
        n += g->bag.block[k] == block;
    return n;
}

static void test_gather(void)
{
    Game g;
    SaveInfo info;
    int k, same = 0;

    game_played(&g);
    memset(&info, 0x5A, sizeof info);
    playsave_gather(&g.pp, 4321u, &info);
    CHECK_EQ_INT(info.seed, 4321);
    CHECK_EQ_INT(info.x == 12.5f && info.y == 71.0f && info.z == -40.25f, 1);
    CHECK_EQ_INT(info.yaw == 2.5f && info.pitch == -0.5f, 1);
    for (k = 0; k < HOTBAR_SLOTS; k++)
        same += info.hotbar[k] == g.hotbar.block[k];
    for (k = 0; k < BAG_SLOTS; k++)
        same += info.bag[k] == g.bag.block[k];
    CHECK_EQ_INT(same, HOTBAR_SLOTS + BAG_SLOTS);
    CHECK_EQ_INT(info.chosen, 6);
    CHECK_EQ_INT(info.daytime == 0.875f, 1);
    CHECK_EQ_INT(info.weather.raining && info.weather.left == 77.0f && info.weather.rng == g.weather.rng,
                 1);
    CHECK_EQ_INT(info.rules.mode == GAMEMODE_SURVIVAL && info.rules.death == DEATH_KEEP_ITEMS, 1);
    CHECK_EQ_INT(info.health == 9 && info.food == 14 && info.hunger == 21.5f, 1);
}

static void test_restore(void)
{
    Game g;
    SaveInfo info;
    int k;

    game_played(&g);
    playsave_gather(&g.pp, 7u, &info);
    info.version = 5;
    info.bag[1] = BLOCK_WATER; /* cannot be held */
    info.hotbar[8] = BLOCK_FLOW_3;
    info.yaw = 7.0f;   /* past a whole turn */
    info.pitch = 2.0f; /* past straight up */
    game_new(&g);
    g.bag.open = true;
    g.bag.held = 3;
    g.rules.mode = GAMEMODE_CREATIVE; /* left alone */
    g.rules.death = DEATH_NORMAL;
    playsave_restore(&g.pp, &info);
    CHECK_EQ_INT(g.player.x == 12.5f && g.player.y == 71.0f && g.player.z == -40.25f, 1);
    CHECK_EQ_INT(g.player.vy == 0.0f && g.player.on_ground == false, 1);
    CHECK_NEAR(g.cam.yaw, 7.0f - 6.2831853f, 1e-4);
    CHECK_NEAR(g.cam.pitch, CAMERA_PITCH_MAX, 1e-6);
    CHECK_EQ_INT(g.daytime == 0.875f, 1);
    CHECK_EQ_INT(g.weather.raining && g.weather.left == 77.0f && g.weather.rng == info.weather.rng, 1);
    CHECK_EQ_INT(g.hotbar.chosen, 6);
    CHECK_EQ_INT(g.hotbar.block[0] == BLOCK_GRASS && g.hotbar.block[3] == BLOCK_TORCH, 1);
    CHECK_EQ_INT(g.hotbar.block[8], BLOCK_AIR);
    CHECK_EQ_INT(g.bag.open == false && g.bag.held == BAG_NONE, 1);
    CHECK_EQ_INT(g.bag.block[0] == BLOCK_LOG && g.bag.block[1] == BLOCK_AIR, 1);
    CHECK_EQ_INT(g.bag.block[4] == BLOCK_LOG && g.bag.block[26] == BLOCK_AIR, 1);
    CHECK_EQ_INT(g.rules.mode == GAMEMODE_CREATIVE && g.rules.death == DEATH_NORMAL, 1);
    CHECK_EQ_INT(g.survival.health == 9 && g.survival.food == 14 && g.survival.hunger == 21.5f, 1);
    /* A fall counts from where it stands now, not from y 90 where the
     * game was set up; the heal clock starts again. */
    CHECK_EQ_INT(g.survival.top == 71.0f && g.survival.tick == 0.0f, 1);
    for (k = 0; k < BAG_SLOTS; k++)
        if (k % 4 == 0)
            CHECK_EQ_INT(g.bag.block[k], BLOCK_LOG);
}

/* The torch and sand moved from the hotbar into the bag: saved and opened
 * again, they are still in the bag, one each, and the hotbar has neither.
 * A world.dat from before the bag still gets them in the hotbar. */
static void test_no_second_torch(void)
{
    Game g;
    SaveInfo info, out;
    uint8_t buf[SAVE_INFO_SIZE];

    game_played(&g);
    g.bag.open = true;
    CHECK_EQ_INT(bag_touch(&g.bag, &g.hotbar, HOTBAR_X0 + 3 * HOTBAR_PITCH + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(bag_touch(&g.bag, &g.hotbar, BAG_X0 + 5, BAG_Y0 + HOTBAR_PITCH + 5), 1);
    CHECK_EQ_INT(bag_touch(&g.bag, &g.hotbar, HOTBAR_X0 + 4 * HOTBAR_PITCH + 5, HOTBAR_Y0 + 5), 1);
    CHECK_EQ_INT(bag_touch(&g.bag, &g.hotbar, BAG_X0 + 5, BAG_Y0 + 2 * HOTBAR_PITCH + 5), 1);
    CHECK_EQ_INT(g.bag.block[9] == BLOCK_TORCH && g.bag.block[18] == BLOCK_SAND, 1);
    CHECK_EQ_INT(g.hotbar.block[3] == BLOCK_AIR && g.hotbar.block[4] == BLOCK_AIR, 1);
    playsave_gather(&g.pp, 5u, &info);
    save_info_pack(&info, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    game_new(&g);
    playsave_restore(&g.pp, &out);
    CHECK_EQ_INT(count(&g, BLOCK_TORCH), 1);
    CHECK_EQ_INT(count(&g, BLOCK_SAND), 1);
    CHECK_EQ_INT(g.bag.block[9] == BLOCK_TORCH && g.bag.block[18] == BLOCK_SAND, 1);
    CHECK_EQ_INT(g.hotbar.block[3] == BLOCK_AIR && g.hotbar.block[4] == BLOCK_AIR, 1);
    /* The same hotbar from a version 4 file (no bag): torch and sand come
     * back into its first empty slots. */
    out.version = 4;
    memset(out.bag, BLOCK_AIR, sizeof out.bag);
    game_new(&g);
    playsave_restore(&g.pp, &out);
    CHECK_EQ_INT(g.hotbar.block[3] == BLOCK_TORCH && g.hotbar.block[4] == BLOCK_SAND, 1);
    CHECK_EQ_INT(count(&g, BLOCK_TORCH), 1);
}

/* Row 5-05: the counts go to world.dat and come back: as saved in a
 * survival world, one each in a creative one (nothing runs out there),
 * and a full stack for a slot saved with none. */
static void test_counts(void)
{
    Game g;
    SaveInfo info;

    game_played(&g);
    g.hotbar.count[0] = 12; /* grass */
    g.hotbar.count[2] = STACK_MAX; /* stone */
    g.bag.count[4] = 33; /* a log */
    playsave_gather(&g.pp, 3u, &info);
    info.version = 7;
    CHECK_EQ_INT(info.hotbar_count[0] == 12 && info.hotbar_count[1] == 1, 1);
    CHECK_EQ_INT(info.hotbar_count[2] == STACK_MAX && info.hotbar_count[5] == 0, 1);
    CHECK_EQ_INT(info.bag_count[4] == 33 && info.bag_count[0] == 1 && info.bag_count[1] == 0, 1);
    info.hotbar_count[3] = 0; /* the torch, saved with none */
    info.bag[1] = BLOCK_WATER; /* cannot be held: loads empty */
    info.bag_count[1] = 5;
    game_new(&g);
    playsave_restore(&g.pp, &info);
    CHECK_EQ_INT(g.hotbar.count[0] == 12 && g.hotbar.count[1] == 1, 1);
    CHECK_EQ_INT(g.hotbar.count[2] == STACK_MAX && g.hotbar.count[3] == STACK_MAX, 1);
    CHECK_EQ_INT(g.hotbar.count[5] == 0 && g.hotbar.count[8] == 0, 1);
    CHECK_EQ_INT(g.bag.count[4] == 33 && g.bag.count[0] == 1 && g.bag.count[2] == 0, 1);
    CHECK_EQ_INT(g.bag.block[1] == BLOCK_AIR && g.bag.count[1] == 0, 1);
    /* A creative world: one of each, whatever was saved. */
    info.rules.mode = GAMEMODE_CREATIVE;
    game_new(&g);
    playsave_restore(&g.pp, &info);
    CHECK_EQ_INT(g.hotbar.count[0] == 1 && g.hotbar.count[2] == 1 && g.bag.count[4] == 1, 1);
    CHECK_EQ_INT(g.hotbar.count[5] == 0 && g.bag.count[1] == 0 && g.bag.count[2] == 0, 1);
}

/* How many of block world.dat's hotbar and bag hold between them. */
static int saved_of(const SaveInfo *info, int block)
{
    int k, n = 0;

    for (k = 0; k < HOTBAR_SLOTS; k++)
        n += info->hotbar[k] == block ? info->hotbar_count[k] : 0;
    for (k = 0; k < BAG_SLOTS; k++)
        n += info->bag[k] == block ? info->bag_count[k] : 0;
    return n;
}

/* Row 5-06: the crafting grid is not saved; world.dat keeps its items as
 * if given back, and the game itself is left as it was. */
static void test_grid_folded(void)
{
    Game g;
    Craft c, c_was;
    Hotbar hb_was;
    Bag bag_was;
    SaveInfo plain, folded;

    game_played(&g);
    playsave_gather(&g.pp, 3u, &plain);
    craft_init(&c);
    c.open = true;
    c.cell[0] = BLOCK_LOG;
    c.count[0] = 3;
    c.cell[8] = ITEM_APPLE;
    c.count[8] = 2;
    c_was = c;
    hb_was = g.hotbar;
    bag_was = g.bag;
    g.pp.craft = &c;
    playsave_gather(&g.pp, 3u, &folded);
    CHECK_EQ_INT(saved_of(&folded, BLOCK_LOG), saved_of(&plain, BLOCK_LOG) + 3);
    CHECK_EQ_INT(saved_of(&folded, ITEM_APPLE), saved_of(&plain, ITEM_APPLE) + 2);
    CHECK_EQ_INT(saved_of(&folded, BLOCK_DIRT), saved_of(&plain, BLOCK_DIRT));
    CHECK_EQ_INT(folded.chosen, plain.chosen);
    CHECK_EQ_INT(memcmp(&c, &c_was, sizeof c), 0);
    CHECK_EQ_INT(memcmp(&g.hotbar, &hb_was, sizeof hb_was), 0);
    CHECK_EQ_INT(memcmp(&g.bag, &bag_was, sizeof bag_was), 0);
    g.pp.craft = NULL; /* overnight 11-30: ids, a bag item past 255 saves whole */
    g.bag.block[BAG_SLOTS - 1] = ITEM_END - 1;
    g.bag.count[BAG_SLOTS - 1] = 1;
    playsave_gather(&g.pp, 3u, &plain);
    CHECK_EQ_INT(plain.bag[BAG_SLOTS - 1], ITEM_END - 1);
}

/* hotbar_set() keeps the hotbar as saved: water out, nothing added. */
static void test_hotbar_set(void)
{
    uint16_t saved[HOTBAR_SLOTS] = { BLOCK_STONE, BLOCK_WATER, BLOCK_AIR, BLOCK_AIR, BLOCK_AIR,
                                    BLOCK_AIR,   BLOCK_AIR,   BLOCK_AIR, BLOCK_FALL };
    Hotbar hb;
    int k, air = 0;

    hotbar_init(&hb);
    hotbar_set(&hb, saved, 4);
    CHECK_EQ_INT(hb.chosen, 4);
    CHECK_EQ_INT(hb.block[0], BLOCK_STONE);
    for (k = 1; k < HOTBAR_SLOTS; k++)
        air += hb.block[k] == BLOCK_AIR;
    CHECK_EQ_INT(air, HOTBAR_SLOTS - 1);
    hotbar_load(&hb, saved, 4);
    CHECK_EQ_INT(hb.block[1] == BLOCK_TORCH && hb.block[2] == BLOCK_SAND, 1);
}

void test_playsave(void)
{
    test_gather();
    test_restore();
    test_no_second_torch();
    test_hotbar_set();
    test_counts();
    test_grid_folded();
}
