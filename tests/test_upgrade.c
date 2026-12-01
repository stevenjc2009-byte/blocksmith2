#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "craft.h"
#include "craft_list.h"
#include "creature.h"
#include "furnace.h"
#include "hotbar.h"
#include "item.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* Row 6-07: tools upgraded twice at a crafting table (tool.h). Each
 * level's ids, speed, uses, hits and fuel; the recipes; a tool dragged
 * into the grid whole and used up whole; the recipe list making one; the
 * level pips over its slot. */

#define P HOTBAR_PITCH
#define NO BLOCK_AIR
#define PL BLOCK_PLANKS
#define CO BLOCK_COBBLESTONE
#define CH ITEM_CHARCOAL

static const int k_base[ITEM_TOOL_BASES] = {
    ITEM_WOOD_PICKAXE, ITEM_WOOD_AXE,     ITEM_WOOD_SHOVEL, ITEM_STONE_PICKAXE,
    ITEM_STONE_AXE,    ITEM_STONE_SHOVEL, ITEM_WOOD_HOE,    ITEM_STONE_HOE,
};

static int stone(int k)
{
    return (k >= 3 && k <= 5) || k == 7;
}

static void test_levels(void)
{
    int k, l, id;

    CHECK_EQ_INT(ITEM_END < ITEM_ID_BAD, 1); /* a slot's 16-bit id (overnight 11-30: ids) */
    CHECK_EQ_INT(ITEM_TOOL_UP1 > ITEM_MINECART, 1); /* after every older id: saves keep theirs */
    CHECK_EQ_INT(TOOL_UP_USES(TOOL_WOOD_USES, 1), 85);
    CHECK_EQ_INT(TOOL_UP_USES(TOOL_WOOD_USES, 2), 112);
    CHECK_EQ_INT(TOOL_UP_USES(TOOL_STONE_USES, 1), 189);
    CHECK_EQ_INT(TOOL_UP_USES(TOOL_STONE_USES, 2), 248);
    for (k = 0; k < ITEM_TOOL_BASES; k++) {
        int b = k_base[k], ids[3];

        ids[0] = b;
        ids[1] = ITEM_TOOL_UP1 + k;
        ids[2] = ITEM_TOOL_UP2 + k;
        for (l = 0; l <= TOOL_LEVEL_MAX; l++) {
            int base_speed = stone(k) ? TOOL_STONE_SPEED : TOOL_WOOD_SPEED;
            int base_uses = stone(k) ? TOOL_STONE_USES : TOOL_WOOD_USES;

            id = ids[l];
            CHECK_EQ_INT(tool_is(id), 1);
            CHECK_EQ_INT(item_is(id), 1);
            CHECK_EQ_INT(tool_level(id), l);
            CHECK_EQ_INT(tool_base(id), b);
            CHECK_EQ_INT(tool_kind(id), tool_kind(b));
            CHECK_EQ_INT(tool_upgrade(id), l < TOOL_LEVEL_MAX ? ids[l + 1] : 0);
            CHECK_EQ_INT(tool_speed(id), base_speed + base_speed * l / 2);
            CHECK_EQ_INT(tool_uses(id), TOOL_UP_USES(base_uses, l));
            CHECK_EQ_INT(item_count_max(id), tool_uses(id));
            CHECK_EQ_INT(tool_uses(id) < 256, 1);
            CHECK_EQ_INT(item_tile(id), item_tile(b)); /* looks like its plain one */
            CHECK_EQ_INT(creature_damage(id),
                         (stone(k) ? CREATURE_STONE_DAMAGE : CREATURE_WOOD_DAMAGE) + l);
            CHECK_EQ_INT(tool_wooden(id), !stone(k));
            CHECK_EQ_INT(furnace_fuel_ms(id), stone(k) ? 0 : 10000); /* the wood hoe too */
        }
    }
    /* Not tools: nothing to upgrade, level 0, their own base. */
    CHECK_EQ_INT(tool_upgrade(BLOCK_STONE), 0);
    CHECK_EQ_INT(tool_upgrade(ITEM_APPLE), 0);
    CHECK_EQ_INT(tool_level(ITEM_MINECART), 0);
    CHECK_EQ_INT(tool_base(ITEM_BOAT), ITEM_BOAT);
    CHECK_EQ_INT(tool_is(ITEM_END), 0);
    CHECK_EQ_INT(tool_is(ITEM_TOOL_UP1 - 1), 0);
    CHECK_EQ_INT(tool_wooden(BLOCK_PLANKS), 0);
    CHECK_EQ_INT(creature_damage(BLOCK_AIR), CREATURE_HAND_DAMAGE);
}

