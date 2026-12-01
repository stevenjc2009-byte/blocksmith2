#include "bag.h"
#include "block.h"
#include "craft.h"
#include "fps.h"
#include "font.h"
#include "hotbar.h"
#include "hud.h"
#include "item.h"
#include "test.h"

/* Row 5-06: the crafting grid (craft.c): where it lies, a drag from the
 * hotbar puts one, a tap takes a stack back, the made slot makes, shutting
 * gives everything back. Drawing is in test_craft_draw.c. */

#define P HOTBAR_PITCH

static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
static int hy(void) { return HOTBAR_Y0 + P / 2; }
static int cx(int i) { return CRAFT_X0 + (i % CRAFT_SIDE) * P + P / 2; }
static int cy(int i) { return CRAFT_Y0 + (i / CRAFT_SIDE) * P + P / 2; }
#define TAB_X (CRAFT_TAB_X + CRAFT_TAB_W / 2)
#define TAB_Y (CRAFT_TAB_Y + CRAFT_TAB_H / 2)
#define OUT_X (CRAFT_OUT_X + P / 2)
#define OUT_Y (CRAFT_OUT_Y + P / 2)

/* Every slot empty. */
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

/* Every slot a full stack of stone. */
static void full(Hotbar *hb, Bag *bag)
{
    int s;

    empty(hb, bag);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb->block[s] = BLOCK_STONE;
        hb->count[s] = STACK_MAX;
    }
    for (s = 0; s < BAG_SLOTS; s++) {
        bag->block[s] = BLOCK_STONE;
        bag->count[s] = STACK_MAX;
    }
}

/* A drag from hotbar slot k to (x, y), let go there. */
static void drag(Craft *c, Hotbar *hb, Bag *bag, int k, int x, int y)
{
    CHECK_EQ_INT(craft_press(c, hb, bag, hx(k), hy()), 1);
    CHECK_EQ_INT(c->drag, k);
    craft_move(c, (hx(k) + x) / 2, (hy() + y) / 2);
    craft_move(c, x, y);
    craft_release(c, hb);
    CHECK_EQ_INT(c->drag, CRAFT_NONE);
}

static void test_where(void)
{
    int i, fps_right = FPS_BOX_X + font_text_width("30 FPS", FPS_SCALE) + 2 * FPS_PAD;

    CHECK_EQ_INT(CRAFT_TAB_X, 102); /* row 7-04 */
    CHECK_EQ_INT(craft_tab_hit(TAB_X, TAB_Y), 1);
    CHECK_EQ_INT(craft_tab_hit(CRAFT_TAB_X, CRAFT_TAB_Y), 1);
    CHECK_EQ_INT(craft_tab_hit(CRAFT_TAB_X - 1, TAB_Y), 0);
    CHECK_EQ_INT(craft_tab_hit(CRAFT_TAB_X + CRAFT_TAB_W, TAB_Y), 0);
    CHECK_EQ_INT(craft_tab_hit(TAB_X, CRAFT_TAB_Y + CRAFT_TAB_H), 0);
    /* Clear of the frame counter, BAG and the hearts; CRAFT fits on it. */
    CHECK_EQ_INT(fps_right <= CRAFT_TAB_X, 1);
    CHECK_EQ_INT(CRAFT_TAB_X + CRAFT_TAB_W < BAG_TAB_X, 1);
    CHECK_EQ_INT(CRAFT_TAB_Y + CRAFT_TAB_H <= HUD_Y, 1);
    CHECK_EQ_INT(font_text_width("CRAFT", 2) < CRAFT_TAB_W, 1);
    /* The grid: each slot's middle and corners; nothing round it. */
    for (i = 0; i < CRAFT_CELLS; i++) {
        int x0 = CRAFT_X0 + (i % CRAFT_SIDE) * P, y0 = CRAFT_Y0 + (i / CRAFT_SIDE) * P;

        CHECK_EQ_INT(craft_cell_at(cx(i), cy(i)), i);
        CHECK_EQ_INT(craft_cell_at(x0, y0), i);
        CHECK_EQ_INT(craft_cell_at(x0 + P - 1, y0 + P - 1), i);
    }
    CHECK_EQ_INT(craft_cell_at(CRAFT_X0 - 1, cy(0)), -1);
    CHECK_EQ_INT(craft_cell_at(CRAFT_X0 + 3 * P, cy(0)), -1);
    CHECK_EQ_INT(craft_cell_at(cx(0), CRAFT_Y0 - 1), -1);
    CHECK_EQ_INT(craft_cell_at(cx(0), CRAFT_Y0 + 3 * P), -1);
    CHECK_EQ_INT(craft_cell_at(OUT_X, OUT_Y), -1);
    /* The made slot, past the arrow; not a grid slot. */
    CHECK_EQ_INT(craft_out_hit(OUT_X, OUT_Y), 1);
    CHECK_EQ_INT(craft_out_hit(CRAFT_OUT_X, CRAFT_OUT_Y), 1);
    CHECK_EQ_INT(craft_out_hit(CRAFT_OUT_X - 1, OUT_Y), 0);
    CHECK_EQ_INT(craft_out_hit(CRAFT_OUT_X + P, OUT_Y), 0);
    CHECK_EQ_INT(craft_out_hit(OUT_X, CRAFT_OUT_Y - 1), 0);
    CHECK_EQ_INT(craft_out_hit(OUT_X, CRAFT_OUT_Y + P), 0);
    CHECK_EQ_INT(craft_out_hit(cx(5), cy(5)), 0);
    /* The panel round it all: under the hearts, over the hotbar, on screen. */
    CHECK_EQ_INT(CRAFT_Y0 - CRAFT_PAD >= HUD_Y + HUD_ICON, 1);
    CHECK_EQ_INT(CRAFT_Y0 + 3 * P + CRAFT_PAD <= HOTBAR_Y0, 1);
    CHECK_EQ_INT(CRAFT_X0 - CRAFT_PAD >= 0 && CRAFT_OUT_X + P + CRAFT_PAD <= 320, 1);
}

