/* The blk- group's blocks (blk.h): ids, tiles, solidity, break times,
 * tools, drops, sounds and map colours. */
#include "blk.h"
#include "block.h"
#include "blocktex.h"
#include "furnace.h"
#include "item.h"
#include "mapcolor.h"
#include "mine.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "tool.h"

static void check_ids(void)
{
    CHECK_EQ_INT(BLOCK_BLK_FIRST, BLOCK_LAVA + 1); /* straight after the cav- group's lava: no older id moves */
    CHECK_EQ_INT(BLOCK_BLK_LAST - BLOCK_BLK_FIRST + 1, 44);
    CHECK_EQ_INT(BLOCK_COUNT > BLOCK_BLK_LAST, 1);
    CHECK_EQ_INT(BLOCK_ACACIA_SAPLING < 256, 1); /* past 128 is fine: chunk_any_at_least() is exact to 255 */
    CHECK_EQ_INT(BLOCK_WOOL_BLACK - BLOCK_WOOL_WHITE, 15);
    CHECK_EQ_INT(blk_is(BLOCK_SIGN_NORTH), 0);
    CHECK_EQ_INT(blk_is(BLOCK_BIRCH_PLANKS), 1);
    CHECK_EQ_INT(blk_is(BLOCK_LANTERN), 1);
    /* Each log's own planks; leaves' own sapling. */
    CHECK_EQ_INT(blk_planks_of(BLOCK_LOG), BLOCK_PLANKS);
    CHECK_EQ_INT(blk_planks_of(BLOCK_BIRCH_LOG), BLOCK_BIRCH_PLANKS);
    CHECK_EQ_INT(blk_planks_of(BLOCK_SPRUCE_LOG), BLOCK_SPRUCE_PLANKS);
    CHECK_EQ_INT(blk_planks_of(BLOCK_DARK_OAK_LOG), BLOCK_DARK_OAK_PLANKS);
    CHECK_EQ_INT(blk_planks_of(BLOCK_JUNGLE_LOG), BLOCK_JUNGLE_PLANKS);
    CHECK_EQ_INT(blk_planks_of(BLOCK_ACACIA_LOG), BLOCK_ACACIA_PLANKS);
    CHECK_EQ_INT(blk_planks_of(BLOCK_PLANKS), BLOCK_AIR);
    CHECK_EQ_INT(blk_sapling_of(BLOCK_OAK_LEAVES), BLOCK_OAK_SAPLING);
    CHECK_EQ_INT(blk_sapling_of(BLOCK_SPRUCE_LEAVES), BLOCK_SPRUCE_SAPLING);
    CHECK_EQ_INT(blk_sapling_of(BLOCK_ACACIA_LEAVES), BLOCK_ACACIA_SAPLING);
    CHECK_EQ_INT(blk_sapling_of(BLOCK_CACTUS), BLOCK_AIR);
    CHECK_EQ_INT(blk_is_planks(BLOCK_PLANKS) && blk_is_planks(BLOCK_ACACIA_PLANKS), 1);
    CHECK_EQ_INT(blk_is_planks(BLOCK_LOG), 0);
    CHECK_EQ_INT(block_emits_light(BLOCK_TORCH) && block_emits_light(BLOCK_JACK_O_LANTERN) &&
                     block_emits_light(BLOCK_LANTERN) && block_emits_light(BLOCK_LAVA), 1);
    CHECK_EQ_INT(block_emits_light(BLOCK_CARVED_PUMPKIN) || block_emits_light(BLOCK_AIR), 0);
}