/* The grid, row by row, made from up to nine ids. */
static const Recipe *match(int a, int b, int c, int d, int e, int f, int g, int h, int i)
{
    int grid[CRAFT_CELLS] = { a, b, c, d, e, f, g, h, i };

    return recipe_match(grid);
}

static void test_recipes(void)
{
    const Recipe *r;
    int k;

    for (k = 0; k < ITEM_TOOL_BASES; k++) {
        int m = stone(k) ? CO : PL, other = stone(k) ? PL : CO, b = k_base[k];
        int u = stone(k) ? TOOL_STONE_USES : TOOL_WOOD_USES;

        r = match(NO, m, NO, m, b, m, NO, m, NO);
        CHECK_EQ_INT(r != NULL && r->out == ITEM_TOOL_UP1 + k && r->n == TOOL_UP_USES(u, 1), 1);
        r = match(CH, m, CH, m, ITEM_TOOL_UP1 + k, m, CH, m, CH);
        CHECK_EQ_INT(r != NULL && r->out == ITEM_TOOL_UP2 + k && r->n == TOOL_UP_USES(u, 2), 1);
        /* The wrong ring, a level skipped, a top tool again: nothing. */
        CHECK_EQ_INT(match(NO, other, NO, other, b, other, NO, other, NO) == NULL, 1);
        CHECK_EQ_INT(match(CH, m, CH, m, b, m, CH, m, CH) == NULL, 1);
        CHECK_EQ_INT(match(NO, m, NO, m, ITEM_TOOL_UP1 + k, m, NO, m, NO) == NULL, 1);
        CHECK_EQ_INT(match(CH, m, CH, m, ITEM_TOOL_UP2 + k, m, CH, m, CH) == NULL, 1);
        CHECK_EQ_INT(match(NO, NO, NO, m, b, m, NO, m, NO) == NULL, 1); /* a plank short */
    }
    /* Every recipe fits the list's pages. */
    CHECK_EQ_INT(recipe_count() - recipe_blk_count() - recipe_shape_count(), 50); /* 9-08: three swords; swd-: two swords, string gone; bkt-: the bucket; blk-: its own last; shp-: the shaped blocks' after; cav- group: coal's torches and the iron pickaxe */ /* row 7-10: the sign; sto-: the rod, the barrel, the enchanting table */
    CHECK_EQ_INT(recipe_count() <= CRAFT_LIST_ALL, 1);
}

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

static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
static int hy(void) { return HOTBAR_Y0 + P / 2; }
static int cx(int i) { return CRAFT_X0 + (i % CRAFT_SIDE) * P + P / 2; }
static int cy(int i) { return CRAFT_Y0 + (i / CRAFT_SIDE) * P + P / 2; }

static void drag(Craft *c, Hotbar *hb, Bag *bag, int k, int i)
{
    CHECK_EQ_INT(craft_press(c, hb, bag, hx(k), hy()), 1);
    craft_move(c, cx(i), cy(i));
    craft_release(c, hb);
}

/* A worn stone pickaxe dragged into a table's grid goes whole; four
 * cobblestone round it make a +1 one, new, the old one used up whole. */
static void test_grid(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;
    int i, found = -1;

    empty(&hb, &bag);
    craft_init(&c);
    craft_open_table(&c, &bag, 0, 64, 0);
    hb.block[0] = ITEM_STONE_PICKAXE;
    hb.count[0] = 40; /* worn */
    hb.block[1] = CO;
    hb.count[1] = 5;
    hb.block[2] = ITEM_WOOD_AXE;
    hb.count[2] = 59;
    drag(&c, &hb, &bag, 0, 4);
    CHECK_EQ_INT(c.cell[4], ITEM_STONE_PICKAXE);
    CHECK_EQ_INT(c.count[4], 40);
    CHECK_EQ_INT(hb.block[0], BLOCK_AIR);
    CHECK_EQ_INT(hb.count[0], 0);
    /* Another tool onto a full cell: refused, left where it was. */
    drag(&c, &hb, &bag, 2, 4);
    CHECK_EQ_INT(c.cell[4], ITEM_STONE_PICKAXE);
    CHECK_EQ_INT(hb.block[2] == ITEM_WOOD_AXE && hb.count[2] == 59, 1);
    drag(&c, &hb, &bag, 1, 1);
    drag(&c, &hb, &bag, 1, 3);
    drag(&c, &hb, &bag, 1, 5);
    drag(&c, &hb, &bag, 1, 7);
    CHECK_EQ_INT(hb.count[1], 1);
    CHECK_EQ_INT(craft_recipe(&c) != NULL && craft_recipe(&c)->out == ITEM_TOOL_UP1 + 3, 1);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    for (i = 0; i < CRAFT_CELLS; i++)
        CHECK_EQ_INT(c.cell[i] == BLOCK_AIR && c.count[i] == 0, 1);
    for (i = 0; i < HOTBAR_SLOTS; i++)
        if (hb.block[i] == ITEM_TOOL_UP1 + 3)
            found = i;
    CHECK_EQ_INT(found >= 0, 1);
    CHECK_EQ_INT(found >= 0 && hb.count[found] == TOOL_UP_USES(TOOL_STONE_USES, 1), 1);
    /* A tool tapped back out of the grid comes back with its wear. */
    drag(&c, &hb, &bag, 2, 0);
    CHECK_EQ_INT(c.cell[0] == ITEM_WOOD_AXE && c.count[0] == 59, 1);
    craft_close(&c, &hb, &bag);
    CHECK_EQ_INT(hb.block[2] == ITEM_WOOD_AXE && hb.count[2] == 59, 1);
}

