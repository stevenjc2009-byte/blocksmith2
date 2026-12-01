#include <stdint.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "craft.h"
#include "craft_list.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "mine.h"
#include "recipe.h"
#include "settings.h"
#include "test.h"
#include "tool.h"
#include "use.h"

/* Row 5-09 (first part): the crafting table. Its block (a solid cube with
 * its own tiles), how it is dug and what it drops, its recipe, CRAFT's grid
 * cut to 2 by 2 without it, and L on it opening the whole 3 by 3 until the
 * player walks away or it goes. */

#define BW 320
#define BH 240
#define P HOTBAR_PITCH

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static unsigned char s_pic[BW * BH * 3];
static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

static uint32_t texel(int tile, int x, int y)
{
    return s_atlas[((tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                   (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x];
}

static int red(uint32_t c) { return (int)(c >> 24); }
static int green(uint32_t c) { return (int)(c >> 16 & 0xFF); }
static int blue(uint32_t c) { return (int)(c >> 8 & 0xFF); }

/* Grey steel: red, green and blue within 16 of each other, and light. */
static int is_steel(uint32_t c)
{
    return red(c) > 120 && green(c) - red(c) < 16 && blue(c) - red(c) < 16 &&
           red(c) <= green(c) && green(c) <= blue(c);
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

static void test_block(void)
{
    static Chunk full;
    const Chunk *nb[NB_COUNT];
    int i, x, y, z, base;

    CHECK_EQ_INT(BLOCK_CRAFTING_TABLE, 49); /* a saved id: it never moves */
    CHECK_EQ_INT(BLOCK_CRAFTING_TABLE < ITEM_FIRST, 1);
    CHECK_EQ_INT(block_solid(BLOCK_CRAFTING_TABLE), 1);
    CHECK_EQ_INT(block_is_plant(BLOCK_CRAFTING_TABLE), 0);
    CHECK_EQ_INT(block_is_plant(BLOCK_DEAD_BUSH), 1);
    CHECK_EQ_INT(item_slot_ok(BLOCK_CRAFTING_TABLE), 1);
    CHECK_EQ_INT(block_face_tile(BLOCK_CRAFTING_TABLE, FACE_POS_Y), TILE_TABLE_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_CRAFTING_TABLE, FACE_NEG_Y), TILE_PLANKS);
    CHECK_EQ_INT(block_face_tile(BLOCK_CRAFTING_TABLE, FACE_POS_Z), TILE_TABLE_FRONT);
    CHECK_EQ_INT(block_face_tile(BLOCK_CRAFTING_TABLE, FACE_NEG_Z), TILE_TABLE_FRONT);
    CHECK_EQ_INT(block_face_tile(BLOCK_CRAFTING_TABLE, FACE_POS_X), TILE_TABLE_SIDE);
    CHECK_EQ_INT(block_face_tile(BLOCK_CRAFTING_TABLE, FACE_NEG_X), TILE_TABLE_SIDE);
    /* Dug like wood but harder (2.5): an axe is quicker, the hand gets it. */
    CHECK_NEAR(mine_time(BLOCK_CRAFTING_TABLE), 3.75, 1e-6);
    CHECK_EQ_INT(tool_wants(BLOCK_CRAFTING_TABLE), TOOL_AXE);
    CHECK_EQ_INT(tool_needed(BLOCK_CRAFTING_TABLE), 0);
    CHECK_EQ_INT(mine_time_with(BLOCK_CRAFTING_TABLE, ITEM_WOOD_AXE) < 3.75f, 1);
    CHECK_NEAR(mine_time_with(BLOCK_CRAFTING_TABLE, ITEM_WOOD_PICKAXE), 3.75, 1e-6);
    CHECK_EQ_INT(tool_harvests(BLOCK_CRAFTING_TABLE, BLOCK_AIR), 1);
    CHECK_EQ_INT(item_drop_of(BLOCK_CRAFTING_TABLE), BLOCK_CRAFTING_TABLE);
    /* In full ground it hides as stone does: replacing a buried stone adds
     * no face, replacing a top one keeps one top. */
    chunk_clear(&full);
    for (y = 0; y <= 40; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                chunk_set(&full, x, y, z, BLOCK_STONE);
    for (i = 0; i < NB_COUNT; i++)
        nb[i] = &full;
    base = chunk_mesh_count(&full, nb);
    chunk_set(&full, 5, 20, 5, BLOCK_CRAFTING_TABLE);
    CHECK_EQ_INT(chunk_mesh_count(&full, nb), base);
    chunk_set(&full, 6, 40, 6, BLOCK_CRAFTING_TABLE);
    CHECK_EQ_INT(chunk_mesh_count(&full, nb), base);
    CHECK_EQ_INT(chunk_face_visible(&full, nb, 6, 20, 5, FACE_NEG_X), 0); /* the stone beside it */
}

static void test_tiles(void)
{
    static const int tiles[3] = { TILE_TABLE_TOP, TILE_TABLE_SIDE, TILE_TABLE_FRONT };
    int i, j, x, y;

    blocktex_build(s_atlas);
    for (i = 0; i < 3; i++) {
        int bad = 0, unlike_planks = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                uint32_t c = texel(tiles[i], x, y);

                bad += (c & 0xFF) != 0xFF;         /* a whole cube: every texel solid */
                bad += (c >> 8) == 0xFF00FFu >> 0; /* not the missing check's magenta */
                unlike_planks += c != texel(TILE_PLANKS, x, y);
            }
        CHECK_EQ_INT(bad, 0);
        CHECK_EQ_INT(unlike_planks > 40, 1);
        for (j = 0; j < i; j++) {
            int unlike = 0;

            for (y = 0; y < BLOCKTEX_TILE; y++)
                for (x = 0; x < BLOCKTEX_TILE; x++)
                    unlike += texel(tiles[i], x, y) != texel(tiles[j], x, y);
            CHECK_EQ_INT(unlike > 40, 1);
        }
    }
    /* The top: scored lines at 5 and 10 darker than the squares between. */
    for (y = 1; y < 15; y++) {
        CHECK_EQ_INT(red(texel(TILE_TABLE_TOP, 5, y)) + 30 < red(texel(TILE_TABLE_TOP, 2, 2)), 1);
        CHECK_EQ_INT(red(texel(TILE_TABLE_TOP, y, 10)) + 30 < red(texel(TILE_TABLE_TOP, 13, 13)), 1);
    }
    /* The hammer's head on the side, the saw's blade on the front, each
     * only on its own tile. */
    CHECK_EQ_INT(is_steel(texel(TILE_TABLE_SIDE, 5, 5)), 1);
    CHECK_EQ_INT(is_steel(texel(TILE_TABLE_FRONT, 5, 5)), 0);
    CHECK_EQ_INT(is_steel(texel(TILE_TABLE_FRONT, 4, 8)), 1);
    CHECK_EQ_INT(is_steel(texel(TILE_TABLE_SIDE, 4, 8)), 0);
}

static void test_table_recipe(void)
{
    int grid[CRAFT_CELLS] = { 0 };
    const Recipe *r;

    grid[4] = grid[5] = grid[7] = grid[8] = BLOCK_PLANKS; /* anywhere in the grid */
    r = recipe_match(grid);
    CHECK_EQ_INT(r != NULL && r->out == BLOCK_CRAFTING_TABLE && r->n == 1, 1);
    grid[8] = BLOCK_AIR;
    r = recipe_match(grid);
    CHECK_EQ_INT(r == NULL || r->out != BLOCK_CRAFTING_TABLE, 1);
    /* Added after the tools (the chest after it): the recipes before it
     * keep their places. */
    CHECK_EQ_INT(recipe_at(9)->out, BLOCK_CRAFTING_TABLE);
    CHECK_EQ_INT(recipe_at(0)->out, BLOCK_PLANKS);
    CHECK_EQ_INT(recipe_at(8)->out, ITEM_STONE_SHOVEL);
}

/* CRAFT alone: the 2 by 2. */
static void test_two_by_two(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;
    const Recipe *out[CRAFT_LIST_MAX];
    int i;

    craft_init(&c);
    CHECK_EQ_INT(craft_side(&c), 2);
    for (i = 0; i < CRAFT_CELLS; i++)
        CHECK_EQ_INT(craft_cell_used(&c, i), i == 0 || i == 1 || i == 3 || i == 4);
    CHECK_EQ_INT(craft_cell_used(&c, -1) || craft_cell_used(&c, CRAFT_CELLS), 0);
    empty(&hb, &bag);
    hb.block[0] = BLOCK_PLANKS;
    hb.count[0] = 5;
    CHECK_EQ_INT(craft_press(&c, &hb, &bag, CRAFT_TAB_X + 1, CRAFT_TAB_Y + 1), 1);
    CHECK_EQ_INT(c.open && !c.table, 1);
    /* A plank dragged to the third column is refused, to the first taken. */
    craft_press(&c, &hb, &bag, HOTBAR_X0 + 2, HOTBAR_Y0 + 2);
    craft_move(&c, CRAFT_X0 + 2 * P + 4, CRAFT_Y0 + 4);
    craft_release(&c, &hb);
    CHECK_EQ_INT(c.cell[2] == BLOCK_AIR && hb.count[0] == 5, 1);
    craft_press(&c, &hb, &bag, HOTBAR_X0 + 2, HOTBAR_Y0 + 2);
    craft_move(&c, CRAFT_X0 + 4, CRAFT_Y0 + 2 * P + 4); /* the third row */
    craft_release(&c, &hb);
    CHECK_EQ_INT(c.cell[6] == BLOCK_AIR && hb.count[0] == 5, 1);
    for (i = 0; i < 4; i++) { /* four planks in the 2 by 2: a table */
        craft_press(&c, &hb, &bag, HOTBAR_X0 + 2, HOTBAR_Y0 + 2);
        craft_move(&c, CRAFT_X0 + (i % 2) * P + 4, CRAFT_Y0 + (i / 2) * P + 4);
        craft_release(&c, &hb);
    }
    CHECK_EQ_INT(c.cell[0] == BLOCK_PLANKS && c.cell[4] == BLOCK_PLANKS && hb.count[0] == 1, 1);
    CHECK_EQ_INT(craft_recipe(&c) != NULL && craft_recipe(&c)->out == BLOCK_CRAFTING_TABLE, 1);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 1);
    CHECK_EQ_INT(hb.block[1] == BLOCK_CRAFTING_TABLE && hb.count[1] == 1, 1);
    /* A 3 by 3 recipe left in the grid makes nothing without a table, and
     * a slot holding something stays usable to empty it. */
    craft_init(&c);
    c.open = true;
    c.cell[0] = c.cell[1] = c.cell[2] = BLOCK_PLANKS;
    c.cell[4] = c.cell[7] = ITEM_STICK;
    for (i = 0; i < CRAFT_CELLS; i++)
        c.count[i] = c.cell[i] != BLOCK_AIR;
    CHECK_EQ_INT(craft_recipe(&c) == NULL, 1);
    CHECK_EQ_INT(craft_make(&c, &hb, &bag), 0);
    CHECK_EQ_INT(craft_cell_used(&c, 2) && craft_cell_used(&c, 7) && !craft_cell_used(&c, 8), 1);
    c.table = true;
    CHECK_EQ_INT(craft_recipe(&c) != NULL && craft_recipe(&c)->out == ITEM_WOOD_PICKAXE, 1);
    craft_init(&c); /* one wide but three tall: a shovel needs the table too */
    c.open = true;
    c.cell[1] = BLOCK_PLANKS;
    c.cell[4] = c.cell[7] = ITEM_STICK;
    c.count[1] = c.count[4] = c.count[7] = 1;
    CHECK_EQ_INT(craft_recipe(&c) == NULL, 1);
    c.table = true;
    CHECK_EQ_INT(craft_recipe(&c) != NULL && craft_recipe(&c)->out == ITEM_WOOD_SHOVEL, 1);
    /* The list: three planks and two sticks make only sticks in 2 by 2;
     * with a table the pickaxe, axe, shovel and hoe (row 6-03) too. */
    empty(&hb, &bag);
    hb.block[0] = BLOCK_PLANKS;
    hb.count[0] = 3;
    hb.block[1] = ITEM_STICK;
    hb.count[1] = 2;
    CHECK_EQ_INT(craft_list(&hb, &bag, 2, out, CRAFT_LIST_MAX), 1);
    CHECK_EQ_INT(out[0]->out, ITEM_STICK);
    CHECK_EQ_INT(craft_list(&hb, &bag, CRAFT_SIDE, out, CRAFT_LIST_MAX), 5 + 1 + 1); /* shp-: and the oak slab; swd-: and the wood sword */
    craft_init(&c); /* a tap on the list's second place: nothing there in 2 by 2 */
    c.open = true;
    c.list = true;
    craft_list_press(&c, &hb, &bag, CRAFT_X0 + P + 4, CRAFT_Y0 + 4);
    CHECK_EQ_INT(hb.block[0] == BLOCK_PLANKS && hb.count[0] == 3, 1);
    c.table = true; /* with the table, the second is the wood pickaxe */
    craft_list_press(&c, &hb, &bag, CRAFT_X0 + P + 4, CRAFT_Y0 + 4);
    CHECK_EQ_INT(hb.block[0] == ITEM_WOOD_PICKAXE, 1);
}

static void test_open(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;

    empty(&hb, &bag);
    craft_init(&c);
    bag.open = true;
    bag.held = 3;
    craft_open_table(&c, &bag, 10, 64, -7);
    CHECK_EQ_INT(c.open && c.table && !bag.open && bag.held == BAG_NONE, 1);
    CHECK_EQ_INT(c.table_x == 10 && c.table_y == 64 && c.table_z == -7, 1);
    CHECK_EQ_INT(craft_side(&c), 3);
    CHECK_EQ_INT(craft_cell_used(&c, 8), 1);
    /* Near and still there: open. Gone, or walked over 8 away: shut. */
    CHECK_EQ_INT(craft_table_gone(&c, 10.5f, 63.0f, -6.5f, BLOCK_CRAFTING_TABLE), 0);
    CHECK_EQ_INT(craft_table_gone(&c, 10.5f, 63.0f, -6.5f, BLOCK_AIR), 1);
    CHECK_EQ_INT(craft_table_gone(&c, 10.5f, 63.0f, -6.5f, BLOCK_PLANKS), 1);
    CHECK_EQ_INT(craft_table_gone(&c, 18.4f, 63.5f, -6.5f, BLOCK_CRAFTING_TABLE), 0); /* 7.9 */
    CHECK_EQ_INT(craft_table_gone(&c, 18.6f, 63.5f, -6.5f, BLOCK_CRAFTING_TABLE), 1); /* 8.1 */
    CHECK_EQ_INT(craft_table_gone(&c, 10.5f, 71.6f, -6.5f, BLOCK_CRAFTING_TABLE), 1); /* above */
    CHECK_EQ_INT(craft_table_gone(&c, 10.5f, 63.5f, -14.6f, BLOCK_CRAFTING_TABLE), 1);
    craft_close(&c, &hb, &bag);
    CHECK_EQ_INT(c.open || c.table, 0);
    CHECK_EQ_INT(craft_table_gone(&c, 50.0f, 0.0f, 0.0f, BLOCK_AIR), 0); /* shut: nothing to do */
    craft_press(&c, &hb, &bag, CRAFT_TAB_X + 1, CRAFT_TAB_Y + 1); /* CRAFT: the 2 by 2 */
    CHECK_EQ_INT(c.open && !c.table, 1);
    CHECK_EQ_INT(craft_table_gone(&c, 50.0f, 0.0f, 0.0f, BLOCK_AIR), 0);
    /* L on it: survival opens it, creative and other blocks do not. */
    craft_init(&c);
    CHECK_EQ_INT(use_open(&c, &bag, &k_creative, BLOCK_CRAFTING_TABLE, 1, 2, 3), 0);
    CHECK_EQ_INT(c.open, 0);
    CHECK_EQ_INT(use_open(&c, &bag, &k_survival, BLOCK_STONE, 1, 2, 3), 0);
    CHECK_EQ_INT(use_open(&c, &bag, &k_survival, BLOCK_AIR, 1, 2, 3), 0);
    CHECK_EQ_INT(c.open, 0);
    CHECK_EQ_INT(use_open(&c, &bag, &k_survival, BLOCK_CRAFTING_TABLE, 1, 2, 3), 1);
    CHECK_EQ_INT(c.open && c.table && c.table_x == 1 && c.table_y == 2 && c.table_z == 3, 1);
}

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

/* The 2 by 2 drawn: two slots across, the panel two slots tall, the arrow
 * from the second column. */
static void test_draw(void)
{
    Craft c;
    Hotbar hb;
    Bag bag;
    int mid = CRAFT_OUT_Y + P / 2;

    empty(&hb, &bag);
    craft_init(&c);
    c.open = true;
    memset(s_pic, 7, sizeof s_pic);
    craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + 2 * P + 8, mid, 255, 255, 255), 1); /* arrow, not a slot */
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + 2 * P + 8, CRAFT_Y0 + 4, SETTINGS_BG_R, SETTINGS_BG_G,
                        SETTINGS_BG_B), 1);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + 4, CRAFT_Y0 + 2 * P + CRAFT_PAD, 7, 7, 7), 1); /* below */
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + 4, CRAFT_Y0 + 2 * P + CRAFT_PAD - 1, SETTINGS_BG_R,
                        SETTINGS_BG_G, SETTINGS_BG_B), 1);
    c.table = true; /* the 3 by 3: a slot there now */
    memset(s_pic, 7, sizeof s_pic);
    craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + 2 * P + 8, mid, 255, 255, 255), 0);
    CHECK_EQ_INT(is_rgb(CRAFT_X0 + 4, CRAFT_Y0 + 2 * P + CRAFT_PAD, 7, 7, 7), 0);
    /* The list (row 5-07) without a table: three planks and two sticks
     * make sticks alone, so its second place stays empty; with the table
     * the wood pickaxe is there. */
    {
        static unsigned char two[BW * BH * 3];
        int x, y, first = 0, second = 0;

        hb.block[0] = BLOCK_PLANKS;
        hb.count[0] = 3;
        hb.block[1] = ITEM_STICK;
        hb.count[1] = 2;
        c.list = true;
        c.table = false;
        memset(s_pic, 7, sizeof s_pic);
        craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
        memcpy(two, s_pic, sizeof two);
        c.table = true;
        memset(s_pic, 7, sizeof s_pic);
        craft_draw_bgr8(s_pic, BW, BH, &c, &hb, &bag, s_atlas);
        for (y = CRAFT_Y0 + 4; y < CRAFT_Y0 + P - 4; y++)
            for (x = 4; x < P - 4; x++) {
                int i0 = ((CRAFT_X0 + x) * BH + (BH - 1 - y)) * 3;
                int i1 = ((CRAFT_X0 + P + x) * BH + (BH - 1 - y)) * 3;

                first += memcmp(&two[i0], &s_pic[i0], 3) != 0;
                second += memcmp(&two[i1], &s_pic[i1], 3) != 0;
            }
        CHECK_EQ_INT(first, 0);
        CHECK_EQ_INT(second > 20, 1);
    }
}

void test_craft_table(void)
{
    test_block();
    test_tiles();
    test_table_recipe();
    test_two_by_two();
    test_open();
    test_draw();
}