static void check_looks(void)
{
    int b, f, bad_tile = 0, bad_solid = 0, plants = 0, rgb[3], same = 0;

    for (b = BLOCK_BLK_FIRST; b <= BLOCK_BLK_LAST; b++) {
        bool cross = block_is_sapling(b), lamp = b == BLOCK_LANTERN;
        int other[3];

        for (f = 0; f < FACE_COUNT; f++) { /* its own new tiles, or planks / sandstone tops */
            int t = block_face_tile(b, f);

            bad_tile += !((t >= TILE_BIRCH_PLANKS && t < TILE_COUNT) || t == TILE_PLANKS ||
                          t == TILE_SANDSTONE_TOP || t == TILE_PUMPKIN_TOP || t == TILE_MELON_TOP);
        }
        bad_solid += block_solid(b) != !(cross || lamp);
        bad_solid += block_opaque(b) != !(cross || lamp);
        plants += block_is_plant(b);
        map_block_rgb(b, rgb);
        map_block_rgb(b == BLOCK_BLK_FIRST ? BLOCK_BLK_LAST : b - 1, other);
        same += rgb[0] == other[0] && rgb[1] == other[1] && rgb[2] == other[2];
        same += rgb[0] == 150 && rgb[1] == 150 && rgb[2] == 150; /* not the map's grey for unknown */
    }
    CHECK_EQ_INT(bad_tile, 0);
    CHECK_EQ_INT(bad_solid, 0);
    CHECK_EQ_INT(plants, 6);
    CHECK_EQ_INT(same, 0);
    CHECK_EQ_INT(block_face_tile(BLOCK_BOOKSHELF, FACE_POS_X), TILE_BOOKSHELF);
    CHECK_EQ_INT(block_face_tile(BLOCK_BOOKSHELF, FACE_POS_Y), TILE_PLANKS);
    CHECK_EQ_INT(block_face_tile(BLOCK_HAY_BALE, FACE_NEG_Y), TILE_HAY_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_HAY_BALE, FACE_NEG_Z), TILE_HAY_SIDE);
    CHECK_EQ_INT(block_face_tile(BLOCK_CARVED_PUMPKIN, FACE_NEG_X), TILE_PUMPKIN_FACE);
    CHECK_EQ_INT(block_face_tile(BLOCK_JACK_O_LANTERN, FACE_POS_Z), TILE_JACK_FACE);
    CHECK_EQ_INT(block_face_tile(BLOCK_PUMPKIN, FACE_POS_Y), TILE_PUMPKIN_TOP); /* bugs-8 */
    CHECK_EQ_INT(block_face_tile(BLOCK_WOOL_RED, FACE_POS_X), TILE_WOOL_WHITE + 14);
    CHECK_EQ_INT(block_face_tile(BLOCK_JUNGLE_PLANKS, FACE_NEG_Y), TILE_JUNGLE_PLANKS);
    CHECK_EQ_INT(block_face_tile(BLOCK_SPRUCE_SAPLING, FACE_POS_X), TILE_SPRUCE_SAPLING);
    CHECK_EQ_INT(block_face_tile(BLOCK_CUT_SANDSTONE, FACE_POS_Y), TILE_SANDSTONE_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_LANTERN, 6), -1);
    CHECK_EQ_INT(TILE_BIRCH_PLANKS, TILE_IRON_PICKAXE + 1); /* after the cav- group's */
    CHECK_EQ_INT(TILE_LANTERN - TILE_BIRCH_PLANKS + 1, 45); /* the group's 45 */
    CHECK_EQ_INT(TILE_COUNT <= 206, 1); /* 206, 207 and 222.. are the sun's and moon's */
    CHECK_EQ_INT(TILE_COUNT <= BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW, 1);
}

static void check_mining(void)
{
    int b, bad = 0;

    for (b = BLOCK_BLK_FIRST; b <= BLOCK_BLK_LAST; b++) {
        bad += block_is_sapling(b) ? mine_time(b) != 0.0f : mine_time(b) <= 0.0f;
        bad += item_drop_of(b) != (b == BLOCK_MELON ? ITEM_MELON_SLICE : b); /* every one drops itself (mel-: the melon, its slices) */
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_NEAR(mine_time(BLOCK_BIRCH_PLANKS), mine_time(BLOCK_PLANKS), 1e-6);
    CHECK_NEAR(mine_time(BLOCK_STONE_BRICKS), 2.25, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_OBSIDIAN), 75.0, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_WOOL_BLUE), 1.2, 1e-6);
    CHECK_NEAR(mine_time(BLOCK_HAY_BALE), 0.75, 1e-6);
    CHECK_EQ_INT(tool_wants(BLOCK_ACACIA_PLANKS), TOOL_AXE);
    CHECK_EQ_INT(tool_wants(BLOCK_BOOKSHELF), TOOL_AXE);
    CHECK_EQ_INT(tool_wants(BLOCK_PUMPKIN), TOOL_AXE);
    CHECK_EQ_INT(tool_wants(BLOCK_BRICKS), TOOL_PICKAXE);
    CHECK_EQ_INT(tool_wants(BLOCK_CLAY), TOOL_SHOVEL);
    CHECK_EQ_INT(tool_wants(BLOCK_HAY_BALE), TOOL_NONE); /* a hoe digs nothing faster (test_farm.c) */
    CHECK_EQ_INT(tool_wants(BLOCK_WOOL_WHITE), TOOL_NONE);
    /* The stone ones drop only to a pickaxe; packed ice, like ice, to a hand too. */
    CHECK_EQ_INT(tool_harvests(BLOCK_STONE_BRICKS, BLOCK_AIR), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_STONE_BRICKS, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(tool_harvests(BLOCK_OBSIDIAN, ITEM_WOOD_AXE), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_LANTERN, BLOCK_AIR), 0);
    CHECK_EQ_INT(tool_harvests(BLOCK_PACKED_ICE, BLOCK_AIR), 1);
    CHECK_EQ_INT(tool_harvests(BLOCK_SPRUCE_PLANKS, BLOCK_AIR), 1);
    CHECK_EQ_INT(tool_harvests(BLOCK_WOOL_PINK, BLOCK_AIR), 1);
    CHECK_EQ_INT(mine_time_with(BLOCK_BRICKS, ITEM_STONE_PICKAXE) < mine_time(BLOCK_BRICKS), 1);
}

