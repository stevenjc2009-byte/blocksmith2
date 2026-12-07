#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "craft.h"
#include "craft_list.h"
#include "hotbar.h"
#include "item.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* Row 5-08: making the tools (recipe.c, either way round), never putting
 * one in the grid, their icons (blocktex_items.c) and the wear bar a used
 * one shows in its slot (hotbar.c). */

#define P HOTBAR_PITCH

/* The recipe that makes out, or NULL. */
static const Recipe *find(int out)
{
    int i;

    for (i = 0; i < recipe_count(); i++)
        if (recipe_at(i)->out == out)
            return recipe_at(i);
    return NULL;
}

/* What a grid drawn in 9 letters makes, row by row from the top: P planks,
 * C cobblestone, s stone, S a stick, . empty. BLOCK_AIR for nothing. */
static int made(const char *g)
{
    int grid[CRAFT_CELLS], i;
    const Recipe *r;

    for (i = 0; i < CRAFT_CELLS; i++)
        grid[i] = g[i] == 'P' ? BLOCK_PLANKS : g[i] == 'C' ? BLOCK_COBBLESTONE :
                  g[i] == 's' ? BLOCK_STONE : g[i] == 'S' ? ITEM_STICK : BLOCK_AIR;
    r = recipe_match(grid);
    return r ? r->out : BLOCK_AIR;
}

static void test_recipes(void)
{
    int id, i, k;

    for (id = ITEM_WOOD_PICKAXE; id <= ITEM_STONE_SHOVEL; id++) {
        CHECK_EQ_INT(find(id) != NULL, 1);
        if (find(id))
            CHECK_EQ_INT(find(id)->n, tool_uses(id)); /* made new */
    }
    /* No recipe takes a tool but an upgrade (row 6-07). */
    for (i = 0; i < recipe_count(); i++)
        for (k = 0; k < CRAFT_CELLS; k++)
            CHECK_EQ_INT(tool_is(recipe_at(i)->cell[k]) && tool_level(recipe_at(i)->out) == 0, 0);
    CHECK_EQ_INT(made("PPP.S..S."), ITEM_WOOD_PICKAXE);
    CHECK_EQ_INT(made("CCC.S..S."), ITEM_STONE_PICKAXE);
    CHECK_EQ_INT(made("sss.S..S."), BLOCK_AIR); /* cobblestone, not stone */
    CHECK_EQ_INT(made("PCP.S..S."), BLOCK_AIR); /* one stuff for a head */
    CHECK_EQ_INT(made("PPP.S...."), BLOCK_AIR);
    CHECK_EQ_INT(made("PPPS.S.S."), BLOCK_AIR);
    /* The axe either way round, anywhere it fits. */
    CHECK_EQ_INT(made("PP.PS..S."), ITEM_WOOD_AXE);
    CHECK_EQ_INT(made(".PP.PS..S"), ITEM_WOOD_AXE);
    CHECK_EQ_INT(made("PP.SP.S.."), ITEM_WOOD_AXE);
    CHECK_EQ_INT(made(".PP.SP.S."), ITEM_WOOD_AXE);
    CHECK_EQ_INT(made("CC.CS..S."), ITEM_STONE_AXE);
    CHECK_EQ_INT(made(".CC.SC.S."), ITEM_STONE_AXE);
    CHECK_EQ_INT(made("PP.P...S."), BLOCK_AIR);
    /* The shovel in any column. */
    CHECK_EQ_INT(made("P..S..S.."), ITEM_WOOD_SHOVEL);
    CHECK_EQ_INT(made(".P..S..S."), ITEM_WOOD_SHOVEL);
    CHECK_EQ_INT(made("..C..S..S"), ITEM_STONE_SHOVEL);
    CHECK_EQ_INT(made("..C..S..."), BLOCK_AIR);
    /* The earlier recipes still made as before. */
    CHECK_EQ_INT(made("P..P....."), ITEM_STICK);
    CHECK_EQ_INT(made("....P...."), BLOCK_AIR);
}

/* Every slot empty, or (fill) a full stack of stone. */
static void slots(Hotbar *hb, Bag *bag, int fill)
{
    int s;

    hotbar_init(hb);
    bag_init(bag);
    for (s = 0; s < HOTBAR_SLOTS; s++) {
        hb->block[s] = fill ? BLOCK_STONE : BLOCK_AIR;
        hb->count[s] = fill ? STACK_MAX : 0;
    }
    for (s = 0; s < BAG_SLOTS; s++) {
        bag->block[s] = fill ? BLOCK_STONE : BLOCK_AIR;
        bag->count[s] = fill ? STACK_MAX : 0;
    }
}

/* A wooden pickaxe laid in the grid, one of each. */
static void lay_pickaxe(Craft *c)
{
    static const int at[5] = { 0, 1, 2, 4, 7 };
    int k;

    craft_init(c);
    c->open = true;
    c->table = true; /* row 5-09: a 3 by 3 recipe needs a crafting table */
    for (k = 0; k < 5; k++) {
        c->cell[at[k]] = k < 3 ? BLOCK_PLANKS : ITEM_STICK;
        c->count[at[k]] = 1;
    }
}

