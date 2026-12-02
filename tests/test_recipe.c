#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blk.h"
#include "blocktex.h"
#include "item.h"
#include "recipe.h"
#include "test.h"

/* Row 5-06: what a 3 by 3 grid makes (recipe.c), and the stick's icon. */

static void grid_clear(int g[CRAFT_CELLS])
{
    int i;

    for (i = 0; i < CRAFT_CELLS; i++)
        g[i] = BLOCK_AIR;
}

/* What the grid makes as (out, n), or (-1, 0) for nothing. */
static void made(const int g[CRAFT_CELLS], int *out, int *n)
{
    const Recipe *r = recipe_match(g);

    *out = r ? r->out : -1;
    *n = r ? r->n : 0;
}

static void check_made(const int g[CRAFT_CELLS], int out, int n)
{
    int o, k;

    made(g, &o, &k);
    CHECK_EQ_INT(o, out);
    CHECK_EQ_INT(k, n);
}

static const int k_logs[] = { BLOCK_LOG, BLOCK_BIRCH_LOG, BLOCK_SPRUCE_LOG,
                              BLOCK_DARK_OAK_LOG, BLOCK_JUNGLE_LOG, BLOCK_ACACIA_LOG };

static void test_planks(void)
{
    int g[CRAFT_CELLS], i, l;

    /* Any of the six logs in any one slot: four of its own planks (blk-). */
    for (l = 0; l < 6; l++)
        for (i = 0; i < CRAFT_CELLS; i++) {
            grid_clear(g);
            g[i] = k_logs[l];
            check_made(g, blk_planks_of(k_logs[l]), 4);
        }
    /* Not planks or a leaf block (stone is a button, circ-); not two logs. */
    grid_clear(g);
    g[4] = BLOCK_PLANKS;
    check_made(g, -1, 0);
    g[4] = BLOCK_STONE;
    check_made(g, BLOCK_BUTTON, 1);
    g[4] = BLOCK_OAK_LEAVES;
    check_made(g, -1, 0);
    g[4] = BLOCK_LOG;
    g[5] = BLOCK_LOG;
    check_made(g, -1, 0);
    g[5] = BLOCK_BIRCH_LOG;
    check_made(g, -1, 0);
}

static void test_sticks(void)
{
    int g[CRAFT_CELLS], x, y;

    /* Two planks one over the other, anywhere: four sticks. */
    for (y = 0; y < 2; y++)
        for (x = 0; x < 3; x++) {
            grid_clear(g);
            g[y * 3 + x] = BLOCK_PLANKS;
            g[(y + 1) * 3 + x] = BLOCK_PLANKS;
            check_made(g, ITEM_STICK, 4);
        }
    /* Side by side, apart, or with anything more: nothing. */
    grid_clear(g);
    g[0] = BLOCK_PLANKS;
    g[1] = BLOCK_PLANKS;
    check_made(g, -1, 0);
    grid_clear(g);
    g[0] = BLOCK_PLANKS;
    g[6] = BLOCK_PLANKS;
    check_made(g, -1, 0);
    grid_clear(g);
    g[1] = BLOCK_PLANKS;
    g[4] = BLOCK_PLANKS;
    g[7] = BLOCK_PLANKS;
    check_made(g, -1, 0);
    g[7] = ITEM_APPLE;
    check_made(g, -1, 0);
    /* A plank over a log is not two planks. */
    grid_clear(g);
    g[1] = BLOCK_PLANKS;
    g[4] = BLOCK_LOG;
    check_made(g, -1, 0);
}

static void test_sandstone(void)
{
    int g[CRAFT_CELLS], x, y;

    /* Four sand in a square, in each of the four places it fits. */
    for (y = 0; y < 2; y++)
        for (x = 0; x < 2; x++) {
            grid_clear(g);
            g[y * 3 + x] = BLOCK_SAND;
            g[y * 3 + x + 1] = BLOCK_SAND;
            g[(y + 1) * 3 + x] = BLOCK_SAND;
            g[(y + 1) * 3 + x + 1] = BLOCK_SAND;
            check_made(g, BLOCK_SANDSTONE, 1);
        }
    /* Three, red sand, or a fifth anywhere: nothing. */
    grid_clear(g);
    g[0] = BLOCK_SAND;
    g[1] = BLOCK_SAND;
    g[3] = BLOCK_SAND;
    check_made(g, -1, 0);
    g[4] = BLOCK_RED_SAND;
    check_made(g, -1, 0);
    g[4] = BLOCK_SAND;
    g[8] = BLOCK_SAND;
    check_made(g, -1, 0);
}

/* The table itself: each recipe's shape fits the grid, makes something a
 * slot can hold, at most a full stack (or a new tool's uses: row 5-08),
 * and no two shapes are the same. */