static void test_open_shut(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    empty(&hb, &bag);
    craft_init(&c);
    CHECK_EQ_INT(c.open, 0);
    CHECK_EQ_INT(c.drag, CRAFT_NONE);
    for (int i = 0; i < CRAFT_CELLS; i++)
        CHECK_EQ_INT(c.cell[i] == BLOCK_AIR && c.count[i] == 0, 1);
    /* Shut, it lets every press but CRAFT's go by. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, hx(2), hy()), 0);
    CHECK_EQ_INT(c.drag, CRAFT_NONE);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, cx(4), cy(4)), 0);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, TAB_X, TAB_Y), 1);
    CHECK_EQ_INT(c.open, 1);
    /* Open, every press is its own, even on nothing. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, 300, 70), 1);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, TAB_X, TAB_Y), 1);
    CHECK_EQ_INT(c.open, 0);
}

static void test_drag(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    empty(&hb, &bag);
    hb.block[0] = BLOCK_LOG;
    hb.count[0] = 3;
    hb.block[1] = BLOCK_SAND;
    hb.count[1] = 5;
    hb.chosen = 7;
    craft_init(&c);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    /* One log at a time onto the middle slot; the last one empties slot 0. */
    drag(&c, &hb, &bag, 0, cx(4), cy(4));
    CHECK_EQ_INT(c.cell[4], BLOCK_LOG);
    CHECK_EQ_INT(c.count[4], 1);
    CHECK_EQ_INT(hb.count[0], 2);
    drag(&c, &hb, &bag, 0, cx(4) + 10, cy(4) - 10);
    drag(&c, &hb, &bag, 0, cx(4), cy(4));
    CHECK_EQ_INT(c.count[4], 3);
    CHECK_EQ_INT(hb.block[0], BLOCK_AIR);
    CHECK_EQ_INT(hb.count[0], 0);
    /* From an empty slot: nothing. */
    drag(&c, &hb, &bag, 0, cx(3), cy(3));
    CHECK_EQ_INT(c.cell[3], BLOCK_AIR);
    CHECK_EQ_INT(c.count[3], 0);
    /* Sand onto the logs: turned down. Onto an empty slot: one. */
    drag(&c, &hb, &bag, 1, cx(4), cy(4));
    CHECK_EQ_INT(c.cell[4], BLOCK_LOG);
    CHECK_EQ_INT(c.count[4], 3);
    CHECK_EQ_INT(hb.count[1], 5);
    drag(&c, &hb, &bag, 1, cx(0), cy(0));
    CHECK_EQ_INT(c.cell[0], BLOCK_SAND);
    CHECK_EQ_INT(c.count[0], 1);
    CHECK_EQ_INT(hb.count[1], 4);
    /* A full grid slot takes no more. */
    c.count[0] = STACK_MAX;
    drag(&c, &hb, &bag, 1, cx(0), cy(0));
    CHECK_EQ_INT(c.count[0], STACK_MAX);
    CHECK_EQ_INT(hb.count[1], 4);
    /* Let go over nothing, the made slot or another hotbar slot: nothing. */
    drag(&c, &hb, &bag, 1, 300, 70);
    drag(&c, &hb, &bag, 1, OUT_X, OUT_Y);
    drag(&c, &hb, &bag, 1, hx(5), hy());
    CHECK_EQ_INT(hb.count[1], 4);
    CHECK_EQ_INT(hb.chosen, 7);
    /* Let go on the slot it began on: chosen, nothing moved. */
    drag(&c, &hb, &bag, 1, hx(1) + 5, hy() - 5);
    CHECK_EQ_INT(hb.chosen, 1);
    CHECK_EQ_INT(hb.count[1], 4);
    /* An empty slot is chosen the same way. */
    drag(&c, &hb, &bag, 6, hx(6), hy());
    CHECK_EQ_INT(hb.chosen, 6);
    /* No press, no drag: moving and letting go do nothing. */
    craft_move(&c, cx(8), cy(8));
    CHECK_EQ_INT(c.drag, CRAFT_NONE);
    craft_release(&c, &hb);
    CHECK_EQ_INT(c.cell[8], BLOCK_AIR);
    /* Let go where the press began, the finger never moved: chosen. */
    craft_press(&c, &hb, &bag, hx(2), hy());
    craft_release(&c, &hb);
    CHECK_EQ_INT(hb.chosen, 2);
}

