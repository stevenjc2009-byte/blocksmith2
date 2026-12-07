#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "item.h"
#include "recipe.h"
#include "test.h"
#include "test_v040.h"

/* PLAY-2: the bow's and the arrows' items, their pictures and their
 * recipes (CODE-1: apart from test_bow.c for its length). */

static void bow_t_items(void)
{
    int i, t;

    CHECK_EQ_INT(ITEM_BOW > ITEM_ARMOR_END - 1 && ITEM_ARROW == ITEM_BOW + 1 &&
                 ITEM_FLINT == ITEM_ARROW + 1 && ITEM_END > ITEM_FLINT, 1); /* PLAY-3: flint and steel after it */
    for (i = ITEM_BOW; i <= ITEM_FLINT; i++) {
        CHECK_EQ_INT(item_is(i), 1);
        CHECK_EQ_INT(item_tile(i), i == ITEM_FLINT ? TILE_BOW_FIRST + 3 : TILE_BOW_FIRST + (i - ITEM_BOW)); /* tile +2 was the feather: ITM-22's own now */
        CHECK_EQ_INT(item_count_max(i), i == ITEM_BOW ? 1 : STACK_MAX);
    }
    CHECK_EQ_INT(blocktex_bow_rows_ok(), 1);
    for (int y = 2; y <= 13; y++) { /* the bow's string is a straight line: bowed, it read as a hoop */
        CHECK_EQ_INT((blocktex_bow_texel(TILE_BOW_FIRST, 9, y) & 0xFFu) != 0, 1);
        for (int x = 10; x < 16; x++)
            CHECK_EQ_INT(blocktex_bow_texel(TILE_BOW_FIRST, x, y) & 0xFFu, 0u);
    }
    for (t = 0; t < 5; t++) {
        int x, y, solid = 0;

        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                solid += (blocktex_bow_texel(TILE_BOW_FIRST + t, x, y) & 0xFFu) != 0;
        CHECK_EQ_INT(solid >= 12 && solid <= 120, 1);
    }
    CHECK_EQ_INT(TILE_ARROW_FLIGHT, TILE_BOW_FIRST + 4);
    CHECK_EQ_INT(blocktex_bow_texel(TILE_BOW_FIRST - 1, 7, 7), 0u);
    CHECK_EQ_INT(blocktex_bow_texel(TILE_BOW_FIRST + 5, 7, 7), 0u);
}

static void bow_t_recipes(void)
{
    int g[9] = { BLOCK_AIR, ITEM_STICK, ITEM_STRING, ITEM_STICK, BLOCK_AIR, ITEM_STRING, BLOCK_AIR, ITEM_STICK, ITEM_STRING };
    const Recipe *r = recipe_match(g);
    int a[9] = { BLOCK_AIR };

    CHECK_EQ_INT(r != NULL && r->out == ITEM_BOW && r->n == 1, 1);
    g[0] = ITEM_STRING; /* a string over the stick: not the bow's shape */
    g[1] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(g) == NULL || recipe_match(g)->out != ITEM_BOW, 1);
    g[0] = BLOCK_AIR; /* two sticks, three string: short of a stick */
    g[1] = ITEM_STICK;
    g[7] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(g) == NULL || recipe_match(g)->out != ITEM_BOW, 1);
    a[0] = ITEM_FLINT;
    a[3] = ITEM_STICK;
    a[6] = ITEM_FEATHER;
    r = recipe_match(a);
    CHECK_EQ_INT(r != NULL && r->out == ITEM_ARROW && r->n == 4, 1);
    a[6] = BLOCK_AIR; /* no feather: no arrows */
    CHECK_EQ_INT(recipe_match(a) == NULL || recipe_match(a)->out != ITEM_ARROW, 1);
    a[6] = ITEM_FEATHER;
    a[0] = BLOCK_AIR;
    a[1] = ITEM_FLINT; /* a column further along: the same */
    a[4] = ITEM_STICK;
    a[3] = BLOCK_AIR;
    a[7] = ITEM_FEATHER;
    a[6] = BLOCK_AIR;
    CHECK_EQ_INT(recipe_match(a) != NULL && recipe_match(a)->out == ITEM_ARROW, 1);
}

void test_bow_items(void)
{
    bow_t_items();
    bow_t_recipes();
}