/* The recipe list makes a +2 from a worn +1, the tool taken whole. */
static void test_list(void)
{
    const Recipe *out[CRAFT_LIST_ALL];
    Hotbar hb;
    Bag bag;
    int n, i, r = -1, found = -1;

    empty(&hb, &bag);
    hb.block[0] = ITEM_TOOL_UP1 + 1; /* a +1 wood axe */
    hb.count[0] = 3;
    hb.block[1] = PL;
    hb.count[1] = 4;
    hb.block[2] = CH;
    hb.count[2] = 4;
    n = craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_ALL);
    for (i = 0; i < n; i++)
        if (out[i]->out == ITEM_TOOL_UP2 + 1)
            r = i;
    CHECK_EQ_INT(r >= 0, 1);
    /* Not from the 2 by 2. */
    n = craft_list(&hb, &bag, 2, out + 0, CRAFT_LIST_ALL);
    for (i = 0; i < n; i++)
        CHECK_EQ_INT(tool_level(out[i]->out), 0);
    n = craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_ALL);
    CHECK_EQ_INT(r >= 0 && craft_list_make(out[r], &hb, &bag), 1);
    for (i = 0; i < HOTBAR_SLOTS; i++) {
        CHECK_EQ_INT(hb.block[i] == ITEM_TOOL_UP1 + 1, 0); /* gone whole, not one use */
        if (hb.block[i] == ITEM_TOOL_UP2 + 1)
            found = i;
    }
    CHECK_EQ_INT(found >= 0 && hb.count[found] == TOOL_UP_USES(TOOL_WOOD_USES, 2), 1);
}

#define BW 320
#define BH 240
static unsigned char s_pic[BW * BH * 3];

static int px(const unsigned char *buf, int x, int y)
{
    int i = (x * BH + (BH - 1 - y)) * 3;

    return buf[i + 2] << 16 | buf[i + 1] << 8 | buf[i];
}

/* Pips: none on a plain tool, one cyan on +1, two gold on +2, new or worn. */
static void test_pips(void)
{
    int x0 = HOTBAR_X0 + 3 * P, y0 = HOTBAR_Y0;

    memset(s_pic, 0x55, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_WOOD_AXE, TOOL_WOOD_USES);
    CHECK_EQ_INT(px(s_pic, x0 + 5, y0 + 5), 0x555555);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_TOOL_UP1 + 1, TOOL_UP_USES(TOOL_WOOD_USES, 1));
    CHECK_EQ_INT(px(s_pic, x0 + 5, y0 + 5), 0x28DCFF);
    CHECK_EQ_INT(px(s_pic, x0 + 3, y0 + 3), 0);
    CHECK_EQ_INT(px(s_pic, x0 + 10, y0 + 5), 0x555555); /* one pip only */
    memset(s_pic, 0x55, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_TOOL_UP2 + 1, 10); /* worn too */
    CHECK_EQ_INT(px(s_pic, x0 + 5, y0 + 5), 0xFFC800);
    CHECK_EQ_INT(px(s_pic, x0 + 10, y0 + 5), 0xFFC800);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + 0, y0 + 27) != 0x555555, 1); /* and its wear bar */
}

void test_upgrade(void)
{
    test_levels();
    test_recipes();
    test_grid();
    test_list();
    test_pips();
}
