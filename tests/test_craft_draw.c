#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "craft.h"
#include "craft_list.h"
#include "font.h"
#include "hotbar.h"
#include "item.h"
#include "settings.h"
#include "test.h"

/* Row 5-06: how the crafting grid looks (craft_draw_bgr8()): CRAFT shut
 * and open, the grid's slots and counts, the arrow, what it makes, and the
 * dragged slot's block under the finger. Row 5-07: the LIST / GRID button
 * and the recipe list (craft_list_draw_bgr8()). */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static Bag s_bag;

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
    craft_draw_bgr8(s_pic, BW, BH, c, hb, &s_bag, s_atlas);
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
    c.table = true; /* row 5-09: the whole 3 by 3, from a crafting table */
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

/* The button's box, as a SAVE-grey box with text in white draws it. */
static int button_is(const char *text)
{
    memset(s_ref, 7, sizeof s_ref);
    bag_rect_bgr8(s_ref, BW, BH, CRAFT_MODE_X, CRAFT_MODE_Y, CRAFT_MODE_W, CRAFT_MODE_H, SAVEUI_R,
                  SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(s_ref, BW, BH, CRAFT_MODE_X + (CRAFT_MODE_W - font_text_width(text, 2)) / 2,
                   CRAFT_MODE_Y + (CRAFT_MODE_H - FONT_H * 2) / 2, text, 2, 255, 255, 255);
    return unlike_box(CRAFT_MODE_X - 1, CRAFT_MODE_Y - 1, CRAFT_MODE_W + 2, CRAFT_MODE_H + 2) == 0;
}

static int list_x(int i) { return CRAFT_X0 + (i % CRAFT_LIST_COLS) * P; }
static int list_y(int i) { return CRAFT_Y0 + (i / CRAFT_LIST_COLS) * P; }

static void test_list_view(void)
{
    Craft c;
    Hotbar hb;
    int i, pw = CRAFT_LIST_COLS * P, ph = CRAFT_LIST_ROWS * P;

    blocktex_build(s_atlas);
    hotbar_init(&hb);
    craft_init(&c);
    c.open = true;
    draw(&c, &hb); /* the grid: the button says LIST */
    CHECK_EQ_INT(button_is("LIST"), 1);
    /* The list, nothing to make: GRID, the dark panel, the two lines. */
    for (i = 0; i < HOTBAR_SLOTS; i++) {
        hb.block[i] = BLOCK_AIR;
        hb.count[i] = 0;
    }
    c.list = true;
    c.cell[4] = BLOCK_LOG; /* the grid's is not drawn under the list */
    c.count[4] = 1;
    draw(&c, &hb);
    CHECK_EQ_INT(button_is("GRID"), 1);
    memset(s_ref, 7, sizeof s_ref);
    bag_rect_bgr8(s_ref, BW, BH, CRAFT_X0 - CRAFT_PAD, CRAFT_Y0 - CRAFT_PAD, pw + 2 * CRAFT_PAD,
                  ph + 2 * CRAFT_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    font_draw_bgr8(s_ref, BW, BH, CRAFT_X0 + (pw - font_text_width("NOTHING", 2)) / 2,
                   CRAFT_Y0 + (ph / 2 - FONT_H * 2) / 2, "NOTHING", 2, 255, 255, 255);
    font_draw_bgr8(s_ref, BW, BH, CRAFT_X0 + (pw - font_text_width("TO MAKE", 2)) / 2,
                   CRAFT_Y0 + ph / 2 + (ph / 2 - FONT_H * 2) / 2, "TO MAKE", 2, 255, 255, 255);
    CHECK_EQ_INT(unlike_box(CRAFT_X0 - CRAFT_PAD - 1, CRAFT_Y0 - CRAFT_PAD - 1,
                            pw + 2 * CRAFT_PAD + 2, ph + 2 * CRAFT_PAD + 2), 0);
    /* A log, two planks, four sand: planks, sticks, sandstone, then empty
     * slots; still no grid, arrow or made slot. */
    hb.block[0] = BLOCK_SAND;
    hb.count[0] = 4;
    hb.block[5] = BLOCK_PLANKS;
    hb.count[5] = 2;
    s_bag.block[26] = BLOCK_LOG; /* blk-: an oak log's are these planks */
    s_bag.count[26] = 1;
    draw(&c, &hb);
    CHECK_EQ_INT(slot_is(list_x(0), list_y(0), BLOCK_PLANKS, 4), 1);
    CHECK_EQ_INT(slot_is(list_x(1), list_y(1), ITEM_STICK, 4), 1);
    CHECK_EQ_INT(slot_is(list_x(2), list_y(2), BLOCK_SANDSTONE, 1), 1);
    for (i = 3; i < CRAFT_LIST_MAX; i++)
        CHECK_EQ_INT(slot_is(list_x(i), list_y(i), BLOCK_AIR, 0), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 - 2, CRAFT_Y0 - 2, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + pw + CRAFT_PAD, CRAFT_Y0, 7, 7, 7), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0, CRAFT_Y0 + ph + CRAFT_PAD, 7, 7, 7), 1);
    bag_init(&s_bag);
}

void test_craft_draw(void)
{
    bag_init(&s_bag);
    test_list_view();
    test_shut();
    test_open();
    test_dragged();
}
