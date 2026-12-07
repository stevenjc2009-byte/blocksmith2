#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "item_more.h"
#include "picker.h"
#include "recipe.h"
#include "save.h"
#include "test.h"
#include "test_item_more.h"

/* The v0.4.0 item picks (item_more.h), one group per pick. Every new id is
 * appended after the old last one, so no saved id moves. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static int s_built;

static uint32_t texel(int tile, int x, int y)
{
    if (!s_built) {
        blocktex_build(s_atlas);
        s_built = 1;
    }
    return s_atlas[((tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                   (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x];
}

int im_tile_solid(int tile)
{
    int x, y, clear = 0, solid = 0, odd = 0, magenta = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t p = texel(tile, x, y);

            clear += (p & 0xFF) == 0;
            solid += (p & 0xFF) == 0xFF;
            odd += (p & 0xFF) != 0 && (p & 0xFF) != 0xFF;
            magenta += p == 0xFF00FFFFu;
        }
    CHECK_EQ_INT(odd, 0);     /* cut out, as the other items */
    CHECK_EQ_INT(magenta, 0); /* drawn, not the missing tile's check */
    CHECK_EQ_INT(clear > 0, 1);
    return solid;
}

void im_texel(int tile, int x, int y, int rgb[3])
{
    uint32_t p = texel(tile, x, y);

    rgb[0] = (int)(p >> 24);
    rgb[1] = (int)((p >> 16) & 0xFF);
    rgb[2] = (int)((p >> 8) & 0xFF);
}

int im_makes(const int g[9], int *n)
{
    const Recipe *r = recipe_match(g);

    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

void im_grid(int g[9], int fill, int mid, int in)
{
    int i;

    for (i = 0; i < 9; i++)
        g[i] = i == mid ? in : fill;
}

/* How many times the picker lists id. */
int im_listed(int id)
{
    int i, n = 0;

    for (i = 0; i < picker_count(); i++)
        n += picker_block(i) == id;
    return n;
}

/* ITM-23: the gold nugget, the iron nugget's twin. */
static void gold_nugget(void)
{
    int g[9], n, rgb[3], x, y, gold = 0;

    CHECK_EQ_INT(ITEM_MELON_SLICE, 620); /* the old last id never moves... */
    CHECK_EQ_INT(ITEM_GOLD_NUGGET, 621); /* ...and the first new one follows it */
    CHECK_EQ_INT(item_is(ITEM_GOLD_NUGGET) && item_slot_ok(ITEM_GOLD_NUGGET), 1);
    CHECK_EQ_INT(item_more_is(ITEM_GOLD_NUGGET) && !item_more_is(ITEM_MELON_SLICE), 1);
    CHECK_EQ_INT(item_tile(ITEM_GOLD_NUGGET), TILE_GOLD_NUGGET);
    CHECK_EQ_INT(item_tile(ITEM_GOLD_NUGGET) != item_tile(ITEM_IRON_NUGGET), 1);
    CHECK_EQ_INT(im_tile_solid(TILE_GOLD_NUGGET) > 20, 1);
    for (y = 0; y < BLOCKTEX_TILE; y++) /* yellow, not the iron nugget's grey: red and green high, blue low */
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(TILE_GOLD_NUGGET, x, y, rgb);
            gold += rgb[0] > 200 && rgb[1] > 150 && rgb[2] < 100;
        }
    CHECK_EQ_INT(gold > 10, 1);
    CHECK_EQ_INT(item_count_max(ITEM_GOLD_NUGGET), STACK_MAX);
    CHECK_EQ_INT(im_listed(ITEM_GOLD_NUGGET), 1);
    im_grid(g, BLOCK_AIR, 4, ITEM_GOLD_INGOT); /* an ingot makes nine */
    CHECK_EQ_INT(im_makes(g, &n), ITEM_GOLD_NUGGET);
    CHECK_EQ_INT(n, 9);
    im_grid(g, ITEM_GOLD_NUGGET, -1, 0); /* nine make an ingot */
    CHECK_EQ_INT(im_makes(g, &n), ITEM_GOLD_INGOT);
    CHECK_EQ_INT(n, 1);
    im_grid(g, ITEM_GOLD_NUGGET, 4, ITEM_IRON_NUGGET); /* not with an iron one among them */
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    im_grid(g, BLOCK_AIR, 4, ITEM_IRON_INGOT); /* the iron ingot still makes iron nuggets */
    CHECK_EQ_INT(im_makes(g, &n), ITEM_IRON_NUGGET);
}

/* A save with the old last item and a new one in it loads, both kept: the
 * new ids live in the same 16-bit slots as every other. */
static void saves(void)
{
    SaveInfo in, out;
    uint8_t buf[SAVE_INFO_SIZE];
    int k;

    memset(&in, 0, sizeof in);
    in.y = 70.0f;
    in.health = in.food = 20;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        in.hotbar[k] = BLOCK_AIR;
    for (k = 0; k < BAG_SLOTS; k++)
        in.bag[k] = BLOCK_AIR;
    in.hotbar[0] = ITEM_MELON_SLICE; /* the last item before the picks */
    in.hotbar_count[0] = 5;
    in.hotbar[1] = ITEM_WATER_BOTTLE; /* the last id so far (ITM-20): a 16-bit slot, a count byte */
    in.hotbar_count[1] = 1;
    in.hotbar[2] = ITEM_DIAMOND_HOE;
    in.hotbar_count[2] = 223;
    in.bag[3] = ITEM_GOLD_NUGGET;
    in.bag_count[3] = 64;
    weather_init(&in.weather, 1u);
    in.rules.mode = GAMEMODE_SURVIVAL;
    in.rules.death = DEATH_NORMAL;
    save_info_pack(&in, buf);
    CHECK_EQ_INT(save_info_unpack(buf, sizeof buf, &out), 1);
    CHECK_EQ_INT(out.hotbar[0], ITEM_MELON_SLICE);
    CHECK_EQ_INT(out.hotbar_count[0], 5);
    CHECK_EQ_INT(out.hotbar[1], ITEM_WATER_BOTTLE);
    CHECK_EQ_INT(out.hotbar_count[1], 1);
    CHECK_EQ_INT(out.hotbar[2], ITEM_DIAMOND_HOE);
    CHECK_EQ_INT(out.hotbar_count[2], 223);
    CHECK_EQ_INT(out.bag[3], ITEM_GOLD_NUGGET);
    CHECK_EQ_INT(out.bag_count[3], 64);
}

void test_item_more(void)
{
    saves();
    test_item_more2();
    test_item_more3();
    test_item_more4();
    test_item_more5();
    test_item_more6();
    test_item_more7();
    test_item_more8();
    gold_nugget();
}
