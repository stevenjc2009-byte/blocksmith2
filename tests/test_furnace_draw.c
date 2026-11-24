#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "box.h"
#include "chest.h"
#include "font.h"
#include "furnace.h"
#include "furnace_ui.h"
#include "hotbar.h"
#include "test.h"

/* Row 5-09 (third part): a furnace's screen drawn (furnace_ui.h): FURNACE
 * over the grey panel, its three slots where they are tapped, the flame
 * burning down and the arrow filling, the gold frame on what is held,
 * and BAG's view as a chest's. */

#define P HOTBAR_PITCH
#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static Chest s_c;
static Boxes s_bs;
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

static int unlike_box(int x0, int y0, int w, int h)
{
    int x, y, n = 0;

    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
    return n;
}

static void draw(void)
{
    memset(s_pic, 7, sizeof s_pic);
    chest_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_bag, s_atlas);
}

static int cell_x(int s) { return BAG_X0 + (s % BAG_COLS) * P; }
static int cell_y(int s) { return BAG_Y0 + (s / BAG_COLS) * P; }

/* Is the panel's place cell drawn as the slot (block, count) draws? */
static int slot_is(int cell, int block, int count)
{
    memset(s_ref, 7, sizeof s_ref);
    hotbar_slot_draw_bgr8(s_ref, BW, BH, cell_x(cell), cell_y(cell), block, s_atlas);
    hotbar_stack_draw_bgr8(s_ref, BW, BH, cell_x(cell), cell_y(cell), block, count);
    return unlike_box(cell_x(cell), cell_y(cell), P, P) == 0;
}

static int word_at(int x0, int y0, const char *word)
{
    int x, y, n = 0;

    memcpy(s_ref, s_pic, sizeof s_ref);
    font_draw_bgr8(s_ref, BW, BH, x0, y0, word, 2, 255, 255, 255);
    for (y = y0; y < y0 + FONT_H * 2; y++)
        for (x = x0; x < x0 + font_text_width(word, 2); x++)
            n += is_rgb(x, y, 255, 255, 255);
    return n > 0 && unlike_box(0, 0, BW, BH) == 0;
}

#define FLAME_MID (FURNACE_UI_FLAME_X + FURNACE_UI_FLAME_W / 2)
#define ARROW_MID (FURNACE_UI_ARROW_Y + FURNACE_UI_ARROW_H / 2)

static int flame_lit(int y) { return is_rgb(FLAME_MID, y, FURNACE_UI_FLAME_R, FURNACE_UI_FLAME_G, FURNACE_UI_FLAME_B); }
static int flame_dark(int y) { return is_rgb(FLAME_MID, y, FURNACE_UI_DARK_R, FURNACE_UI_DARK_G, FURNACE_UI_DARK_B); }
static int arrow_lit(int x) { return is_rgb(x, ARROW_MID, 255, 255, 255); }
static int arrow_dark(int x) { return is_rgb(x, ARROW_MID, FURNACE_UI_DARK_R, FURNACE_UI_DARK_G, FURNACE_UI_DARK_B); }

