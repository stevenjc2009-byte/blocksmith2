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
#include "recipe.h"
#include "saveui.h"
#include "test.h"
#include "tool.h"

/* Row 5-10: the recipe list's second page. The bed made sixteen recipes,
 * one past a page (CRAFT_LIST_MAX); while more than a page can be made, a
 * MORE button under LIST / GRID turns to the next page, and on the last
 * it reads BACK and turns to the first. A list that shrinks back onto one
 * page shows that page. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static int lx(int i) { return CRAFT_X0 + (i % CRAFT_LIST_COLS) * P + P / 2; }
static int ly(int i) { return CRAFT_Y0 + (i / CRAFT_LIST_COLS) * P + P / 2; }
#define PAGE_X (CRAFT_PAGE_X + CRAFT_MODE_W / 2)
#define PAGE_Y (CRAFT_PAGE_Y + CRAFT_MODE_H / 2)
#define MODE_X (CRAFT_MODE_X + CRAFT_MODE_W / 2)
#define MODE_Y (CRAFT_MODE_Y + CRAFT_MODE_H / 2)

/* Enough in the bag to make every recipe once: a log, planks, sand,
 * cobblestone, sticks, charcoal and three white wool (the bed's). */
static void stock(Hotbar *hb, Bag *bag)
{
    /* itm-: books for the bookshelf and oak slabs for the barrel, their
     * recipes Minecraft's now, so the list stays as it was. */
    static const int k_id[11] = { BLOCK_LOG, BLOCK_PLANKS, BLOCK_SAND, BLOCK_COBBLESTONE, ITEM_STICK,
                                  ITEM_CHARCOAL, BLOCK_WOOL_WHITE, BLOCK_AIR, BLOCK_AIR,
                                  ITEM_BOOK, BLOCK_OAK_SLAB };
    static const int k_n[11] = { 1, 64, 4, 64, 64, 1, 3, 0, 0, 3, 2 };
    int s;

    hotbar_init(hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb->block[s] = BLOCK_AIR;
        hb->count[s] = 0;
    }
    bag_init(bag);
    for (s = 0; s < 11; s++) {
        bag->block[s] = k_id[s];
        bag->count[s] = k_n[s];
    }
}

static int count_of(const Hotbar *hb, const Bag *bag, int id)
{
    int s, n = 0;

    for (s = 0; s < HOTBAR_SLOTS; s++)
        n += hb->block[s] == id ? hb->count[s] : 0;
    for (s = 0; s < BAG_SLOTS; s++)
        n += bag->block[s] == id ? bag->count[s] : 0;
    return n;
}

/* The list open on a crafting table (3 by 3 recipes too). */
static void open_list(Craft *c, Bag *bag)
{
    craft_init(c);
    craft_open_table(c, bag, 0, 0, 0);
    c->list = true;
}

