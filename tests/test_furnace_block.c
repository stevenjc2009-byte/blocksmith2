#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "craft_list.h"
#include "hotbar.h"
#include "item.h"
#include "mine.h"
#include "picker.h"
#include "recipe.h"
#include "test.h"
#include "tool.h"

/* Row 5-09 (third part): the furnace as a block. Four ids, one for each
 * way its mouth can face (turned as the chest is), its top, side and
 * front tiles, dug only with a pickaxe and dropped as the plain furnace,
 * made from a ring of cobblestone; charcoal's icon; the torches charcoal
 * makes. Its fire is test_furnace.c's. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];

static uint32_t texel(int tile, int x, int y)
{
    return s_atlas[((tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                   (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x];
}

static int red(uint32_t c) { return (int)(c >> 24); }
static int green(uint32_t c) { return (int)(c >> 16 & 0xFF); }
static int blue(uint32_t c) { return (int)(c >> 8 & 0xFF); }

/* The one side face of furnace id b showing its mouth, or -1. */
static int mouth_of(int b)
{
    int f, front = -1, fronts = 0;

    for (f = 0; f < FACE_COUNT; f++)
        if (block_face_tile(b, f) == TILE_FURNACE_FRONT) {
            front = f;
            fronts++;
        }
    return fronts == 1 ? front : -1;
}

static void test_block(void)
{
    static const int fronts[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };
    static const float yaws[] = { 0.0f, 0.79f, 1.5708f, 3.1416f, 3.9f, 4.7124f, 6.2f };
    static Chunk full;
    const Chunk *nb[NB_COUNT];
    unsigned k;
    int i, f, x, y, z, base, furnaces = 0;

    for (i = 0; i < 4; i++) {
        int b = BLOCK_FURNACE + i;

        CHECK_EQ_INT(mouth_of(b), fronts[i]);
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_Y), TILE_FURNACE_TOP);
        CHECK_EQ_INT(block_face_tile(b, FACE_NEG_Y), TILE_FURNACE_TOP);
        for (f = 0; f < FACE_COUNT; f++)
            if (f != fronts[i] && f != FACE_POS_Y && f != FACE_NEG_Y)
                CHECK_EQ_INT(block_face_tile(b, f), TILE_FURNACE_SIDE);
        CHECK_EQ_INT(block_solid(b), 1);
        CHECK_NEAR(mine_time(b), 5.25f, 0.001f);
        CHECK_EQ_INT(tool_wants(b), TOOL_PICKAXE);
        CHECK_EQ_INT(tool_needed(b), 1);
        CHECK_EQ_INT(tool_harvests(b, BLOCK_AIR), 0);
        CHECK_EQ_INT(tool_harvests(b, ITEM_WOOD_PICKAXE), 1);
        CHECK_EQ_INT(item_drop_of(b), BLOCK_FURNACE);
    }
    /* Turned as the chest is: its mouth where the chest's front would be. */
    for (k = 0; k < sizeof yaws / sizeof yaws[0]; k++)
        CHECK_EQ_INT(block_turned(BLOCK_FURNACE, yaws[k]) - BLOCK_FURNACE,
                     block_turned(BLOCK_CHEST, yaws[k]) - BLOCK_CHEST);
    /* In full ground it hides as stone does; the picker shows one. */
    chunk_clear(&full);
    for (y = 0; y <= 30; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                chunk_set(&full, x, y, z, BLOCK_STONE);
    for (i = 0; i < NB_COUNT; i++)
        nb[i] = &full;
    base = chunk_mesh_count(&full, nb);
    for (i = 0; i < 4; i++)
        chunk_set(&full, 3 + 2 * i, 15, 7, BLOCK_FURNACE + i);
    CHECK_EQ_INT(chunk_mesh_count(&full, nb), base);
    for (i = 0; i < picker_count(); i++)
        furnaces += block_is_furnace(picker_block(i));
    CHECK_EQ_INT(furnaces, 1);
}