static void test_draw(void)
{
    Box *b;
    int cell, grey = 0, top = FURNACE_UI_FLAME_Y, bottom = FURNACE_UI_FLAME_Y + FURNACE_UI_FLAME_H - 1;
    int left = FURNACE_UI_ARROW_X, right = FURNACE_UI_ARROW_X + FURNACE_UI_ARROW_W - 1;

    blocktex_build(s_atlas);
    chest_init(&s_c);
    box_init(&s_bs);
    bag_init(&s_bag);
    chest_open(&s_c, &s_bs, 1, 2, 3);
    s_c.oven = true; /* as use_open_chest() sets it for a furnace (test_furnace_ui.c) */
    b = box_at(&s_bs, 1, 2, 3);
    b->block[FURNACE_IN] = BLOCK_COBBLESTONE;
    b->count[FURNACE_IN] = 12;
    b->block[FURNACE_FUEL] = BLOCK_PLANKS;
    b->count[FURNACE_FUEL] = 3;
    b->block[FURNACE_OUT] = BLOCK_STONE;
    b->count[FURNACE_OUT] = 40;
    draw();
    CHECK_EQ_INT(word_at(CHEST_LABEL_X, CHEST_LABEL_Y, "FURNACE"), 1);
    /* The grey panel, its three slots where they are tapped, grey where
     * the chest's other slots would be. */
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, FURNACE_UI_R, FURNACE_UI_G, FURNACE_UI_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 + BAG_COLS * P + BAG_PAD - 1, BAG_Y0 + BAG_ROWS * P + BAG_PAD - 1,
                        FURNACE_UI_R, FURNACE_UI_G, FURNACE_UI_B), 1);
    CHECK_EQ_INT(slot_is(FURNACE_UI_IN_CELL, BLOCK_COBBLESTONE, 12), 1);
    CHECK_EQ_INT(slot_is(FURNACE_UI_FUEL_CELL, BLOCK_PLANKS, 3), 1);
    CHECK_EQ_INT(slot_is(FURNACE_UI_OUT_CELL, BLOCK_STONE, 40), 1);
    for (cell = 0; cell < BAG_SLOTS; cell++)
        grey += is_rgb(cell_x(cell) + 2, cell_y(cell) + 2, FURNACE_UI_R, FURNACE_UI_G, FURNACE_UI_B);
    CHECK_EQ_INT(grey, BAG_SLOTS - FURNACE_SLOTS);
    /* Out: the flame and the arrow dark. */
    CHECK_EQ_INT(flame_dark(top) && flame_dark(bottom) && arrow_dark(left) && arrow_dark(right), 1);
    /* Half its burning left: the flame's lower half lit. Half cooked: the
     * arrow's left half filled. */
    b->burn = 7500;
    b->burn_max = 15000;
    b->cook = FURNACE_COOK_MS / 2;
    draw();
    CHECK_EQ_INT(flame_lit(bottom) && flame_lit(top + FURNACE_UI_FLAME_H / 2), 1);
    CHECK_EQ_INT(flame_dark(top) && flame_dark(top + FURNACE_UI_FLAME_H / 2 - 1), 1);
    CHECK_EQ_INT(arrow_lit(left) && arrow_lit(left + FURNACE_UI_ARROW_W / 2 - 1), 1);
    CHECK_EQ_INT(arrow_dark(left + FURNACE_UI_ARROW_W / 2) && arrow_dark(right), 1);
    /* Just lit: all of it. */
    b->burn = b->burn_max;
    draw();
    CHECK_EQ_INT(flame_lit(top) && flame_lit(bottom), 1);
    /* How much shows. */
    b->burn = 1;
    CHECK_EQ_INT(furnace_ui_flame(b), 1); /* the last of it still shows */
    b->burn = 0;
    CHECK_EQ_INT(furnace_ui_flame(b), 0);
    b->burn = 5;
    b->burn_max = 0;
    CHECK_EQ_INT(furnace_ui_flame(b), 0);
    b->burn = 20000;
    b->burn_max = 15000;
    CHECK_EQ_INT(furnace_ui_flame(b), FURNACE_UI_FLAME_H);
    b->cook = 0;
    CHECK_EQ_INT(furnace_ui_arrow(b), 0);
    b->cook = FURNACE_COOK_MS - 1;
    CHECK_EQ_INT(furnace_ui_arrow(b), FURNACE_UI_ARROW_W - 1);
    b->cook = FURNACE_COOK_MS;
    CHECK_EQ_INT(furnace_ui_arrow(b), FURNACE_UI_ARROW_W);
    /* The gold frame on the held furnace slot, or hotbar slot. */
    b->burn = b->burn_max = b->cook = 0;
    draw();
    memcpy(s_ref, s_pic, sizeof s_ref);
    s_c.held = FURNACE_FUEL;
    draw();
    bag_gold_bgr8(s_ref, BW, BH, cell_x(FURNACE_UI_FUEL_CELL), cell_y(FURNACE_UI_FUEL_CELL));
    CHECK_EQ_INT(unlike_box(0, 0, BW, BH), 0);
    s_c.held = CHEST_NONE;
    draw();
    memcpy(s_ref, s_pic, sizeof s_ref);
    s_c.held = CHEST_HOTBAR + 4;
    draw();
    bag_gold_bgr8(s_ref, BW, BH, HOTBAR_X0 + 4 * P, HOTBAR_Y0);
    CHECK_EQ_INT(unlike_box(0, 0, BW, BH), 0);
    /* BAG: the bag's slots on their own panel, not the furnace's. */
    s_c.held = CHEST_NONE;
    s_c.bag_view = true;
    draw();
    CHECK_EQ_INT(word_at(CHEST_LABEL_X, CHEST_LABEL_Y, "BAG"), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, FURNACE_UI_R, FURNACE_UI_G, FURNACE_UI_B), 0);
    CHECK_EQ_INT(slot_is(FURNACE_UI_IN_CELL, s_bag.block[FURNACE_UI_IN_CELL],
                         s_bag.count[FURNACE_UI_IN_CELL]), 1);
}

void test_furnace_draw(void)
{
    test_draw();
}