static void test_make(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;
    int k;

    /* From the grid: a new one in the first empty slot, the grid used up. */
    slots(&hb, &bag, 0);
    lay_pickaxe(&c);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(hb.block[0] == ITEM_WOOD_PICKAXE && hb.count[0] == TOOL_WOOD_USES, 1);
    for (k = 0; k < CRAFT_CELLS; k++)
        CHECK_EQ_INT(c.cell[k] == BLOCK_AIR && c.count[k] == 0, 1);
    /* No empty slot: not made, the grid as it was. */
    slots(&hb, &bag, 1);
    lay_pickaxe(&c);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 0);
    CHECK_EQ_INT(c.cell[0] == BLOCK_PLANKS && c.count[7] == 1, 1);
    /* From the list: made where the planks and sticks used up a slot... */
    slots(&hb, &bag, 1);
    hb.block[0] = BLOCK_PLANKS;
    hb.count[0] = 3;
    hb.block[1] = ITEM_STICK;
    hb.count[1] = 2;
    CHECK_EQ_INT(craft_list_make(find(ITEM_WOOD_PICKAXE), &hb, &bag), 1);
    CHECK_EQ_INT(hb.block[0] == ITEM_WOOD_PICKAXE && hb.count[0] == TOOL_WOOD_USES, 1);
    CHECK_EQ_INT(hb.block[1] == BLOCK_AIR && hb.count[1] == 0, 1);
    /* ...but not when none empties. */
    hb.block[0] = BLOCK_PLANKS;
    hb.count[0] = 4;
    hb.block[1] = ITEM_STICK;
    hb.count[1] = 3;
    CHECK_EQ_INT(craft_list_make(find(ITEM_WOOD_PICKAXE), &hb, &bag), 0);
    CHECK_EQ_INT(hb.count[0] == 4 && hb.count[1] == 3, 1);
}

static void test_no_tool_in_grid(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;
    int k;

    slots(&hb, &bag, 0);
    craft_init(&c);
    c.open = true;
    hb.block[2] = ITEM_STONE_AXE;
    hb.count[2] = 100;
    hb.block[3] = ITEM_STICK;
    hb.count[3] = 5;
    for (k = 2; k <= 3; k++) { /* a drag from slot k to the grid's middle */
        CHECK_EQ_INT(craft_press(&c, &hb, &bag, HOTBAR_X0 + k * P + P / 2, HOTBAR_Y0 + P / 2), 1);
        craft_move(&c, CRAFT_X0 + P + P / 2, CRAFT_Y0 + P + P / 2);
        craft_release(&c, &hb);
    }
    /* Row 6-07: the axe goes in whole, its wear kept; the stick, onto it,
     * does not. */
    CHECK_EQ_INT(hb.block[2] == BLOCK_AIR && hb.count[2] == 0, 1);
    CHECK_EQ_INT(c.cell[4] == ITEM_STONE_AXE && c.count[4] == 100 && hb.count[3] == 5, 1);
}

static uint32_t s_atlas[BLOCKTEX_TEXELS];

static uint32_t tex(int tile, int x, int y)
{
    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(ty + y) * BLOCKTEX_SIZE + tx + x];
}

static int ch(uint32_t c, int i) { return (int)((c >> (24 - 8 * i)) & 0xFF); } /* 0 r, 1 g, 2 b, 3 a */
static int grey(uint32_t c) { return ch(c, 0) == ch(c, 1) && ch(c, 2) - ch(c, 1) == 3; }
static int brown(uint32_t c) { return ch(c, 0) > ch(c, 1) && ch(c, 1) > ch(c, 2); }