static void page_list(void)
{
    const Recipe *list[CRAFT_LIST_ALL];
    Craft c;
    Hotbar hb;
    Bag bag;
    int n;

    stock(&hb, &bag);
    open_list(&c, &bag);
    n = craft_list(&hb, &bag, craft_side(&c), list, CRAFT_LIST_ALL);
    /* shp-: and 7 of the 12 shaped blocks' (the oak and cobblestone stairs
     * and slabs, the trapdoor, fence and gate: no stone, sandstone or glass). */
    CHECK_EQ_INT(n, recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 1 - 2 - 2 - 1 - 3 + 7 + 1 + 1); /* circ-: the lever, last; 9-08: the iron, gold and diamond swords not made (no iron, gold or gem); swd-: both swords made, string's recipe gone; bed fix: the bed's white wool and the charcoal made black wool too (dye-: no longer: black wool is an ink sac's dye's); bkt-: no iron, no bucket; blk-: of its own the bookshelf only; row 6-03: no wheat, no bread; row 6-07: no tool to upgrade; cav- group: no coal, no iron; sto-: no string or rod, one charcoal (no enchanting table) */
    CHECK_EQ_INT(n > CRAFT_LIST_MAX, 1);
    CHECK_EQ_INT(list[CRAFT_LIST_MAX + 2]->out, BLOCK_DOOR); /* sto-: the barrel's before it; swd-: and the two swords' */
    CHECK_EQ_INT(list[CRAFT_LIST_MAX + 3]->out, BLOCK_BED);
    CHECK_EQ_INT(list[n - 10]->out, BLOCK_SIGN); /* row 6-06: the rail's, the minecart's and the boat's; row 7-10: the sign's last */
    CHECK_EQ_INT(list[n - 3]->out, BLOCK_OAK_FENCE_GATE); /* shp-: the shaped blocks' after */
    CHECK_EQ_INT(list[n - 2]->out, BLOCK_BOOKSHELF); /* blk-: its own last (dye-: no black wool after it) */
    CHECK_EQ_INT(list[n - 1]->out, BLOCK_LEVER); /* circ-: from the sticks and cobblestone, after it */
    craft_init(&c); /* no table: 2 by 2 only, one page */
    CHECK_EQ_INT(craft_list(&hb, &bag, craft_side(&c), list, CRAFT_LIST_ALL) <= CRAFT_LIST_MAX, 1);
    /* The button: under LIST / GRID, clear of it, the list and the hotbar. */
    CHECK_EQ_INT(craft_page_hit(CRAFT_PAGE_X, CRAFT_PAGE_Y), 1);
    CHECK_EQ_INT(craft_page_hit(CRAFT_PAGE_X + CRAFT_MODE_W - 1, CRAFT_PAGE_Y + CRAFT_MODE_H - 1), 1);
    CHECK_EQ_INT(craft_page_hit(CRAFT_PAGE_X - 1, PAGE_Y), 0);
    CHECK_EQ_INT(craft_page_hit(CRAFT_PAGE_X + CRAFT_MODE_W, PAGE_Y), 0);
    CHECK_EQ_INT(craft_page_hit(PAGE_X, CRAFT_PAGE_Y - 1), 0);
    CHECK_EQ_INT(craft_page_hit(PAGE_X, CRAFT_PAGE_Y + CRAFT_MODE_H), 0);
    CHECK_EQ_INT(craft_page_hit(MODE_X, MODE_Y), 0);
    CHECK_EQ_INT(craft_mode_hit(PAGE_X, PAGE_Y), 0);
    CHECK_EQ_INT(craft_list_at(PAGE_X, PAGE_Y), -1);
    CHECK_EQ_INT(hotbar_slot_at(PAGE_X, PAGE_Y), -1);
    CHECK_EQ_INT(CRAFT_PAGE_Y > CRAFT_MODE_Y + CRAFT_MODE_H, 1);
    CHECK_EQ_INT(CRAFT_PAGE_X + CRAFT_MODE_W < CRAFT_X0, 1);
    CHECK_EQ_INT(CRAFT_PAGE_Y + CRAFT_MODE_H < HOTBAR_Y0, 1);
}

