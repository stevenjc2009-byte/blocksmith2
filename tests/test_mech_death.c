#include <stdint.h>
#include <string.h>

#include "test.h"
#include "test_mech.h"

#include "bottom.h"
#include "deathui.h"
#include "hud.h"
#include "maptab.h"
#include "mech.h"

/* MECH-10: where the player died is kept (mech_death_watch()), marked on the
 * map (maptab_mark()) and written on the death screen (deathui_coords_bgr8()). */

#define BW 320
#define BH 240
static unsigned char s_pic[BW * BH * 3];
static MapTab s_m;

static int px(int x, int y)
{
    const unsigned char *q = s_pic + (x * BH + (BH - 1 - y)) * 3;

    return q[2] << 16 | q[1] << 8 | q[0];
}

static void watch(void)
{
    Mech m;

    mech_init(&m);
    CHECK_EQ_INT(m.has_death, 0);
    mech_death_watch(&m, false, 0, 5.5f, 64.0f, 5.5f);
    CHECK_EQ_INT(m.has_death, 0); /* alive: nothing */
    mech_death_watch(&m, true, 1, -3.5f, 40.2f, 7.9f);
    CHECK_EQ_INT(m.has_death, 1);
    CHECK_EQ_INT(m.death_x, -4); /* the cell it was in: floors */
    CHECK_EQ_INT(m.death_y, 40);
    CHECK_EQ_INT(m.death_z, 7);
    CHECK_EQ_INT(m.death_dim, 1); /* the underworld */
    mech_death_watch(&m, true, 0, 20.0f, 10.0f, 20.0f); /* still dead, the body falls: the first spot stays */
    CHECK_EQ_INT(m.death_x, -4);
    CHECK_EQ_INT(m.death_y, 40);
    mech_death_watch(&m, false, 0, 0.5f, 64.0f, 0.5f); /* respawned: the marker stays */
    CHECK_EQ_INT(m.has_death, 1);
    CHECK_EQ_INT(m.death_x, -4);
    mech_death_watch(&m, true, 0, 1.5f, 30.0f, 2.5f); /* dies again: the new spot */
    CHECK_EQ_INT(m.death_x, 1);
    CHECK_EQ_INT(m.death_y, 30);
    CHECK_EQ_INT(m.death_z, 2);
    CHECK_EQ_INT(m.death_dim, 0);
    mech_init(&m);
    CHECK_EQ_INT(m.has_death, 0); /* a new world has none */
}

static void marker(void)
{
    int x0, z0;

    maptab_init(&s_m);
    s_m.open = true;
    maptab_follow(&s_m, 0.5f, 0.5f, 0.0f);
    x0 = -MAP_COLS / 2;
    z0 = -MAP_ROWS / 2;
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px(MAP_VIEW_X + (10 - x0) * MAP_PX, MAP_VIEW_Y + (5 - z0) * MAP_PX) != MAP_MARK_RGB, 1);
    /* In view: a red cross, its middle white. */
    maptab_mark(&s_m, true, 10, 5);
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    {
        int cx = MAP_VIEW_X + (10 - x0) * MAP_PX, cy = MAP_VIEW_Y + (5 - z0) * MAP_PX;

        CHECK_EQ_INT(px(cx, cy), 0xFFFFFF);
        CHECK_EQ_INT(px(cx - 2, cy - 2), MAP_MARK_RGB);
        CHECK_EQ_INT(px(cx + 2, cy - 2), MAP_MARK_RGB);
        CHECK_EQ_INT(px(cx - 2, cy + 2), MAP_MARK_RGB);
        CHECK_EQ_INT(px(cx + 2, cy + 2), MAP_MARK_RGB);
        CHECK_EQ_INT(px(cx + 2, cy) != MAP_MARK_RGB, 1); /* a cross of diagonals, not a block */
    }
    /* Off the view to the east: stuck to the right edge, in the far colour. */
    maptab_mark(&s_m, true, 5000, 5);
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    {
        int cy = MAP_VIEW_Y + (5 - z0) * MAP_PX, cx = MAP_VIEW_X + MAP_COLS * MAP_PX - 3;

        CHECK_EQ_INT(px(cx, cy), MAP_MARK_FAR_RGB);
    }
    /* Off to the north-west: the top left corner. */
    maptab_mark(&s_m, true, -5000, -5000);
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px(MAP_VIEW_X + 3, MAP_VIEW_Y + 3), MAP_MARK_FAR_RGB);
    /* None, or the map shut: nothing. */
    maptab_mark(&s_m, false, 10, 5);
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px(MAP_VIEW_X + (10 - x0) * MAP_PX - 1, MAP_VIEW_Y + (5 - z0) * MAP_PX - 1) != MAP_MARK_RGB, 1);
    maptab_mark(&s_m, true, 10, 5);
    s_m.open = false;
    memset(s_pic, 7, sizeof s_pic);
    maptab_draw_bgr8(s_pic, BW, BH, &s_m);
    CHECK_EQ_INT(px(MAP_VIEW_X + (10 - x0) * MAP_PX, MAP_VIEW_Y + (5 - z0) * MAP_PX), 0x070707);    maptab_init(&s_m); /* a new world has no marker */
    CHECK_EQ_INT(s_m.mark, 0);
    CHECK_EQ_INT(s_m.mark_x, 0);
}