static void test_take_back(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    empty(&hb, &bag);
    hb.block[0] = BLOCK_DIRT;
    hb.count[0] = 1;
    craft_init(&c);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    c.cell[4] = BLOCK_LOG;
    c.count[4] = 3;
    c.cell[8] = BLOCK_DIRT;
    c.count[8] = 2;
    /* A tap on a grid slot: its stack back, onto a stack of its kind first. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, cx(8), cy(8)), 1);
    CHECK_EQ_INT(c.cell[8], BLOCK_AIR);
    CHECK_EQ_INT(c.count[8], 0);
    CHECK_EQ_INT(hb.count[0], 3);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, cx(4), cy(4)), 1);
    CHECK_EQ_INT(hb.block[1], BLOCK_LOG);
    CHECK_EQ_INT(hb.count[1], 3);
    CHECK_EQ_INT(c.cell[4], BLOCK_AIR);
    /* An empty slot: nothing. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, cx(4), cy(4)), 1);
    CHECK_EQ_INT(hb.block[2], BLOCK_AIR);
    /* No room: as much as fits goes back, the rest stays. */
    full(&hb, &bag);
    hb.block[3] = BLOCK_LOG;
    hb.count[3] = STACK_MAX - 2;
    c.cell[2] = BLOCK_LOG;
    c.count[2] = 5;
    craft_press(&c, &hb, &bag, cx(2), cy(2));
    CHECK_EQ_INT(hb.count[3], STACK_MAX);
    CHECK_EQ_INT(c.cell[2], BLOCK_LOG);
    CHECK_EQ_INT(c.count[2], 3);
}