static void test_tiles(void)
{
    static const int tiles[3] = { TILE_FURNACE_TOP, TILE_FURNACE_SIDE, TILE_FURNACE_FRONT };
    int i, j, x, y, bad = 0, dark = 0, out = 0, half = 0, black = 0;
    int frame = 0, body = 0, edge = 0, rim = 0;

    blocktex_build(s_atlas);
    for (i = 0; i < 3; i++) {
        int unlike_cobble = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = texel(tiles[i], x, y);

                bad += (c & 0xFF) != 0xFF; /* a whole cube */
                bad += red(c) == 255 && green(c) == 0 && blue(c) == 255; /* not the magenta check */
                bad += abs(red(c) - blue(c)) > 24; /* grey stone */
                unlike_cobble += c != texel(TILE_COBBLE, x, y);
            }
        CHECK_EQ_INT(unlike_cobble > 40, 1);
        for (j = 0; j < i; j++) {
            int unlike = 0;

            for (y = 0; y < BLOCKTEX_TILE; y++)
                for (x = 0; x < BLOCKTEX_TILE; x++)
                    unlike += texel(tiles[i], x, y) != texel(tiles[j], x, y);
            CHECK_EQ_INT(unlike > 20, 1);
        }
    }
    CHECK_EQ_INT(bad, 0);
    /* The mouth: dark in the front's lower middle, not on a side. */
    for (y = 10; y <= 12; y++)
        for (x = 4; x <= 11; x++)
            dark += red(texel(TILE_FURNACE_FRONT, x, y)) < 60 && red(texel(TILE_FURNACE_SIDE, x, y)) > 80;
    CHECK_EQ_INT(dark, 3 * 8);
    /* A side's frame, all four edges, darker than the stone it holds. */
    for (i = 0; i < BLOCKTEX_TILE; i++) {
        frame += red(texel(TILE_FURNACE_SIDE, i, 0)) < 100 && red(texel(TILE_FURNACE_SIDE, i, 15)) < 100;
        frame += red(texel(TILE_FURNACE_SIDE, 0, i)) < 100 && red(texel(TILE_FURNACE_SIDE, 15, i)) < 100;
        body += i > 0 && i < 15 && red(texel(TILE_FURNACE_SIDE, i, 8)) > 110;
    }
    CHECK_EQ_INT(frame, 2 * BLOCKTEX_TILE);
    CHECK_EQ_INT(body, BLOCKTEX_TILE - 2);
    /* Charcoal: a black lump, cut out round it. */
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t c = texel(TILE_CHARCOAL, x, y);

            out += (c & 0xFF) == 0;
            half += (c & 0xFF) != 0 && (c & 0xFF) != 0xFF;
            black += (c & 0xFF) == 0xFF && red(c) < 90;
        }
    CHECK_EQ_INT(out > 40 && out < 200, 1);
    CHECK_EQ_INT(half, 0);
    CHECK_EQ_INT(texel(TILE_CHARCOAL, 0, 0) & 0xFF, 0);
    CHECK_EQ_INT(texel(TILE_CHARCOAL, 8, 8) & 0xFF, 0xFF);
    CHECK_EQ_INT(black * 10 > (256 - out) * 8, 1); /* most of it near black, a few glints */
    /* Where the lump meets the clear, a near-black outline (14, 12, 12). */
    for (y = 1; y < BLOCKTEX_TILE - 1; y++)
        for (x = 1; x < BLOCKTEX_TILE - 1; x++) {
            uint32_t c = texel(TILE_CHARCOAL, x, y);
            int by = (texel(TILE_CHARCOAL, x - 1, y) & 0xFF) == 0 || (texel(TILE_CHARCOAL, x + 1, y) & 0xFF) == 0 ||
                     (texel(TILE_CHARCOAL, x, y - 1) & 0xFF) == 0 || (texel(TILE_CHARCOAL, x, y + 1) & 0xFF) == 0;

            if ((c & 0xFF) == 0xFF && by) {
                edge++;
                rim += red(c) == 14 && green(c) == 12 && blue(c) == 12;
            }
        }
    CHECK_EQ_INT(edge > 10 && rim == edge, 1);
    CHECK_EQ_INT(item_tile(ITEM_CHARCOAL), TILE_CHARCOAL);
    CHECK_EQ_INT(item_is(ITEM_CHARCOAL), 1);
    CHECK_EQ_INT(item_count_max(ITEM_CHARCOAL), STACK_MAX);
    CHECK_EQ_INT(item_food(ITEM_CHARCOAL), 0);
}

static void test_recipes(void)
{
    int g[CRAFT_CELLS], i, n, listed;
    const Recipe *r, *out[CRAFT_LIST_MAX];
    Hotbar hb;
    Bag bag;

    for (i = 0; i < CRAFT_CELLS; i++)
        g[i] = i == 4 ? BLOCK_AIR : BLOCK_COBBLESTONE; /* a ring of cobblestone */
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_FURNACE && r->n == 1, 1);
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 12) /* row 6-07's upgrades come last */ == r, 1);
    g[4] = BLOCK_COBBLESTONE; /* full */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_FURNACE, 1);
    g[4] = BLOCK_AIR;
    g[0] = BLOCK_STONE; /* stone is not cobblestone */
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_FURNACE, 1);
    /* Charcoal on a stick: four torches, anywhere on the grid. */
    for (i = 0; i < CRAFT_CELLS; i++)
        g[i] = BLOCK_AIR;
    g[2] = ITEM_CHARCOAL;
    g[5] = ITEM_STICK;
    r = recipe_match(g);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_TORCH && r->n == 4, 1);
    CHECK_EQ_INT(recipe_at(recipe_count() - recipe_blk_count() - recipe_shape_count() - 16 - 3 /* 9-08: the new swords */ - 2 - 1 /* bkt-: the bucket */ - 11) == r, 1); /* row 5-10: the ladder's, the door's and the bed's after it; 6-03's three; 7-10's sign */
    g[2] = ITEM_STICK; /* the wrong way up */
    g[5] = ITEM_CHARCOAL;
    r = recipe_match(g);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_TORCH, 1);
    /* Listed on the 2 by 2 for torches, only the 3 by 3 for the furnace. */
    hotbar_init(&hb);
    for (i = 0; i < HOTBAR_SLOTS; i++) {
        hb.block[i] = BLOCK_AIR;
        hb.count[i] = 0;
    }
    bag_init(&bag);
    hb.block[0] = ITEM_CHARCOAL;
    hb.count[0] = 1;
    hb.block[1] = ITEM_STICK;
    hb.count[1] = 1;
    hb.block[2] = BLOCK_COBBLESTONE;
    hb.count[2] = 8;
    n = craft_list(&hb, &bag, 2, out, CRAFT_LIST_MAX);
    for (i = 0, listed = 0; i < n; i++)
        listed += (out[i]->out == BLOCK_TORCH) + 10 * (out[i]->out == BLOCK_FURNACE);
    CHECK_EQ_INT(listed, 1);
    n = craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_MAX);
    for (i = 0, listed = 0; i < n; i++)
        listed += (out[i]->out == BLOCK_TORCH) + 10 * (out[i]->out == BLOCK_FURNACE);
    CHECK_EQ_INT(listed, 11);
}

void test_furnace_block(void)
{
    test_block();
    test_tiles();
    test_recipes();
}
