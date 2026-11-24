#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "craft.h"
#include "craft_list.h"
#include "hotbar.h"
#include "item.h"
#include "test.h"
#include "tool.h"

/* Row 5-08: a tool's count is its uses left, never drawn as digits: the
 * hotbar, the bag, the grid's output and the recipe list all draw it
 * through hotbar_stack_draw_bgr8() (a wear bar, or nothing when new).
 * Each check draws the screen, then draws the digits over a copy: if the
 * digits were there already the copy is unchanged. A block's count shows
 * the other way (the copy stays the same), so the check can tell. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];

/* Did drawing count's digits at slot (x0, y0) change the picture? */
static int digits_new(int x0, int y0, int count)
{
    memcpy(s_ref, s_pic, sizeof s_ref);
    hotbar_count_draw_bgr8(s_ref, BW, BH, x0, y0, count);
    return memcmp(s_ref, s_pic, sizeof s_ref) != 0;
}

static void test_hotbar_bag(void)
{
    Hotbar hb;
    Bag bag;

    hotbar_init(&hb);
    hb.block[2] = ITEM_WOOD_PICKAXE; /* new */
    hb.count[2] = TOOL_WOOD_USES;
    hb.block[4] = ITEM_STONE_AXE; /* used */
    hb.count[4] = 30;
    hb.block[6] = BLOCK_DIRT;
    hb.count[6] = 37;
    memset(s_pic, 7, sizeof s_pic);
    hotbar_draw_bgr8(s_pic, BW, BH, &hb, s_atlas);
    CHECK_EQ_INT(digits_new(HOTBAR_X0 + 2 * P, HOTBAR_Y0, TOOL_WOOD_USES), 1);
    CHECK_EQ_INT(digits_new(HOTBAR_X0 + 4 * P, HOTBAR_Y0, 30), 1);
    CHECK_EQ_INT(digits_new(HOTBAR_X0 + 6 * P, HOTBAR_Y0, 37), 0); /* a block: drawn */

    bag_init(&bag);
    bag.open = true;
    bag.block[1] = ITEM_STONE_SHOVEL;
    bag.count[1] = TOOL_STONE_USES;
    bag.block[BAG_COLS + 3] = ITEM_WOOD_AXE;
    bag.count[BAG_COLS + 3] = 12;
    bag.block[5] = ITEM_STICK;
    bag.count[5] = 9;
    memset(s_pic, 7, sizeof s_pic);
    bag_draw_bgr8(s_pic, BW, BH, &bag, s_atlas);
    CHECK_EQ_INT(digits_new(BAG_X0 + P, BAG_Y0, TOOL_STONE_USES), 1);
    CHECK_EQ_INT(digits_new(BAG_X0 + 3 * P, BAG_Y0 + P, 12), 1);
    CHECK_EQ_INT(digits_new(BAG_X0 + 5 * P, BAG_Y0, 9), 0);
}

static void test_grid_list(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;
    int i;

    hotbar_init(&hb);
    for (i = 0; i < HOTBAR_SLOTS; i++) {
        hb.block[i] = BLOCK_AIR;
        hb.count[i] = 0;
    }
    bag_init(&bag);
    /* A wood pickaxe in the 3 by 3's output: made new, no digits. */
    craft_init(&c);
    c.open = true;
    c.table = true;
    for (i = 0; i < 3; i++) {
        c.cell[i] = BLOCK_PLANKS;
        c.count[i] = 1;
    }
    c.cell[4] = c.cell[7] = ITEM_STICK;
    c.count[4] = c.count[7] = 1;
    memset(s_pic, 7, sizeof s_pic);
    craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
    CHECK_EQ_INT(digits_new(CRAFT_OUT_X, CRAFT_OUT_Y, TOOL_WOOD_USES), 1);
    /* A log: 4 planks out, and its digits are there. */
    craft_init(&c);
    c.open = true;
    c.cell[0] = BLOCK_LOG;
    c.count[0] = 1;
    memset(s_pic, 7, sizeof s_pic);
    craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
    CHECK_EQ_INT(digits_new(CRAFT_OUT_X, CRAFT_OUT_Y, 4), 0);

    /* The list at a table: sticks first (4, digits), the pickaxe second. */
    craft_init(&c);
    c.open = true;
    c.table = true;
    c.list = true;
    hb.block[0] = BLOCK_PLANKS;
    hb.count[0] = 3;
    hb.block[1] = ITEM_STICK;
    hb.count[1] = 2;
    memset(s_pic, 7, sizeof s_pic);
    craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
    CHECK_EQ_INT(digits_new(CRAFT_X0, CRAFT_Y0, 4), 0);
    CHECK_EQ_INT(digits_new(CRAFT_X0 + P, CRAFT_Y0, TOOL_WOOD_USES), 1);
}

void test_tool_digits(void)
{
    test_hotbar_bag();
    test_grid_list();
}