static void test_make(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    empty(&hb, &bag);
    craft_init(&c);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    CHECK_EQ_INT(craft_recipe(&c) == 0, 1);
    c.cell[4] = BLOCK_LOG; /* blk-: the other woods' logs make their own planks (test_blk.c) */
    c.count[4] = 2;
    CHECK_EQ_INT(craft_recipe(&c) != 0 && craft_recipe(&c)->out == BLOCK_PLANKS, 1);
    /* A tap on the made slot: four planks, one log used. */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, OUT_X, OUT_Y), 1);
    CHECK_EQ_INT(hb.block[0], BLOCK_PLANKS);
    CHECK_EQ_INT(hb.count[0], 4);
    CHECK_EQ_INT(c.count[4], 1);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(hb.count[0], 8);
    CHECK_EQ_INT(c.cell[4], BLOCK_AIR);
    CHECK_EQ_INT(c.count[4], 0);
    /* Nothing left: nothing made. */
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 0);
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, OUT_X, OUT_Y), 1);
    CHECK_EQ_INT(hb.count[0], 8);
    /* Sticks: one from each of the two slots. */
    c.cell[1] = BLOCK_PLANKS;
    c.count[1] = 1;
    c.cell[4] = BLOCK_PLANKS;
    c.count[4] = 2;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(hb.block[1], ITEM_STICK);
    CHECK_EQ_INT(hb.count[1], 4);
    CHECK_EQ_INT(c.cell[1], BLOCK_AIR);
    CHECK_EQ_INT(c.count[4], 1);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 0); /* one plank: nothing */
    CHECK_EQ_INT(c.count[4], 1);
    /* No room for all four: nothing made, nothing used. */
    full(&hb, &bag);
    hb.block[5] = BLOCK_PLANKS;
    hb.count[5] = STACK_MAX - 3;
    c.cell[4] = BLOCK_LOG;
    c.count[4] = 1;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 0);
    CHECK_EQ_INT(hb.count[5], STACK_MAX - 3);
    CHECK_EQ_INT(c.count[4], 1);
    /* Room for exactly four: made. */
    hb.count[5] = STACK_MAX - 4;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(hb.count[5], STACK_MAX);
    CHECK_EQ_INT(c.cell[4], BLOCK_AIR);
    /* Into the bag when the hotbar is full. */
    full(&hb, &bag);
    bag.block[20] = BLOCK_AIR;
    bag.count[20] = 0;
    c.cell[0] = BLOCK_SAND;
    c.cell[1] = BLOCK_SAND;
    c.cell[3] = BLOCK_SAND;
    c.cell[4] = BLOCK_SAND;
    c.count[0] = c.count[1] = c.count[3] = c.count[4] = 1;
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(bag.block[20], BLOCK_SANDSTONE);
    CHECK_EQ_INT(bag.count[20], 1);
}

static void test_close_fold(void)
{
    Craft c;
    Hotbar hb, hb2;
    Bag bag, bag2;

    empty(&hb, &bag);
    craft_init(&c);
    craft_press(&c, &hb, &bag, TAB_X, TAB_Y);
    c.cell[0] = BLOCK_LOG;
    c.count[0] = 2;
    c.cell[5] = BLOCK_SAND;
    c.count[5] = 1;
    /* Folding gives into the copies and leaves the grid and the real slots. */
    hb2 = hb;
    bag2 = bag;
    craft_fold(&c, &hb2, &bag2);
    CHECK_EQ_INT(hb2.block[0] == BLOCK_LOG && hb2.count[0] == 2, 1);
    CHECK_EQ_INT(hb2.block[1] == BLOCK_SAND && hb2.count[1] == 1, 1);
    CHECK_EQ_INT(c.cell[0] == BLOCK_LOG && c.count[0] == 2 && c.cell[5] == BLOCK_SAND, 1);
    CHECK_EQ_INT(hb.block[0], BLOCK_AIR);
    /* CRAFT again: shut, everything given back. */
    craft_press(&c, &hb, &bag, hx(4), hy()); /* a drag begun */
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, TAB_X, TAB_Y), 1);
    CHECK_EQ_INT(c.open, 0);
    CHECK_EQ_INT(c.drag, CRAFT_NONE);
    CHECK_EQ_INT(hb.block[0] == BLOCK_LOG && hb.count[0] == 2, 1);
    CHECK_EQ_INT(hb.block[1] == BLOCK_SAND && hb.count[1] == 1, 1);
    CHECK_EQ_INT(c.cell[0] == BLOCK_AIR && c.count[0] == 0 && c.cell[5] == BLOCK_AIR, 1);
    /* No room: shut all the same, the items stay in the grid. */
    full(&hb, &bag);
    c.open = true;
    c.cell[7] = ITEM_APPLE;
    c.count[7] = 2;
    craft_close(&c, &hb, &bag);
    CHECK_EQ_INT(c.open, 0);
    CHECK_EQ_INT(c.cell[7] == ITEM_APPLE && c.count[7] == 2, 1);
    hb2 = hb;
    bag2 = bag;
    craft_fold(&c, &hb2, &bag2); /* nor in a copy */
    CHECK_EQ_INT(hb2.block[0] == BLOCK_STONE && bag2.block[26] == BLOCK_STONE, 1);
}

void test_craft(void)
{
    test_where();
    test_open_shut();
    test_drag();
    test_take_back();
    test_make();
    test_close_fold();
}
