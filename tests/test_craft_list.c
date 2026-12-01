#include <string.h>

#include "bag.h"
#include "block.h"
#include "craft.h"
#include "craft_list.h"
#include "hotbar.h"
#include "item.h"
#include "recipe.h"
#include "test.h"

/* Row 5-07: the recipe list (craft_list.c): what it can make, in what
 * order, making takes from the bag first and needs room, where the button
 * and slots lie, and a press in each view. Drawing is in
 * test_craft_draw.c. */

#define P HOTBAR_PITCH

static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
static int hy(void) { return HOTBAR_Y0 + P / 2; }
static int lx(int i) { return CRAFT_X0 + (i % CRAFT_LIST_COLS) * P + P / 2; }
static int ly(int i) { return CRAFT_Y0 + (i / CRAFT_LIST_COLS) * P + P / 2; }
#define MODE_X (CRAFT_MODE_X + CRAFT_MODE_W / 2)
#define MODE_Y (CRAFT_MODE_Y + CRAFT_MODE_H / 2)
#define TAB_X (CRAFT_TAB_X + CRAFT_TAB_W / 2)
#define TAB_Y (CRAFT_TAB_Y + CRAFT_TAB_H / 2)

static void empty(Hotbar *hb, Bag *bag)
{
    int s;

    hotbar_init(hb);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb->block[s] = BLOCK_AIR;
        hb->count[s] = 0;
    }
    bag_init(bag);
}

static void put(int *block, int *count, int id, int n)
{
    *block = id;
    *count = n;
}

/* Recipe i of recipe.c: 0 planks from a log, 1 sticks, 2 sandstone. */
static const Recipe *R(int i) { return recipe_at(i); }

static void test_can_make(void)
{
    Hotbar hb;
    Bag bag;

    empty(&hb, &bag);
    CHECK_EQ_INT(craft_can_make(R(0), &hb, &bag), 0);
    CHECK_EQ_INT(craft_can_make(R(1), &hb, &bag), 0);
    CHECK_EQ_INT(craft_can_make(R(2), &hb, &bag), 0);
    /* One oak log anywhere: planks (blk-: another wood's log makes its
     * own, a recipe of recipe_blk.c, not this one). */
    put(&bag.block[20], &bag.count[20], BLOCK_LOG, 1);
    CHECK_EQ_INT(craft_can_make(R(0), &hb, &bag), 1);
    put(&bag.block[20], &bag.count[20], BLOCK_ACACIA_LOG, 1);
    CHECK_EQ_INT(craft_can_make(R(0), &hb, &bag), 0);
    empty(&hb, &bag);
    put(&hb.block[8], &hb.count[8], BLOCK_LOG, 1);
    CHECK_EQ_INT(craft_can_make(R(0), &hb, &bag), 1);
    put(&hb.block[8], &hb.count[8], BLOCK_PLANKS, 1); /* a plank is not a log */
    CHECK_EQ_INT(craft_can_make(R(0), &hb, &bag), 0);
    /* Sticks need two planks: one is not enough, one here and one there is. */
    CHECK_EQ_INT(craft_can_make(R(1), &hb, &bag), 0);
    put(&bag.block[0], &bag.count[0], BLOCK_PLANKS, 1);
    CHECK_EQ_INT(craft_can_make(R(1), &hb, &bag), 1);
    empty(&hb, &bag);
    put(&hb.block[3], &hb.count[3], BLOCK_PLANKS, 2); /* or two in one stack */
    CHECK_EQ_INT(craft_can_make(R(1), &hb, &bag), 1);
    /* Sandstone needs four sand: three is not enough. */
    put(&bag.block[4], &bag.count[4], BLOCK_SAND, 3);
    CHECK_EQ_INT(craft_can_make(R(2), &hb, &bag), 0);
    put(&hb.block[0], &hb.count[0], BLOCK_SAND, 1);
    CHECK_EQ_INT(craft_can_make(R(2), &hb, &bag), 1);
    CHECK_EQ_INT(craft_can_make(R(0), &hb, &bag), 0);
    /* Asking leaves the hotbar and bag as they were. */
    CHECK_EQ_INT(hb.count[0], 1);
    CHECK_EQ_INT(bag.count[4], 3);
    CHECK_EQ_INT(hb.count[3], 2);
    /* A shape's empty cells need nothing (tools, row 5-08, have them). */
    {
        static const Recipe gap = { 2, 2, { BLOCK_SAND, BLOCK_AIR, BLOCK_AIR, BLOCK_SAND },
                                    BLOCK_GRAVEL, 1 };

        empty(&hb, &bag);
        put(&bag.block[2], &bag.count[2], BLOCK_SAND, 2);
        CHECK_EQ_INT(craft_can_make(&gap, &hb, &bag), 1);
        CHECK_EQ_INT(craft_list_make(&gap, &hb, &bag), 1);
        CHECK_EQ_INT(bag.block[2], BLOCK_AIR);
        CHECK_EQ_INT(hb.block[0], BLOCK_GRAVEL);
        CHECK_EQ_INT(hb.count[0], 1);
    }
}

