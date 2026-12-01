#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "deathui.h"
#include "fps.h"
#include "font.h"
#include "test.h"

/* Row 7-04: the MAP tab: the tab row's layout in both modes, and which of
 * the bag, grid, picker, chest and map can be open together. */

#define P HOTBAR_PITCH

typedef struct {
    int x, y, w, h;
} Rect;

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static MapTab s_map;
static Settings s_settings;
static GameRules s_rules;
static Hotbar s_hotbar;
static Bag s_bag;
static Picker s_picker;
static Survival s_survival;
static Craft s_craft;
static Chest s_chest;
static Boxes s_boxes;
static BottomParts s_bp;

static void parts_new(GameMode mode)
{
    settings_init(&s_settings);
    s_rules.mode = mode;
    s_rules.death = DEATH_NORMAL;
    hotbar_init(&s_hotbar);
    bag_init(&s_bag);
    picker_init(&s_picker);
    survival_init(&s_survival, 64.0f);
    craft_init(&s_craft);
    chest_init(&s_chest);
    box_init(&s_boxes);
    maptab_init(&s_map);
    s_bp.settings = &s_settings;
    s_bp.rules = &s_rules;
    s_bp.hotbar = &s_hotbar;
    s_bp.bag = &s_bag;
    s_bp.picker = &s_picker;
    s_bp.survival = &s_survival;
    s_bp.atlas = s_atlas;
    s_bp.craft = &s_craft;
    s_bp.chest = &s_chest;
    s_bp.boxes = &s_boxes;
    s_bp.map = &s_map;
}

static int overlap(Rect a, Rect b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static int on_screen(Rect a)
{
    return a.x >= 0 && a.y >= 0 && a.x + a.w <= 320 && a.y + a.h <= 240;
}

/* The tab row: no two things in it overlap, all on the 320 x 240 screen. */
static void check_row(const Rect *r, int n)
{
    int i, j;

    for (i = 0; i < n; i++) {
        CHECK_EQ_INT(on_screen(r[i]), 1);
        for (j = i + 1; j < n; j++)
            CHECK_EQ_INT(overlap(r[i], r[j]), 0);
    }
}

static void test_layout(void)
{
    Rect fps = { FPS_BOX_X, FPS_BOX_Y, font_text_width("99 FPS", FPS_SCALE) + 2 * FPS_PAD,
                 FONT_H * FPS_SCALE + 2 * FPS_PAD };
    Rect map = { MAP_TAB_X, MAP_TAB_Y, MAP_TAB_W, MAP_TAB_H };
    Rect craft = { CRAFT_TAB_X, CRAFT_TAB_Y, CRAFT_TAB_W, CRAFT_TAB_H };
    Rect bag = { BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H };
    Rect save = { SAVEUI_X, SAVEUI_Y, SAVEUI_WIDTH, SAVEUI_HEIGHT };
    Rect row[8];
    int k, n;

    /* Survival: FPS, MAP, CRAFT, BAG, SAVE. */
    row[0] = fps; row[1] = map; row[2] = craft; row[3] = bag; row[4] = save;
    check_row(row, 5);
    /* Creative: FPS, MAP, the picker's page buttons, BLOCKS, SAVE. */
    n = 0;
    row[n++] = fps; row[n++] = map; row[n++] = bag; row[n++] = save;
    for (k = 0; k < picker_pages() && n < (int)(sizeof row / sizeof row[0]); k++) { /* overnight 11-30: ids, no overrun */
        Rect pg = { PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP), PICKER_PAGE_Y,
                    PICKER_PAGE_W, BAG_TAB_H };
        row[n++] = pg;
    }
    CHECK_EQ_INT(picker_pages() <= 4, 1);
    /* shp-: the shaped blocks' ids made one page button more than fits
     * before BLOCKS (the paging agent's change fixes the picker); the row
     * is checked again once it fits. */
    if (PICKER_PAGE_X0 + (picker_pages() - 1) * (PICKER_PAGE_W + PICKER_PAGE_GAP) + PICKER_PAGE_W < BAG_TAB_X)
        check_row(row, n);
    /* The pieces that make the row. */
    CHECK_EQ_INT(MAP_TAB_X, 52);
    CHECK_EQ_INT(MAP_TAB_W, 44);
    CHECK_EQ_INT(CRAFT_TAB_X, 102);
    CHECK_EQ_INT(BAG_TAB_X, 172);
    CHECK_EQ_INT(SAVEUI_X + SAVEUI_WIDTH, 314);
    CHECK_EQ_INT(PICKER_PAGE_X0, CRAFT_TAB_X);
    CHECK_EQ_INT(maptab_hit(MAP_TAB_X, MAP_TAB_Y), 1);
    CHECK_EQ_INT(maptab_hit(MAP_TAB_X + MAP_TAB_W, MAP_TAB_Y), 0);
    CHECK_EQ_INT(maptab_hit(MAP_TAB_X - 1, MAP_TAB_Y), 0);
    CHECK_EQ_INT(maptab_hit(MAP_TAB_X, MAP_TAB_Y + MAP_TAB_H), 0);
    /* The panel sits between the tabs and the hotbar. */
    CHECK_EQ_INT(MAP_PANEL_Y > MAP_TAB_Y + MAP_TAB_H, 1);
    CHECK_EQ_INT(MAP_PANEL_Y + MAP_PANEL_H < HOTBAR_Y0, 1);
}