static int lit(int y0, int y1)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = 0; x < BW; x++)
            n += px(x, y) == 0xFFFFFF;
    return n;
}

static void screen(void)
{
    int plain, with, above, below;

    deathui_draw_bgr8(s_pic, BW, BH, DEATH_NORMAL);
    above = lit(0, DEATHUI_COORDS_Y);
    below = lit(DEATHUI_BUTTON_Y, BH);
    plain = lit(DEATHUI_COORDS_Y, DEATHUI_COORDS_Y + 14);
    CHECK_EQ_INT(plain, 0);
    deathui_coords_bgr8(s_pic, BW, BH, 12, 63, -40);
    with = lit(DEATHUI_COORDS_Y, DEATHUI_COORDS_Y + 14);
    CHECK_EQ_INT(with > 30, 1); /* "X 12  Y 63  Z -40" in white */
    CHECK_EQ_INT(lit(0, DEATHUI_COORDS_Y), above); /* only its own band */
    CHECK_EQ_INT(lit(DEATHUI_BUTTON_Y, BH), below);
}

/* The bottom screen, dead, with a death on record: the coordinates are on it. */
static void bottom(void)
{
    static uint32_t atlas[1];
    Settings st;
    GameRules rules = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
    Hotbar hb;
    Bag bag;
    Picker pk;
    Survival sv;
    Craft cr;
    Chest ch;
    Boxes bx;
    BottomParts bp;
    int with, without;

    settings_init(&st);
    hotbar_init(&hb);
    bag_init(&bag);
    picker_init(&pk);
    survival_init(&sv, 64.0f);
    craft_init(&cr);
    chest_init(&ch);
    box_init(&bx);
    memset(&bp, 0, sizeof bp);
    bp.settings = &st;
    bp.rules = &rules;
    bp.hotbar = &hb;
    bp.bag = &bag;
    bp.picker = &pk;
    bp.survival = &sv;
    bp.craft = &cr;
    bp.chest = &ch;
    bp.boxes = &bx;
    bp.atlas = atlas;
    sv.health = 0;
    mech_init(mech_live());
    bottom_draw_bgr8(s_pic, BW, BH, &bp, SAVEUI_NONE, 0);
    without = lit(DEATHUI_COORDS_Y, DEATHUI_COORDS_Y + 14);
    CHECK_EQ_INT(without, 0); /* no death on record (a world with one it has not seen): none written */
    mech_death_watch(mech_live(), true, 0, 12.5f, 63.0f, -39.5f);
    bottom_draw_bgr8(s_pic, BW, BH, &bp, SAVEUI_NONE, 0);
    with = lit(DEATHUI_COORDS_Y, DEATHUI_COORDS_Y + 14);
    CHECK_EQ_INT(with > 30, 1);
    mech_init(mech_live());
}

void test_mech_death(void)
{
    watch();
    marker();
    screen();
    bottom();
}