static void test_icons(void)
{
    int kind, x, y;

    blocktex_build(s_atlas);
    CHECK_EQ_INT(item_tile(ITEM_WOOD_PICKAXE), TILE_WOOD_PICKAXE);
    CHECK_EQ_INT(item_tile(ITEM_WOOD_AXE), TILE_WOOD_AXE);
    CHECK_EQ_INT(item_tile(ITEM_WOOD_SHOVEL), TILE_WOOD_SHOVEL);
    CHECK_EQ_INT(item_tile(ITEM_STONE_PICKAXE), TILE_STONE_PICKAXE);
    CHECK_EQ_INT(item_tile(ITEM_STONE_AXE), TILE_STONE_AXE);
    CHECK_EQ_INT(item_tile(ITEM_STONE_SHOVEL), TILE_STONE_SHOVEL);
    CHECK_EQ_INT(TILE_STONE_SHOVEL < BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW, 1); /* in the picture */
    for (kind = 0; kind < 3; kind++) {
        int wood = TILE_WOOD_PICKAXE + kind, stone = TILE_STONE_PICKAXE + kind;
        int solid = 0, head = 0, dark = 0, same_as_next = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t w = tex(wood, x, y), s = tex(stone, x, y);

                /* Cut out round it, one shape in wood and in stone. */
                CHECK_EQ_INT(ch(w, 3) == 0 || ch(w, 3) == 0xFF, 1);
                CHECK_EQ_INT(ch(w, 3), ch(s, 3));
                solid += ch(w, 3) == 0xFF;
                dark += ch(w, 3) == 0xFF && ch(w, 0) < 60;
                /* The head: grey in stone where the wood one is planks. */
                if (grey(s)) {
                    head++;
                    CHECK_EQ_INT(brown(w) && ch(w, 0) > 150, 1);
                }
                same_as_next += ch(w, 3) == ch(tex(TILE_WOOD_PICKAXE + (kind + 1) % 3, x, y), 3);
            }
        CHECK_EQ_INT(solid >= 40 && solid <= 150, 1);
        CHECK_EQ_INT(head >= 12, 1);
        CHECK_EQ_INT(dark >= 20, 1); /* the outline */
        CHECK_EQ_INT(same_as_next < BLOCKTEX_TILE * BLOCKTEX_TILE, 1); /* the kinds differ */
        /* The handle's bottom-left end, brown in both; the corners clear. */
        CHECK_EQ_INT(brown(tex(wood, 4, 11)) && brown(tex(stone, 4, 11)), 1);
        CHECK_EQ_INT(ch(tex(wood, 0, 0), 3) == 0 && ch(tex(wood, 15, 15), 3) == 0, 1);
    }
    /* The pickaxe's head across the handle's top: grey, at its middle. */
    CHECK_EQ_INT(grey(tex(TILE_STONE_PICKAXE, 11, 4)) && brown(tex(TILE_WOOD_PICKAXE, 11, 4)), 1);
}

#define BW 320
#define BH 240
static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];

/* Pixel (x, y)'s red, green and blue as one number (fb_put_bgr8's layout). */
static int px(const unsigned char *buf, int x, int y)
{
    int i = (x * BH + (BH - 1 - y)) * 3;

    return buf[i + 2] << 16 | buf[i + 1] << 8 | buf[i];
}

static void test_wear_bar(void)
{
    int x0 = HOTBAR_X0 + 2 * P, y0 = HOTBAR_Y0, x;

    hotbar_flash_set(0); /* the flash (MECH-3) is off for the colours below */

    /* New: nothing drawn. */
    memset(s_pic, 0x55, sizeof s_pic);
    memcpy(s_ref, s_pic, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_WOOD_PICKAXE, TOOL_WOOD_USES);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    /* Half used: 13 of 26 lit nearly yellow on black, 4 rows high. */
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_WOOD_PICKAXE, 30);
    for (x = 0; x < HOTBAR_WEAR_W; x++) {
        CHECK_EQ_INT(px(s_pic, x0 + 4 + x, y0 + 27), x < 13 ? 0xFAFF00 : 0);
        CHECK_EQ_INT(px(s_pic, x0 + 4 + x, y0 + 28), x < 13 ? 0xFAFF00 : 0);
        CHECK_EQ_INT(px(s_pic, x0 + 4 + x, y0 + 29), 0);
        CHECK_EQ_INT(px(s_pic, x0 + 4 + x, y0 + 30), 0);
    }
    CHECK_EQ_INT(px(s_pic, x0 + 3, y0 + 27), 0x555555);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + HOTBAR_WEAR_W, y0 + 27), 0x555555);
    CHECK_EQ_INT(px(s_pic, x0 + 4, y0 + 26), 0x555555);
    CHECK_EQ_INT(px(s_pic, x0 + 4, y0 + 31), 0x555555);
    /* One use left: one pixel, red. */
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_STONE_AXE, 1);
    CHECK_EQ_INT(px(s_pic, x0 + 4, y0 + 27), 0xFF0300);
    CHECK_EQ_INT(px(s_pic, x0 + 5, y0 + 27), 0);
    /* Three quarters left: 19 of 26 lit, between yellow and green. */
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_STONE_AXE, 98);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + 17, y0 + 27), 0x80FF00);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + 18, y0 + 27), 0x80FF00);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + 19, y0 + 27), 0);
    /* Rounded, not cut: 34 of 59 is 14.98 of 26, so 15 lit. */
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, ITEM_WOOD_PICKAXE, 34);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + 14, y0 + 27), 0xD8FF00);
    CHECK_EQ_INT(px(s_pic, x0 + 4 + 15, y0 + 27), 0);
    /* Anything else: the count, as before. */
    memset(s_pic, 0x55, sizeof s_pic);
    memcpy(s_ref, s_pic, sizeof s_pic);
    hotbar_stack_draw_bgr8(s_pic, BW, BH, x0, y0, BLOCK_DIRT, 37);
    hotbar_count_draw_bgr8(s_ref, BW, BH, x0, y0, 37);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic), 0);
    CHECK_EQ_INT(px(s_pic, x0 + 4, y0 + 27), 0x555555);
}

void test_tool_craft(void)
{
    test_recipes();
    test_make();
    test_no_tool_in_grid();
    test_icons();
    test_wear_bar();
}