static void test_list(void)
{
    Hotbar hb;
    Bag bag;
    const Recipe *out[CRAFT_LIST_MAX];

    /* The pages hold every recipe; when they no longer can, the list
     * needs another page before a recipe can go missing from it (row
     * 5-10: the bed's made sixteen, past one page). */
    CHECK_EQ_INT(recipe_count() <= CRAFT_LIST_ALL, 1);
    empty(&hb, &bag);
    CHECK_EQ_INT(craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_MAX), 0);
    put(&bag.block[1], &bag.count[1], BLOCK_SAND, 4);
    CHECK_EQ_INT(craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_MAX), 1);
    CHECK_EQ_INT(out[0] == R(2), 1);
    /* All three, in the table's order whatever the slots' order. */
    put(&hb.block[2], &hb.count[2], BLOCK_PLANKS, 2);
    put(&bag.block[9], &bag.count[9], BLOCK_LOG, 1); /* blk-: oak, for recipe 0 */
    CHECK_EQ_INT(craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_MAX), 3);
    CHECK_EQ_INT(out[0] == R(0), 1);
    CHECK_EQ_INT(out[1] == R(1), 1);
    CHECK_EQ_INT(out[2] == R(2), 1);
    /* Room for fewer: the count still says all, only max are written. */
    out[1] = NULL;
    CHECK_EQ_INT(craft_list(&hb, &bag, CRAFT_SIDE, out, 1), 3);
    CHECK_EQ_INT(out[0] == R(0), 1);
    CHECK_EQ_INT(out[1] == NULL, 1);
}

static void test_make(void)
{
    Hotbar hb, hb0;
    Bag bag, bag0;
    int s;

    /* A log in the bag: gone, four planks given (onto the hotbar first). */
    hotbar_init(&hb); /* grass, dirt, stone, torch, sand; 5 on empty */
    bag_init(&bag);
    put(&bag.block[5], &bag.count[5], BLOCK_LOG, 1);
    CHECK_EQ_INT(craft_list_make(R(0), &hb, &bag), 1);
    CHECK_EQ_INT(bag.block[5], BLOCK_AIR);
    CHECK_EQ_INT(bag.count[5], 0);
    CHECK_EQ_INT(hb.block[5], BLOCK_PLANKS);
    CHECK_EQ_INT(hb.count[5], 4);
    /* The bag's go before the hotbar's: the block in hand stays. */
    put(&hb.block[6], &hb.count[6], BLOCK_LOG, 3);
    put(&bag.block[7], &bag.count[7], BLOCK_LOG, 2); /* blk-: oak, for recipe 0 */
    CHECK_EQ_INT(craft_list_make(R(0), &hb, &bag), 1);
    CHECK_EQ_INT(hb.count[6], 3);
    CHECK_EQ_INT(bag.count[7], 1);
    CHECK_EQ_INT(hb.count[5], 8); /* onto the planks already there */
    /* Two planks from one stack: two fewer, four sticks. */
    CHECK_EQ_INT(craft_list_make(R(1), &hb, &bag), 1);
    CHECK_EQ_INT(hb.count[5], 6);
    CHECK_EQ_INT(hb.block[7], ITEM_STICK);
    CHECK_EQ_INT(hb.count[7], 4);
    /* Not enough: false, nothing changed. */
    hb0 = hb;
    bag0 = bag;
    CHECK_EQ_INT(craft_list_make(R(2), &hb, &bag), 0);
    CHECK_EQ_INT(memcmp(&hb, &hb0, sizeof hb), 0);
    CHECK_EQ_INT(memcmp(&bag, &bag0, sizeof bag), 0);
    /* No room for what it makes: false, nothing taken. */
    empty(&hb, &bag);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        put(&hb.block[s], &hb.count[s], BLOCK_STONE, STACK_MAX);
    for (s = 0; s < BAG_SLOTS; s++)
        put(&bag.block[s], &bag.count[s], BLOCK_DIRT, STACK_MAX);
    put(&bag.block[3], &bag.count[3], BLOCK_LOG, 2);
    hb0 = hb;
    bag0 = bag;
    CHECK_EQ_INT(craft_list_make(R(0), &hb, &bag), 0);
    CHECK_EQ_INT(memcmp(&hb, &hb0, sizeof hb), 0);
    CHECK_EQ_INT(memcmp(&bag, &bag0, sizeof bag), 0);
    /* But the slot the last log leaves is room enough. */
    bag.count[3] = 1;
    CHECK_EQ_INT(craft_list_make(R(0), &hb, &bag), 1);
    CHECK_EQ_INT(bag.block[3], BLOCK_PLANKS);
    CHECK_EQ_INT(bag.count[3], 4);
}

