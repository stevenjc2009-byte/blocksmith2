/* The v0.4.0 blocks, second batch (more_blk.h, from BLK-17): what each one
 * is, how survival gets it, and what it does in the world. */
#include "blocktex.h"
#include "block.h"
#include "chunk_mesh.h"
#include "furnace.h"
#include "item.h"
#include "mine.h"
#include "more_blk.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"
#include "world.h"

/* BLK-17: the coal block and the dried bundle. */
static void check_coal_bundle(void)
{
    int n;

    CHECK_EQ_INT(BLOCK_COAL_BLOCK, BLOCK_EMERALD_BLOCK + 1);
    CHECK_EQ_INT(BLOCK_CANE_BUNDLE, BLOCK_COAL_BLOCK + 1);
    mb_cube(BLOCK_COAL_BLOCK, 7.5, TOOL_PICKAXE, 1, SFX_STONE, BLOCK_COAL_BLOCK);
    CHECK_EQ_INT(tool_harvests(BLOCK_COAL_BLOCK, ITEM_WOOD_PICKAXE), 1);
    mb_cube(BLOCK_CANE_BUNDLE, 0.75, TOOL_NONE, 0, SFX_SOFT, BLOCK_CANE_BUNDLE);
    CHECK_EQ_INT(block_face_tile(BLOCK_COAL_BLOCK, FACE_POS_Y), TILE_COAL_BLOCK);
    CHECK_EQ_INT(block_face_tile(BLOCK_CANE_BUNDLE, FACE_POS_X), TILE_CANE_BUNDLE_SIDE);
    CHECK_EQ_INT(block_face_tile(BLOCK_CANE_BUNDLE, FACE_POS_Y), TILE_CANE_BUNDLE_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_CANE_BUNDLE, FACE_NEG_Y), TILE_CANE_BUNDLE_TOP);
    mb_nine(ITEM_COAL, BLOCK_COAL_BLOCK);
    mb_nine(BLOCK_SUGAR_CANE, BLOCK_CANE_BUNDLE);
    CHECK_EQ_INT(mb_made_all(3, 3, ITEM_CHARCOAL, &n), BLOCK_AIR); /* charcoal is not coal */
    /* The block is a furnace fuel worth ten coal, the most any fuel burns. */
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_COAL_BLOCK), 10 * furnace_fuel_ms(ITEM_COAL));
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_COAL_BLOCK), FURNACE_FUEL_MAX_MS);
    CHECK_EQ_INT(furnace_slot_ok(FURNACE_FUEL, BLOCK_AIR, 0, BLOCK_COAL_BLOCK, 1), 1);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_CANE_BUNDLE), 0); /* only the coal block burns */
}

/* BLK-13: framed glass is glass in a wooden frame: solid, light and sight
 * go through it, and a wall of it shows no seams between its cells. */
static void check_framed_glass(void)
{
    static World w;
    static const int k_ring[9] = { ITEM_STICK, BLOCK_GLASS, ITEM_STICK, BLOCK_GLASS, BLOCK_AIR,
                                   BLOCK_GLASS, ITEM_STICK, BLOCK_GLASS, ITEM_STICK };
    const Chunk *c;
    int n, f;

    CHECK_EQ_INT(BLOCK_FRAMED_GLASS, BLOCK_CANE_BUNDLE + 1);
    CHECK_EQ_INT(block_solid(BLOCK_FRAMED_GLASS) && !block_opaque(BLOCK_FRAMED_GLASS), 1);
    CHECK_EQ_INT(block_is_plant(BLOCK_FRAMED_GLASS), 0);
    CHECK_NEAR(mine_time(BLOCK_FRAMED_GLASS), 0.45, 1e-6);
    CHECK_EQ_INT(tool_wants(BLOCK_FRAMED_GLASS), TOOL_NONE);
    CHECK_EQ_INT(tool_harvests(BLOCK_FRAMED_GLASS, BLOCK_AIR), 1);
    CHECK_EQ_INT(sfx_material(BLOCK_FRAMED_GLASS), sfx_material(BLOCK_GLASS));
    CHECK_EQ_INT(item_drop_of(BLOCK_FRAMED_GLASS), BLOCK_FRAMED_GLASS); /* unlike glass, it was crafted */
    for (f = 0; f < FACE_COUNT; f++)
        CHECK_EQ_INT(block_face_tile(BLOCK_FRAMED_GLASS, f), TILE_FRAMED_GLASS);
    CHECK_EQ_INT(mb_made(3, 3, k_ring, &n) == BLOCK_FRAMED_GLASS && n == 1, 1);
    CHECK_EQ_INT(mb_made_all(1, 1, BLOCK_FRAMED_GLASS, &n), BLOCK_AIR);
    test_world_cleared(&w);
    world_set(&w, 8, 40, 8, BLOCK_STONE);
    world_set(&w, 9, 40, 8, BLOCK_FRAMED_GLASS);
    world_set(&w, 10, 40, 8, BLOCK_FRAMED_GLASS);
    c = world_chunk(&w, 0, 0);
    CHECK_EQ_INT(chunk_face_visible(c, NULL, 8, 40, 8, FACE_POS_X), 1);  /* stone shows through the glass */
    CHECK_EQ_INT(chunk_face_visible(c, NULL, 9, 40, 8, FACE_NEG_X), 0);  /* the glass's side on stone does not */
    CHECK_EQ_INT(chunk_face_visible(c, NULL, 9, 40, 8, FACE_POS_X), 0);  /* nor one between two panes */
    CHECK_EQ_INT(chunk_face_visible(c, NULL, 10, 40, 8, FACE_POS_X), 1); /* the end of the wall does */
}

/* BLK-10: nine bones make a bone block, a pale pickaxe block ringed on top. */
static void check_bone(void)
{
    int n;

    CHECK_EQ_INT(BLOCK_BONE_BLOCK, BLOCK_FRAMED_GLASS + 1);
    mb_cube(BLOCK_BONE_BLOCK, 3.0, TOOL_PICKAXE, 1, SFX_STONE, BLOCK_BONE_BLOCK);
    CHECK_EQ_INT(tool_harvests(BLOCK_BONE_BLOCK, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(block_face_tile(BLOCK_BONE_BLOCK, FACE_POS_Y), TILE_BONE_BLOCK_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_BONE_BLOCK, FACE_NEG_Y), TILE_BONE_BLOCK_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_BONE_BLOCK, FACE_POS_Z), TILE_BONE_BLOCK_SIDE);
    mb_nine(ITEM_BONE, BLOCK_BONE_BLOCK);
    CHECK_EQ_INT(mb_made_all(3, 3, ITEM_STICK, &n), BLOCK_AIR); /* nine of anything else is not one */
}

void test_more_blk2(void)
{
    int b, bad = 0;

    check_coal_bundle();
    check_framed_glass();
    check_bone();
    for (b = BLOCK_POLISHED_STONE; b <= BLOCK_MORE_LAST; b++) /* the net's check lets every one of them through */
        bad += !block_id_ok(b) || mb_in_picker(b) != 1;
    CHECK_EQ_INT(bad, 0);
}
