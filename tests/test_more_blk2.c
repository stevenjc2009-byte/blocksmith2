/* The v0.4.0 blocks, second batch (more_blk.h, from BLK-17): what each one
 * is, how survival gets it, and what it does in the world. */
#include "blocktex.h"
#include "block.h"
#include "furnace.h"
#include "item.h"
#include "mine.h"
#include "more_blk.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"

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

void test_more_blk2(void)
{
    int b, bad = 0;

    check_coal_bundle();
    for (b = BLOCK_POLISHED_STONE; b <= BLOCK_MORE_LAST; b++) /* the net's check lets every one of them through */
        bad += !block_id_ok(b) || mb_in_picker(b) != 1;
    CHECK_EQ_INT(bad, 0);
}