static void test_table(void)
{
    int i, j, k, g[CRAFT_CELLS];

    CHECK_EQ_INT(recipe_count() - recipe_blk_count() - recipe_shape_count(), 50); /* 9-08: the iron, gold and diamond swords; swd-: the wood and stone swords where string's was; bkt-: the bucket; blk-: its own last; shp-: the shaped blocks' after; cav- group: coal's torches and the iron pickaxe */ /* sto-: the rod, the barrel and the enchanting table; row 7-10: the sign; row 6-07: 16 upgrades; row 6-06: the rail, the minecart and the boat; row 6-03: 2 hoes and bread; 3, 6 tools from row 5-08, the crafting table, the chest, the furnace and charcoal's torches (5-09), the ladder, the door and the bed (5-10) */
    CHECK_EQ_INT(recipe_at(-1) == 0, 1);
    CHECK_EQ_INT(recipe_at(recipe_count()) == 0, 1);
    grid_clear(g);
    CHECK_EQ_INT(recipe_match(g) == 0, 1); /* an empty grid makes nothing */
    for (i = 0; i < recipe_count(); i++) {
        const Recipe *r = recipe_at(i);

        CHECK_EQ_INT(r->w >= 1 && r->w <= CRAFT_SIDE && r->h >= 1 && r->h <= CRAFT_SIDE, 1);
        CHECK_EQ_INT(item_slot_ok(r->out) && r->out != BLOCK_AIR, 1);
        CHECK_EQ_INT(r->n >= 1 && r->n <= item_count_max(r->out), 1);
        /* Its own shape, top-left, makes it. */
        grid_clear(g);
        for (k = 0; k < r->w * r->h; k++)
            g[(k / r->w) * CRAFT_SIDE + k % r->w] = r->cell[k] == RECIPE_ANY_LOG      ? BLOCK_LOG
                                                    : r->cell[k] == RECIPE_ANY_FLOWER ? BLOCK_POPPY
                                                    : r->cell[k] == RECIPE_ANY_PLANKS ? BLOCK_PLANKS /* blk- */
                                                                                      : r->cell[k];
        CHECK_EQ_INT(recipe_match(g) == r, 1);
        for (j = 0; j < i; j++) /* row 5-09: the whole shape (the chest and the pickaxe share a corner) */
            CHECK_EQ_INT(recipe_at(j)->w == r->w && recipe_at(j)->h == r->h &&
                             memcmp(recipe_at(j)->cell, r->cell, sizeof r->cell) == 0, 0);
    }
}

/* The stick's icon: brown along the bottom-left to top-right diagonal,
 * see-through in the other two corners, lit on its upper side. */
static void test_stick_icon(void)
{
    static uint32_t atlas[BLOCKTEX_TEXELS];
    int tx = (TILE_STICK % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    int ty = (TILE_STICK / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
    uint32_t mid, lit, shade;

#define AT(x, y) atlas[(ty + (y)) * BLOCKTEX_SIZE + tx + (x)]
    blocktex_build(atlas);
    CHECK_EQ_INT(item_tile(ITEM_STICK), TILE_STICK);
    CHECK_EQ_INT(TILE_STICK < BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW, 1); /* in the picture */
    CHECK_EQ_INT((int)(AT(0, 0) & 0xFF), 0);   /* top-left: clear */
    CHECK_EQ_INT((int)(AT(15, 15) & 0xFF), 0); /* bottom-right: clear */
    CHECK_EQ_INT((int)(AT(1, 14) & 0xFF), 0);  /* past the bottom-left end */
    mid = AT(7, 8);
    lit = AT(7, 7);
    shade = AT(8, 8);
    CHECK_EQ_INT((int)(mid & 0xFF), 0xFF);
    CHECK_EQ_INT((int)(AT(3, 12) & 0xFF), 0xFF); /* both ends drawn */
    CHECK_EQ_INT((int)(AT(12, 3) & 0xFF), 0xFF);
    /* Brown: more red than green, more green than blue. */
    CHECK_EQ_INT((mid >> 24) > ((mid >> 16) & 0xFF) && ((mid >> 16) & 0xFF) > ((mid >> 8) & 0xFF), 1);
    CHECK_EQ_INT((lit >> 24) > (mid >> 24) && (mid >> 24) > (shade >> 24), 1);
#undef AT
}

/* fxi-: the enchanting table as in Minecraft (itm-: its book now, not
 * planks): a book over diamond, obsidian, diamond, over three obsidian.
 * Charcoal round planks on cobblestone (before diamonds and obsidian) no
 * longer. */
static void test_enchant_table(void)
{
    static const int k_shape[CRAFT_CELLS] = {
        BLOCK_AIR,      ITEM_BOOK,       BLOCK_AIR,
        ITEM_DIAMOND,   BLOCK_OBSIDIAN,  ITEM_DIAMOND,
        BLOCK_OBSIDIAN, BLOCK_OBSIDIAN,  BLOCK_OBSIDIAN,
    };
    static const int k_old[CRAFT_CELLS] = {
        BLOCK_AIR,         ITEM_CHARCOAL,     BLOCK_AIR,
        ITEM_CHARCOAL,     BLOCK_PLANKS,      ITEM_CHARCOAL,
        BLOCK_COBBLESTONE, BLOCK_COBBLESTONE, BLOCK_COBBLESTONE,
    };
    int g[CRAFT_CELLS];

    memcpy(g, k_shape, sizeof g);
    check_made(g, BLOCK_ENCHANT_TABLE, 1);
    g[1] = BLOCK_PLANKS; /* itm-: planks no more */
    check_made(g, -1, 0);
    g[1] = ITEM_BOOK;
    g[3] = BLOCK_OBSIDIAN; /* one diamond short */
    check_made(g, -1, 0);
    memcpy(g, k_old, sizeof g);
    check_made(g, -1, 0);
}

void test_recipe(void)
{
    test_planks();
    test_sticks();
    test_sandstone();
    test_table();
    test_stick_icon();
    test_enchant_table();
}