static void page_press(void)
{
    const Recipe *list[CRAFT_LIST_ALL];
    Craft c;
    Hotbar hb, hb0;
    Bag bag, bag0;
    int n;

    stock(&hb, &bag);
    open_list(&c, &bag);
    CHECK_EQ_INT(craft_list_page(&c, recipe_count()), 0);
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    CHECK_EQ_INT(c.page, 1);
    CHECK_EQ_INT(c.list, 1);
    CHECK_EQ_INT(craft_list_page(&c, recipe_count()), 1);
    /* blk-: the bookshelf and black wool on a third page (swd-: after two
     * shaped blocks); an empty slot there makes nothing, and BACK then MORE
     * come round to the second again. */
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    CHECK_EQ_INT(c.page, 2);
    hb0 = hb;
    bag0 = bag;
    craft_list_press(&c, &hb, &bag, lx(4), ly(4));
    CHECK_EQ_INT(memcmp(&hb, &hb0, sizeof hb) == 0 && memcmp(&bag, &bag0, sizeof bag) == 0, 1);
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    CHECK_EQ_INT(c.page, 1);
    /* Its fourth slot (sto-: the door's first; swd-: the torch's and ladder's
     * before, pushed over by the swords): the bed, from the three wool and three planks. */
    craft_list_press(&c, &hb, &bag, lx(3), ly(3));
    CHECK_EQ_INT(count_of(&hb, &bag, BLOCK_BED), 1);
    CHECK_EQ_INT(count_of(&hb, &bag, BLOCK_WOOL_WHITE), 0);
    CHECK_EQ_INT(count_of(&hb, &bag, BLOCK_PLANKS), 61);
    /* The bed made, the door, the hoes, the rail, the minecart, the boat,
     * the sign, shp-'s 7 shaped blocks and blk-'s bookshelf fill page 2:
     * two pages, the third holding only the lever (circ-) (swd-: with no sand or charcoal, the swords' two). */
    CHECK_EQ_INT(c.page, 1);
    bag.block[2] = bag.block[5] = BLOCK_AIR;
    bag.count[2] = bag.count[5] = 0;
    CHECK_EQ_INT(craft_list(&hb, &bag, craft_side(&c), list, CRAFT_LIST_ALL), 2 * CRAFT_LIST_MAX + 1);
    bag.block[3] = BLOCK_AIR; /* row 6-03: and no cobblestone, so no stone hoe either */
    bag.count[3] = 0;
    bag.block[4] = BLOCK_AIR; /* shp-: and no sticks, or the oak stairs, slab and trapdoor make two pages */
    bag.count[4] = 0;
    n = craft_list(&hb, &bag, craft_side(&c), list, CRAFT_LIST_ALL);
    /* No wool left: one page again, the first showing; the button does
     * nothing, and the first slot is the first recipe's (planks). */
    CHECK_EQ_INT(craft_list_page(&c, n), 0); /* row 6-07: no upgrades; row 6-03: no bread, bed, furnace or stone tools; row 7-10: the sign's one more */
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    CHECK_EQ_INT(craft_list_page(&c, n), 0);
    CHECK_EQ_INT(craft_list(&hb, &bag, craft_side(&c), list, CRAFT_LIST_ALL) <= CRAFT_LIST_MAX, 1); /* row 7-10: the sign too, still one page */
    craft_list_press(&c, &hb, &bag, lx(0), ly(0));
    CHECK_EQ_INT(count_of(&hb, &bag, BLOCK_LOG), 0);
    CHECK_EQ_INT(count_of(&hb, &bag, BLOCK_PLANKS), 65);
    CHECK_EQ_INT(count_of(&hb, &bag, BLOCK_BED), 1);

    /* BACK, on the last page, turns to the first. */
    stock(&hb, &bag);
    open_list(&c, &bag);
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y); /* blk-: the bookshelf's third page */
    CHECK_EQ_INT(c.page, 2);
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    CHECK_EQ_INT(c.page, 0);
    /* GRID and back to LIST, or the crafting shut, start at the first page. */
    craft_list_press(&c, &hb, &bag, PAGE_X, PAGE_Y);
    craft_list_press(&c, &hb, &bag, MODE_X, MODE_Y);
    CHECK_EQ_INT(c.list, 0);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, MODE_X, MODE_Y), 1);
    CHECK_EQ_INT(c.list, 1);
    CHECK_EQ_INT(c.page, 0);
    c.page = 1;
    craft_init(&c);
    CHECK_EQ_INT(c.page, 0);
    /* A page past the list's end, or below 0, shows the first. */
    c.page = 1;
    CHECK_EQ_INT(craft_list_page(&c, CRAFT_LIST_MAX), 0);
    CHECK_EQ_INT(craft_list_page(&c, CRAFT_LIST_MAX + 1), 1);
    c.page = CRAFT_LIST_PAGES;
    CHECK_EQ_INT(craft_list_page(&c, CRAFT_LIST_ALL), 0);
    c.page = -1;
    CHECK_EQ_INT(craft_list_page(&c, CRAFT_LIST_ALL), 0);
}

static const unsigned char *at(const unsigned char *buf, int x, int y)
{
    return &buf[(x * BH + (BH - 1 - y)) * 3];
}

static int unlike_box(int x0, int y0, int w, int h)
{
    int x, y, n = 0;

    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += memcmp(at(s_pic, x, y), at(s_ref, x, y), 3) != 0;
    return n;
}

/* Is the MORE / BACK box as a SAVE-grey box with text in white draws it?
 * NULL: nothing drawn there. */
static int page_button_is(const char *text)
{
    memset(s_ref, 7, sizeof s_ref);
    if (text != NULL) {
        bag_rect_bgr8(s_ref, BW, BH, CRAFT_PAGE_X, CRAFT_PAGE_Y, CRAFT_MODE_W, CRAFT_MODE_H, SAVEUI_R,
                      SAVEUI_G, SAVEUI_B);
        font_draw_bgr8(s_ref, BW, BH, CRAFT_PAGE_X + (CRAFT_MODE_W - font_text_width(text, 2)) / 2,
                       CRAFT_PAGE_Y + (CRAFT_MODE_H - FONT_H * 2) / 2, text, 2, 255, 255, 255);
    }
    return unlike_box(CRAFT_PAGE_X - 1, CRAFT_PAGE_Y - 1, CRAFT_MODE_W + 2, CRAFT_MODE_H + 2) == 0;
}

/* Is list slot i as the slot (id, count) draws? */
static int slot_is(int i, int id, int count)
{
    int x0 = CRAFT_X0 + (i % CRAFT_LIST_COLS) * P, y0 = CRAFT_Y0 + (i / CRAFT_LIST_COLS) * P;

    memset(s_ref, 7, sizeof s_ref);
    hotbar_slot_draw_bgr8(s_ref, BW, BH, x0, y0, id, s_atlas);
    hotbar_stack_draw_bgr8(s_ref, BW, BH, x0, y0, id, count);
    return unlike_box(x0, y0, P, P) == 0;
}

