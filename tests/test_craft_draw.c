#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "craft.h"
#include "font.h"
#include "hotbar.h"
#include "item.h"
#include "settings.h"
#include "test.h"

/* Row 5-06: how the crafting grid looks (craft_draw_bgr8()): CRAFT shut
 * and open, the grid's slots and counts, the arrow, what it makes, and the
 * dragged slot's block under the finger. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];

static const unsigned char *at(const unsigned char *buf, int x, int y)
{
    return &buf[(x * BH + (BH - 1 - y)) * 3];
}

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = at(s_pic, x, y);

    return p[0] == b && p[1] == g && p[2] == r;
}

/* How many pixels of the box (x0, y0, w by h) differ between the two. */
static int unlike_box(int x0, int y0, int w, int h)
{
    int x, y, n = 0;

    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
    return n;
}

/* Is the box (x0, y0, w by h) as the slot (block, count) draws at (x0, y0)? */
static int slot_is(int x0, int y0, int block, int count)
{
    memset(s_ref, 7, sizeof s_ref);
    hotbar_slot_draw_bgr8(s_ref, BW, BH, x0, y0, block, s_atlas);
    hotbar_count_draw_bgr8(s_ref, BW, BH, x0, y0, count);
    return unlike_box(x0, y0, P, P) == 0;
}

static void draw(const Craft *c, const Hotbar *hb)
{
    memset(s_pic, 7, sizeof s_pic);
    craft_draw_bgr8(s_pic, BW, BH, c, hb, s_atlas);
}

static int cell_x(int i) { return CRAFT_X0 + (i % CRAFT_SIDE) * P; }
static int cell_y(int i) { return CRAFT_Y0 + (i / CRAFT_SIDE) * P; }

static void test_shut(void)
{
    Craft c;
    Hotbar hb;
    int tx = CRAFT_TAB_X + (CRAFT_TAB_W - font_text_width("CRAFT", 2)) / 2;
    int ty = CRAFT_TAB_Y + (CRAFT_TAB_H - FONT_H * 2) / 2;

    hotbar_init(&hb);
    craft_init(&c);
    c.cell[4] = BLOCK_LOG; /* even holding something, shut shows only CRAFT */
    c.count[4] = 1;
    draw(&c, &hb);
    CHECK_EQ_INT(is_rgb(CRAFT_TAB_X, CRAFT_TAB_Y, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_TAB_X + CRAFT_TAB_W - 1, CRAFT_TAB_Y + CRAFT_TAB_H - 1, SAVEUI_R,
                        SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_TAB_X - 1, CRAFT_TAB_Y, 7, 7, 7), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_TAB_X + CRAFT_TAB_W, CRAFT_TAB_Y, 7, 7, 7), 1);
    /* The word, white, as the font draws it. */
    memset(s_ref, 7, sizeof s_ref);
    bag_rect_bgr8(s_ref, BW, BH, CRAFT_TAB_X, CRAFT_TAB_Y, CRAFT_TAB_W, CRAFT_TAB_H, SAVEUI_R,
                  SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(s_ref, BW, BH, tx, ty, "CRAFT", 2, 255, 255, 255);
    CHECK_EQ_INT(unlike_box(0, 0, BW, BH), 0); /* and nothing else anywhere */
}

