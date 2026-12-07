#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "chest.h"
#include "font.h"
#include "invsort.h"
#include "item.h"
#include "saveui.h"
#include "settings.h"
#include "test.h"

/* Row 5-09: a chest's screen drawn (chest.h): nothing while shut; open,
 * its word, CLOSE, the wood panel and its 27 slots where the bag's are,
 * or the bag's slots on the dark panel with BAG lit, and the gold frame on
 * the held slot wherever it is. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static Boxes s_bs;
static Bag s_bag;
static Chest s_c;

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

static void draw(void)
{
    memset(s_pic, 7, sizeof s_pic);
    chest_draw_bgr8(s_pic, BW, BH, &s_c, &s_bs, &s_bag, s_atlas);
}

static int slot_x(int s) { return BAG_X0 + (s % BAG_COLS) * P; }
static int slot_y(int s) { return BAG_Y0 + (s / BAG_COLS) * P; }

/* Is panel slot s as the slot (block, count) draws there? */
static int slot_is(int s, int block, int count)
{
    memset(s_ref, 7, sizeof s_ref);
    hotbar_slot_draw_bgr8(s_ref, BW, BH, slot_x(s), slot_y(s), block, s_atlas);
    hotbar_stack_draw_bgr8(s_ref, BW, BH, slot_x(s), slot_y(s), block, count);
    return unlike_box(slot_x(s), slot_y(s), P, P) == 0;
}

/* Pixels that differ from s_ref anywhere. */
static int unlike_all(void) { return unlike_box(0, 0, BW, BH); }

/* Does the word sit there, white, as font_draw_bgr8 draws it at size 2? */
static int word_at(int x0, int y0, const char *word)
{
    int x, y, n = 0;

    memcpy(s_ref, s_pic, sizeof s_ref);
    font_draw_bgr8(s_ref, BW, BH, x0, y0, word, 2, 255, 255, 255);
    for (y = y0; y < y0 + FONT_H * 2; y++)
        for (x = x0; x < x0 + font_text_width(word, 2); x++)
            n += is_rgb(x, y, 255, 255, 255);
    return n > 0 && unlike_all() == 0;
}

static void test_shut(void)
{
    chest_init(&s_c);
    box_init(&s_bs);
    bag_init(&s_bag);
    box_get(&s_bs, 0, 0, 0); /* a Box where a shut screen's place points */
    draw();
    memset(s_ref, 7, sizeof s_ref);
    CHECK_EQ_INT(unlike_all(), 0); /* shut: nothing */
    /* Open, its Box gone: nothing either. */
    chest_open(&s_c, &s_bs, 1, 1, 1);
    box_free(box_at(&s_bs, 1, 1, 1));
    draw();
    CHECK_EQ_INT(unlike_all(), 0);
}

static void test_chest_view(void)
{
    Box *b;
    int s, ok = 1;

    chest_init(&s_c);
    box_init(&s_bs);
    bag_init(&s_bag);
    chest_open(&s_c, &s_bs, 1, 1, 1);
    b = box_at(&s_bs, 1, 1, 1);
    b->block[13] = BLOCK_STONE; /* second row, fifth across */
    b->count[13] = 40;
    b->block[26] = ITEM_STONE_PICKAXE; /* a tool: its wear bar */
    b->count[26] = 3;
    s_bag.block[13] = BLOCK_DIRT;
    s_bag.count[13] = 5;
    draw();
    CHECK_EQ_INT(word_at(CHEST_LABEL_X, CHEST_LABEL_Y, "CHEST"), 1);
    CHECK_EQ_INT(is_rgb(CHEST_CLOSE_X + 1, CHEST_CLOSE_Y + 1, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(CHEST_CLOSE_X + CHEST_CLOSE_W - 1, CHEST_CLOSE_Y + CHEST_CLOSE_H - 1, SAVEUI_R,
                        SAVEUI_G, SAVEUI_B), 1);
    CHECK_EQ_INT(is_rgb(CHEST_CLOSE_X + CHEST_CLOSE_W, CHEST_CLOSE_Y, SAVEUI_R, SAVEUI_G, SAVEUI_B), 0);
    CHECK_EQ_INT(word_at(CHEST_CLOSE_X + (CHEST_CLOSE_W - font_text_width("CLOSE", 2)) / 2,
                         CHEST_CLOSE_Y + (CHEST_CLOSE_H - FONT_H * 2) / 2, "CLOSE"), 1);
    /* The wood panel, BAG_PAD round the slots. */
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, CHEST_WOOD_R, CHEST_WOOD_G, CHEST_WOOD_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 + BAG_COLS * P + BAG_PAD - 1, BAG_Y0 + BAG_ROWS * P + BAG_PAD - 1,
                        CHEST_WOOD_R, CHEST_WOOD_G, CHEST_WOOD_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD - 1, BAG_Y0, CHEST_WOOD_R, CHEST_WOOD_G, CHEST_WOOD_B), 0);
    /* The chest's slots, not the bag's; BAG not lit. */
    for (s = 0; s < BOX_SLOTS; s++)
        ok &= slot_is(s, b->block[s], b->count[s]);
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X + 1, BAG_TAB_Y + 1, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 0);
}