static void test_hits(void)
{
    int i;

    CHECK_EQ_INT(craft_mode_hit(CRAFT_MODE_X, CRAFT_MODE_Y), 1);
    CHECK_EQ_INT(craft_mode_hit(CRAFT_MODE_X + CRAFT_MODE_W - 1, CRAFT_MODE_Y + CRAFT_MODE_H - 1), 1);
    CHECK_EQ_INT(craft_mode_hit(CRAFT_MODE_X - 1, CRAFT_MODE_Y), 0);
    CHECK_EQ_INT(craft_mode_hit(CRAFT_MODE_X + CRAFT_MODE_W, CRAFT_MODE_Y), 0);
    CHECK_EQ_INT(craft_mode_hit(CRAFT_MODE_X, CRAFT_MODE_Y - 1), 0);
    CHECK_EQ_INT(craft_mode_hit(CRAFT_MODE_X, CRAFT_MODE_Y + CRAFT_MODE_H), 0);
    /* Clear of the grid's panel and the hotbar. */
    CHECK_EQ_INT(CRAFT_MODE_X + CRAFT_MODE_W <= CRAFT_X0 - CRAFT_PAD, 1);
    CHECK_EQ_INT(CRAFT_MODE_Y + CRAFT_MODE_H <= HOTBAR_Y0, 1);
    for (i = 0; i < CRAFT_LIST_MAX; i++) {
        CHECK_EQ_INT(craft_list_at(lx(i), ly(i)), i);
        CHECK_EQ_INT(craft_list_at(lx(i) - P / 2, ly(i) - P / 2), i);
        CHECK_EQ_INT(craft_list_at(lx(i) + P / 2 - 1, ly(i) + P / 2 - 1), i);
    }
    CHECK_EQ_INT(craft_list_at(CRAFT_X0 - 1, CRAFT_Y0), -1);
    CHECK_EQ_INT(craft_list_at(CRAFT_X0, CRAFT_Y0 - 1), -1);
    CHECK_EQ_INT(craft_list_at(CRAFT_X0 + CRAFT_LIST_COLS * P, CRAFT_Y0), -1);
    CHECK_EQ_INT(craft_list_at(CRAFT_X0, CRAFT_Y0 + CRAFT_LIST_ROWS * P), -1);
    /* The list's last column ends where the grid's made slot does. */
    CHECK_EQ_INT(CRAFT_X0 + CRAFT_LIST_COLS * P, CRAFT_OUT_X + P);
}

static void test_press(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    craft_init(&c);
    CHECK_EQ_INT(c.list, 0);
    empty(&hb, &bag);
    put(&hb.block[0], &hb.count[0], BLOCK_LOG, 2);
    /* Shut, the button's place is not CRAFT's. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, MODE_X, MODE_Y), 0);
    CHECK_EQ_INT(c.list, 0);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    /* A log in the grid; LIST gives it back and shows the list. */
    c.cell[4] = BLOCK_LOG;
    c.count[4] = 1;
    hb.count[0] = 1;
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, MODE_X, MODE_Y), 1);
    CHECK_EQ_INT(c.list, 1);
    CHECK_EQ_INT(c.cell[4], BLOCK_AIR);
    CHECK_EQ_INT(c.count[4], 0);
    CHECK_EQ_INT(hb.count[0], 2);
    /* List slot 0: planks from one log. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, lx(0), ly(0)), 1);
    CHECK_EQ_INT(hb.count[0], 1);
    CHECK_EQ_INT(hb.block[1], BLOCK_PLANKS);
    CHECK_EQ_INT(hb.count[1], 4);
    /* Now planks and sticks: slot 1 makes sticks. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, lx(1), ly(1)), 1);
    CHECK_EQ_INT(hb.count[1], 2);
    CHECK_EQ_INT(hb.block[2], ITEM_STICK);
    /* A slot past the list does nothing; nor does the grid's made slot. */
    put(&hb.block[0], &hb.count[0], BLOCK_AIR, 0);
    put(&hb.block[1], &hb.count[1], BLOCK_AIR, 0);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, lx(0), ly(0)), 1);
    CHECK_EQ_INT(hb.block[0], BLOCK_AIR);
    CHECK_EQ_INT(hb.count[2], 4);
    /* A hotbar tap chooses, and starts no drag. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, hx(6), hy()), 1);
    CHECK_EQ_INT(hb.chosen, 6);
    CHECK_EQ_INT(c.drag, CRAFT_NONE);
    /* Anywhere else is still CRAFT's while it is open. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, 300, 70), 1);
    /* GRID swaps back; CRAFT shut and opened again keeps the view. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, MODE_X, MODE_Y), 1);
    CHECK_EQ_INT(c.list, 0);
    craft_press(&c, &hb, &bag, MODE_X, MODE_Y);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    CHECK_EQ_INT(c.open, 0);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    CHECK_EQ_INT(c.open, 1);
    CHECK_EQ_INT(c.list, 1);
}

void test_craft_list(void)
{
    test_can_make();
    test_list();
    test_make();
    test_hits();
    test_press();
}