static void test_open(void)
{
    Craft c;
    Hotbar hb;
    int i, ax = CRAFT_X0 + CRAFT_SIDE * P + P / 2, ay = CRAFT_OUT_Y + P / 2;

    blocktex_build(s_atlas);
    hotbar_init(&hb);
    craft_init(&c);
    c.open = true;
    c.cell[4] = BLOCK_LOG;
    c.count[4] = 3;
    draw(&c, &hb);
    CHECK_EQ_INT(is_rgb(CRAFT_TAB_X, CRAFT_TAB_Y, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 1);
    /* The dark panel round grid, arrow and made slot, and not past it. */
    CHECK_EQ_INT(is_rgb(CRAFT_X0 - 2, CRAFT_Y0 - 2, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_OUT_X + P + 2, CRAFT_Y0 + 3 * P + 2, SETTINGS_BG_R, SETTINGS_BG_G,
                        SETTINGS_BG_B), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 - CRAFT_PAD - 1, CRAFT_Y0, 7, 7, 7), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0, CRAFT_Y0 - CRAFT_PAD - 1, 7, 7, 7), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_OUT_X + P + CRAFT_PAD, CRAFT_Y0, 7, 7, 7), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0, CRAFT_Y0 + 3 * P + CRAFT_PAD, 7, 7, 7), 1);
    /* Each grid slot as a hotbar slot draws it, with its count. */
    for (i = 0; i < CRAFT_CELLS; i++)
        CHECK_EQ_INT(slot_is(cell_x(i), cell_y(i), c.cell[i], c.count[i]), 1);
    /* The arrow: white in its middle, the panel above and below it. */
    CHECK_EQ_INT(is_rgb(ax, ay, 255, 255, 255), 1);
    CHECK_EQ_INT(is_rgb(ax, CRAFT_Y0 + 2, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    CHECK_EQ_INT(is_rgb(ax, CRAFT_Y0 + 3 * P - 3, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    /* What a log makes: four planks. */
    draw(&c, &hb);
    CHECK_EQ_INT(slot_is(CRAFT_OUT_X, CRAFT_OUT_Y, BLOCK_PLANKS, 4), 1);
    /* Sticks: their icon, four. */
    c.cell[4] = BLOCK_PLANKS;
    c.cell[7] = BLOCK_PLANKS;
    c.count[7] = 1;
    draw(&c, &hb);
    CHECK_EQ_INT(slot_is(CRAFT_OUT_X, CRAFT_OUT_Y, ITEM_STICK, 4), 1);
    CHECK_EQ_INT(slot_is(cell_x(7), cell_y(7), BLOCK_PLANKS, 1), 1);
    /* Nothing made: an empty slot. */
    c.cell[0] = BLOCK_SAND;
    c.count[0] = 1;
    draw(&c, &hb);
    CHECK_EQ_INT(slot_is(CRAFT_OUT_X, CRAFT_OUT_Y, BLOCK_AIR, 0), 1);
}

static void test_dragged(void)
{
    Craft c;
    Hotbar hb;
    int gx = 150 - P / 2, gy = 60 - P / 2;

    hotbar_init(&hb); /* slot 1: dirt */
    craft_init(&c);
    c.open = true;
    c.drag = 1;
    c.drag_x = 150;
    c.drag_y = 60;
    draw(&c, &hb);
    /* The dirt under the finger, the slot it came from framed in gold. */
    CHECK_EQ_INT(slot_is(gx, gy, BLOCK_DIRT, 0), 1);
    CHECK_EQ_INT(is_rgb(HOTBAR_X0 + P - 1, HOTBAR_Y0 - 1, SETTINGS_GOLD_R, SETTINGS_GOLD_G,
                        SETTINGS_GOLD_B), 1);
    CHECK_EQ_INT(is_rgb(HOTBAR_X0 - 1, HOTBAR_Y0 - 1, 7, 7, 7), 1); /* not slot 0 */
    /* Its count is not drawn under the finger: one goes at a time. */
    hb.count[1] = 9;
    draw(&c, &hb);
    CHECK_EQ_INT(slot_is(gx, gy, BLOCK_DIRT, 0), 1);
    /* From an empty slot: no block under the finger. */
    c.drag = 7;
    draw(&c, &hb);
    memset(s_ref, 7, sizeof s_ref);
    CHECK_EQ_INT(unlike_box(gx, gy, P, P), 0);
    /* No drag: none. */
    c.drag = CRAFT_NONE;
    hb.block[7] = BLOCK_STONE;
    draw(&c, &hb);
    CHECK_EQ_INT(unlike_box(gx, gy, P, P), 0);
    CHECK_EQ_INT(is_rgb(HOTBAR_X0 + P - 1, HOTBAR_Y0 - 1, 7, 7, 7), 1);
}

void test_craft_draw(void)
{
    test_shut();
    test_open();
    test_dragged();
}