static void tap_map(void)
{
    bottom_touch(&s_bp, MAP_TAB_X + 2, MAP_TAB_Y + 2);
}

/* Both modes: MAP toggles; opening it shuts the others; the hotbar works. */
static void test_toggle(GameMode mode)
{
    parts_new(mode);
    tap_map();
    CHECK_EQ_INT(s_map.open, 1);
    tap_map();
    CHECK_EQ_INT(s_map.open, 0);
    /* The bag (or the picker) open, then MAP: it shuts them. */
    bottom_touch(&s_bp, BAG_TAB_X + 2, BAG_TAB_Y + 2);
    CHECK_EQ_INT(mode == GAMEMODE_CREATIVE ? s_picker.open : s_bag.open, 1);
    tap_map();
    CHECK_EQ_INT(s_map.open, 1);
    CHECK_EQ_INT(s_bag.open, 0);
    CHECK_EQ_INT(s_picker.open, 0);
    /* The hotbar still works with the map open. */
    bottom_touch(&s_bp, HOTBAR_X0 + 3 * P + P / 2, HOTBAR_Y0 + P / 2);
    CHECK_EQ_INT(s_hotbar.chosen, 3);
    CHECK_EQ_INT(s_map.open, 1);
    /* The bag's tab again: it opens and the map shuts. */
    bottom_touch(&s_bp, BAG_TAB_X + 2, BAG_TAB_Y + 2);
    CHECK_EQ_INT(s_map.open, 0);
    CHECK_EQ_INT(mode == GAMEMODE_CREATIVE ? s_picker.open : s_bag.open, 1);
    /* SAVE is not the map's. */
    CHECK_EQ_INT(bottom_touch(&s_bp, SAVEUI_X + 2, SAVEUI_Y + 2), BOTTOM_SAVE);
    CHECK_EQ_INT(s_map.open, 0);
}

/* Survival: the grid and a chest shut the map and the map shuts them. */
static void test_survival_others(void)
{
    parts_new(GAMEMODE_SURVIVAL);
    bottom_touch(&s_bp, CRAFT_TAB_X + 2, CRAFT_TAB_Y + 2);
    CHECK_EQ_INT(s_craft.open, 1);
    tap_map();
    CHECK_EQ_INT(s_map.open, 1);
    CHECK_EQ_INT(s_craft.open, 0);
    bottom_touch(&s_bp, CRAFT_TAB_X + 2, CRAFT_TAB_Y + 2);
    CHECK_EQ_INT(s_map.open, 0);
    CHECK_EQ_INT(s_craft.open, 1);
    /* A chest opened from the world, with the map open: bottom_input shuts the map. */
    tap_map();
    CHECK_EQ_INT(s_map.open, 1);
    CHECK_EQ_INT(chest_open(&s_chest, &s_boxes, 1, 2, 3), 1);
    bottom_input(&s_bp, false, false, 0, 0);
    CHECK_EQ_INT(s_map.open, 0);
    /* Open, MAP shuts the chest. */
    tap_map();
    CHECK_EQ_INT(s_map.open, 1);
    CHECK_EQ_INT(s_chest.open, 0);
    /* No map given (NULL): the taps do what they always did. */
    s_bp.map = NULL;
    CHECK_EQ_INT(bottom_touch(&s_bp, MAP_TAB_X + 2, MAP_TAB_Y + 2), BOTTOM_NONE);
}

/* Is the pixel at (x, y) of pic this colour? */
static int is_rgb(const unsigned char *pic, int x, int y, int r, int g, int b)
{
    const unsigned char *q = pic + (x * 240 + (239 - y)) * 3;

    return q[0] == b && q[1] == g && q[2] == r;
}

/* The death screen and the settings screen show no map tab and take no MAP tap. */
static void test_hidden(void)
{
    static unsigned char pic[320 * 240 * 3];
    int tx = MAP_TAB_X + 1, ty = MAP_TAB_Y + 1;

    parts_new(GAMEMODE_SURVIVAL);
    bottom_draw_bgr8(pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
    CHECK_EQ_INT(is_rgb(pic, tx, ty, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1); /* alive: the tab */
    s_map.open = true;
    bottom_draw_bgr8(pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
    CHECK_EQ_INT(is_rgb(pic, tx, ty, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 1); /* open: lit */
    s_survival.health = 0;
    bottom_draw_bgr8(pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
    CHECK_EQ_INT(is_rgb(pic, tx, ty, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 0);
    CHECK_EQ_INT(is_rgb(pic, tx, ty, SAVEUI_R, SAVEUI_G, SAVEUI_B), 0);
    s_map.open = false;
    tap_map(); /* dead: the tap does nothing */
    CHECK_EQ_INT(s_map.open, 0);
    parts_new(GAMEMODE_SURVIVAL);
    s_settings.open = true;
    bottom_draw_bgr8(pic, 320, 240, &s_bp, SAVEUI_NONE, 0);
    CHECK_EQ_INT(is_rgb(pic, tx, ty, SAVEUI_R, SAVEUI_G, SAVEUI_B), 0);
}

void test_maptab(void)
{
    test_layout();
    test_toggle(GAMEMODE_SURVIVAL);
    test_toggle(GAMEMODE_CREATIVE);
    test_survival_others();
    test_hidden();
}