static void check_sounds(void)
{
    CHECK_EQ_INT(sfx_material(BLOCK_DARK_OAK_PLANKS), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_BOOKSHELF), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_MELON), SFX_WOOD);
    CHECK_EQ_INT(sfx_material(BLOCK_BRICKS), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_OBSIDIAN), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_LANTERN), SFX_STONE);
    CHECK_EQ_INT(sfx_material(BLOCK_WOOL_CYAN), SFX_SOFT);
    CHECK_EQ_INT(sfx_material(BLOCK_HAY_BALE), SFX_SOFT);
    CHECK_EQ_INT(sfx_material(BLOCK_OAK_SAPLING), SFX_SOFT);
}

/* What a w by h shape of cells, top-left in the grid, makes: out (BLOCK_AIR
 * for nothing) and how many. */
static int made(int w, int h, const int *cells, int *n)
{
    int g[CRAFT_CELLS] = { 0 }, i;
    const Recipe *r;

    for (i = 0; i < w * h; i++)
        g[(i / w) * CRAFT_SIDE + i % w] = cells[i];
    r = recipe_match(g);
    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

static void check_recipes(void)
{
    static const int logs[6] = { BLOCK_LOG, BLOCK_BIRCH_LOG, BLOCK_SPRUCE_LOG, BLOCK_DARK_OAK_LOG,
                                 BLOCK_JUNGLE_LOG, BLOCK_ACACIA_LOG };
    int i, n, c[CRAFT_CELLS], got[ITEM_END] = { 0 }; /* itm-: outs are items too (wheat) */

    /* The group's last, after the upgrades. */
    CHECK_EQ_INT(recipe_blk_count(), 53 + 6 + recipe_more_count() + 4 + recipe_play_count()); /* BLK-18: four flower dyes */ /* mel-: the pumpkin seeds; itm-: 31, then paper, the book, nuggets both ways; dye-: 15 wool
                                               * recipes out, 33 dye recipes in (test_dye.c); circ-: 5 */
    CHECK_EQ_INT(recipe_blk_at(0) == recipe_at(recipe_count() - recipe_blk_count()), 1);
    CHECK_EQ_INT(recipe_blk_at(recipe_blk_count()) == 0 && recipe_blk_at(-1) == 0, 1);
    /* Each log: four of its own planks. */
    for (i = 0; i < 6; i++) {
        CHECK_EQ_INT(made(1, 1, &logs[i], &n), blk_planks_of(logs[i]));
        CHECK_EQ_INT(n, 4);
    }
    /* Any planks, mixed too, for the old recipes: sticks, a table. */
    c[0] = BLOCK_BIRCH_PLANKS, c[1] = BLOCK_SPRUCE_PLANKS;
    CHECK_EQ_INT(made(1, 2, c, &n), ITEM_STICK);
    c[0] = c[1] = c[2] = c[3] = BLOCK_ACACIA_PLANKS;
    c[2] = BLOCK_PLANKS;
    CHECK_EQ_INT(made(2, 2, c, &n), BLOCK_CRAFTING_TABLE);
    CHECK_EQ_INT(recipe_fills(RECIPE_ANY_PLANKS, BLOCK_DARK_OAK_PLANKS), 1);
    CHECK_EQ_INT(recipe_fills(RECIPE_ANY_PLANKS, BLOCK_LOG), 0);
    CHECK_EQ_INT(recipe_fills(RECIPE_ANY_LOG, BLOCK_BIRCH_PLANKS), 0);
    /* The decor blocks. */
    for (i = 0; i < 9; i++)
        c[i] = i / 3 == 1 ? ITEM_BOOK : BLOCK_JUNGLE_PLANKS; /* itm-: books, not sticks */
    CHECK_EQ_INT(made(3, 3, c, &n), BLOCK_BOOKSHELF);
    c[0] = c[1] = c[2] = c[3] = BLOCK_STONE;
    CHECK_EQ_INT(made(2, 2, c, &n) == BLOCK_STONE_BRICKS && n == 4, 1);
    c[0] = c[1] = c[2] = c[3] = BLOCK_SANDSTONE;
    CHECK_EQ_INT(made(2, 2, c, &n) == BLOCK_CUT_SANDSTONE && n == 4, 1);
    CHECK_EQ_INT(made(1, 2, c, &n), BLOCK_CHISELED_SANDSTONE);
    c[0] = BLOCK_STONE_BRICKS, c[1] = BLOCK_MOSSY_COBBLESTONE;
    CHECK_EQ_INT(made(2, 1, c, &n), BLOCK_MOSSY_STONE_BRICKS);
    for (i = 0; i < 9; i++)
        c[i] = ITEM_WHEAT;
    CHECK_EQ_INT(made(3, 3, c, &n), BLOCK_HAY_BALE);
    c[0] = BLOCK_HAY_BALE;
    CHECK_EQ_INT(made(1, 1, c, &n) == ITEM_WHEAT && n == 9, 1);
    for (i = 0; i < 9; i++)
        c[i] = BLOCK_ICE;
    CHECK_EQ_INT(made(3, 3, c, &n), BLOCK_PACKED_ICE);
    for (i = 0; i < 9; i++)
        c[i] = i == 4 ? BLOCK_TORCH : ITEM_IRON_NUGGET; /* itm-: nuggets, not glass */
    CHECK_EQ_INT(made(3, 3, c, &n), BLOCK_LANTERN);
    c[0] = BLOCK_PUMPKIN;
    CHECK_EQ_INT(made(1, 1, c, &n), BLOCK_CARVED_PUMPKIN);
    c[0] = BLOCK_CARVED_PUMPKIN, c[1] = BLOCK_TORCH;
    CHECK_EQ_INT(made(1, 2, c, &n), BLOCK_JACK_O_LANTERN);
    /* Every colour of wool from white wool and a dye (dye-: no longer the
     * flowers themselves; test_dye.c has every dye). */
    c[0] = BLOCK_WOOL_WHITE, c[1] = BLOCK_POPPY;
    CHECK_EQ_INT(made(2, 1, c, &n), BLOCK_AIR);
    c[0] = BLOCK_WOOL_WHITE, c[1] = ITEM_DYE_WHITE + (BLOCK_WOOL_RED - BLOCK_WOOL_WHITE);
    CHECK_EQ_INT(made(2, 1, c, &n) == BLOCK_WOOL_RED && n == 1, 1);
    c[0] = BLOCK_DANDELION, c[1] = BLOCK_WOOL_WHITE, c[2] = BLOCK_POPPY;
    CHECK_EQ_INT(made(3, 1, c, &n), BLOCK_AIR);
    for (i = recipe_count() - recipe_blk_count(); i < recipe_count(); i++)
        got[recipe_at(i)->out]++;
    for (i = BLOCK_WOOL_ORANGE; i <= BLOCK_WOOL_BLACK; i++)
        CHECK_EQ_INT(got[i], 1);
    /* The furnace: smooth stone, cracked stone bricks, terracotta; planks of
     * any wood, saplings and the bookshelf burn. */
    CHECK_EQ_INT(furnace_result(BLOCK_STONE), BLOCK_SMOOTH_STONE);
    CHECK_EQ_INT(furnace_result(BLOCK_STONE_BRICKS), BLOCK_CRACKED_STONE_BRICKS);
    CHECK_EQ_INT(furnace_result(BLOCK_CLAY), BLOCK_TERRACOTTA);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_SPRUCE_PLANKS), furnace_fuel_ms(BLOCK_PLANKS));
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_PLANKS), 15000);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_BOOKSHELF), 15000);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_ACACIA_SAPLING), 5000);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_WOOL_RED), 0);
}

void test_blk(void)
{
    check_ids();
    check_looks();
    check_mining();
    check_sounds();
    check_recipes();
}