static void test_bag_view(void)
{
    int s, ok = 1;

    s_c.bag_view = true;
    draw();
    CHECK_EQ_INT(word_at(CHEST_LABEL_X, CHEST_LABEL_Y, "BAG"), 1);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X + 1, BAG_TAB_Y + 1, BAG_OPEN_R, BAG_OPEN_G, BAG_OPEN_B), 1);
    CHECK_EQ_INT(is_rgb(BAG_TAB_X + BAG_TAB_W - 1, BAG_TAB_Y + BAG_TAB_H - 1, BAG_OPEN_R, BAG_OPEN_G,
                        BAG_OPEN_B), 1);
    CHECK_EQ_INT(word_at(BAG_TAB_X + (BAG_TAB_W - font_text_width("BAG", 2)) / 2,
                         BAG_TAB_Y + (BAG_TAB_H - FONT_H * 2) / 2, "BAG"), 1);
    CHECK_EQ_INT(is_rgb(BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B), 1);
    for (s = 0; s < BAG_SLOTS; s++)
        ok &= slot_is(s, s_bag.block[s], s_bag.count[s]);
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(is_rgb(CHEST_CLOSE_X + 1, CHEST_CLOSE_Y + 1, SAVEUI_R, SAVEUI_G, SAVEUI_B), 1);
    s_c.bag_view = false;
}

/* Held h: the picture is the one with nothing held plus the gold frame
 * round the slot at (x0, y0), and nothing else. */
/* UI-4: with a slot held the chest's SORT reads MOVE. */
static void ref_move(void)
{
    invsort_button_bgr8(s_ref, BW, BH, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H, true);
}

static int gold_only_at(int h, int x0, int y0)
{
    int changed;

    s_c.held = CHEST_NONE;
    draw();
    memcpy(s_ref, s_pic, sizeof s_ref);
    s_c.held = h;
    draw();
    changed = unlike_all();
    bag_gold_bgr8(s_ref, BW, BH, x0, y0);
    ref_move();
    s_c.held = CHEST_NONE;
    return changed > 0 && unlike_all() == 0;
}

static void test_chest_held(void)
{
    /* Chest slot 13, hotbar slot 2, bag slot 13 (in the bag's view only). */
    CHECK_EQ_INT(gold_only_at(13, slot_x(13), slot_y(13)), 1);
    CHECK_EQ_INT(gold_only_at(CHEST_HOTBAR + 2, HOTBAR_X0 + 2 * P, HOTBAR_Y0), 1);
    s_c.held = CHEST_BAG + 13; /* the bag's slot, the chest shown: no frame */
    draw();
    s_c.held = CHEST_NONE;
    memcpy(s_ref, s_pic, sizeof s_ref);
    draw();
    invsort_button_bgr8(s_pic, BW, BH, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H,
                        true); /* UI-4: held, so MOVE */
    CHECK_EQ_INT(unlike_all(), 0);
    s_c.bag_view = true;
    CHECK_EQ_INT(gold_only_at(CHEST_BAG + 13, slot_x(13), slot_y(13)), 1);
    CHECK_EQ_INT(gold_only_at(CHEST_HOTBAR + 8, HOTBAR_X0 + 8 * P, HOTBAR_Y0), 1);
    s_c.held = 13; /* the chest's slot, the bag shown: no frame */
    draw();
    s_c.held = CHEST_NONE;
    memcpy(s_ref, s_pic, sizeof s_ref);
    draw();
    invsort_button_bgr8(s_pic, BW, BH, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H,
                        true); /* UI-4: held, so MOVE */
    CHECK_EQ_INT(unlike_all(), 0);
    s_c.bag_view = false;
}

void test_chest_draw(void)
{
    blocktex_build(s_atlas);
    test_shut();
    test_chest_view();
    test_bag_view();
    test_chest_held();
}