static void draw(const Craft *c, const Hotbar *hb, const Bag *bag)
{
    memset(s_pic, 7, sizeof s_pic);
    craft_list_draw_bgr8(s_pic, BW, BH, c, hb, bag, s_atlas);
}

static void page_draw(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    blocktex_build(s_atlas);
    stock(&hb, &bag);
    open_list(&c, &bag);
    draw(&c, &hb, &bag);
    CHECK_EQ_INT(page_button_is("MORE"), 1);
    CHECK_EQ_INT(slot_is(0, recipe_at(0)->out, recipe_at(0)->n), 1);
    CHECK_EQ_INT(slot_is(CRAFT_LIST_MAX - 1, BLOCK_FURNACE, 1), 1); /* sto-: the barrel's before it; no rod or enchanting table */
    CHECK_EQ_INT(slot_is(10, ITEM_WOOD_SWORD, TOOL_WOOD_USES), 1); /* swd-: the swords after the table */
    CHECK_EQ_INT(slot_is(11, ITEM_STONE_SWORD, TOOL_STONE_USES), 1);
    c.page = 2; /* blk-: the bookshelf on a third page (dye-: black wool no longer after it) */
    draw(&c, &hb, &bag);
    CHECK_EQ_INT(page_button_is("BACK"), 1);
    CHECK_EQ_INT(slot_is(2, BLOCK_BOOKSHELF, 1), 1); /* swd-: two shaped blocks before them */
    CHECK_EQ_INT(slot_is(3, BLOCK_LEVER, 1), 1); /* circ- */
    CHECK_EQ_INT(slot_is(4, BLOCK_AIR, 0), 1);
    c.page = 1;
    draw(&c, &hb, &bag);
    CHECK_EQ_INT(page_button_is("MORE"), 1);
    CHECK_EQ_INT(slot_is(0, BLOCK_TORCH, 4), 1); /* swd-: pushed over by the two swords */
    CHECK_EQ_INT(slot_is(1, BLOCK_LADDER, 3), 1);
    CHECK_EQ_INT(slot_is(2, BLOCK_DOOR, 3), 1); /* sto-: pushed over by the barrel */
    CHECK_EQ_INT(slot_is(3, BLOCK_BED, 1), 1);
    CHECK_EQ_INT(slot_is(4, ITEM_WOOD_HOE, TOOL_WOOD_USES), 1); /* row 6-03 */
    CHECK_EQ_INT(slot_is(6, BLOCK_RAIL, 16), 1); /* row 6-06 */
    CHECK_EQ_INT(slot_is(7, ITEM_MINECART, 1), 1);
    CHECK_EQ_INT(slot_is(8, ITEM_BOAT, 1), 1);
    CHECK_EQ_INT(slot_is(9, BLOCK_SIGN, 3), 1); /* row 7-10 */
    CHECK_EQ_INT(slot_is(10, BLOCK_OAK_STAIRS, 4), 1); /* shp-: the shaped blocks' after */
    bag.count[6] = 0; /* no wool, no bed or black wool: blk-'s bookshelf comes back to page 2's last slot, the last page */
    bag.block[6] = BLOCK_AIR;
    bag.count[2] = bag.count[5] = 0; /* swd-: and no sand or charcoal (no sandstone, torch), for the swords' two */
    bag.block[2] = bag.block[5] = BLOCK_AIR;
    draw(&c, &hb, &bag);
    CHECK_EQ_INT(slot_is(CRAFT_LIST_MAX - 1, BLOCK_BOOKSHELF, 1), 1);
    CHECK_EQ_INT(page_button_is("MORE"), 1); /* circ-: the lever on a third page */
    /* One page: no button, page 1 or not. */
    bag.count[7] = 0;
    bag.block[7] = BLOCK_AIR;
    bag.count[3] = 0; /* row 6-03: and the cobblestone */
    bag.block[3] = BLOCK_AIR;
    bag.count[4] = 0; /* shp-: and the sticks, or the oak stairs, slab and trapdoor make two pages */
    bag.block[4] = BLOCK_AIR;
    draw(&c, &hb, &bag);
    CHECK_EQ_INT(page_button_is(NULL), 1);
    CHECK_EQ_INT(slot_is(0, recipe_at(0)->out, recipe_at(0)->n), 1);
    c.list = false; /* the grid showing: no button either */
    stock(&hb, &bag);
    draw(&c, &hb, &bag);
    CHECK_EQ_INT(page_button_is(NULL), 1);
}

void test_craft_page(void)
{
    page_list();
    page_press();
    page_draw();
}
