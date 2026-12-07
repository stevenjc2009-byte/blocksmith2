/* The v0.4.0 blocks, second batch (more_blk.h, from BLK-17): what each one
 * is, how survival gets it, and what it does in the world. */
#include "blk.h"
#include "blocktex.h"
#include "block.h"
#include "chunk_mesh.h"
#include "farm.h"
#include "furnace.h"
#include "item.h"
#include "light.h"
#include "mine.h"
#include "player.h"
#include "more_blk.h"
#include "recipe.h"
#include "sapling.h"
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

/* Walk +x for a second from x 0.5 over a floor of floor_block; how far. */
static float walked_on(World *w, int floor_block)
{
    Player p = { 0.5f, 40.0f, 0.5f, 0.0f, true };
    int x, z, i;

    test_world_cleared(w);
    for (x = -2; x < 20; x++)
        for (z = -2; z < 3; z++)
            world_set(w, x, 39, z, floor_block);
    for (i = 0; i < 30; i++)
        player_step(&p, w, 4.3f, 0.0f, 1.0f / 30.0f);
    return p.x - 0.5f;
}

/* BLK-25: podzol, coarse dirt and mud: shovel soils that stay soil. */
static void check_dirts(void)
{
    static World w;
    static const int k_diag[4] = { BLOCK_DIRT, BLOCK_GRAVEL, BLOCK_GRAVEL, BLOCK_DIRT };
    static const int k_other[4] = { BLOCK_GRAVEL, BLOCK_DIRT, BLOCK_DIRT, BLOCK_GRAVEL };
    static const int k_flat[4] = { BLOCK_DIRT, BLOCK_DIRT, BLOCK_GRAVEL, BLOCK_GRAVEL };
    int n, b, mud, stone;

    CHECK_EQ_INT(BLOCK_PODZOL, BLOCK_BONE_BLOCK + 1);
    CHECK_EQ_INT(BLOCK_COARSE_DIRT, BLOCK_PODZOL + 1);
    CHECK_EQ_INT(BLOCK_MUD, BLOCK_COARSE_DIRT + 1);
    for (b = BLOCK_PODZOL; b <= BLOCK_MUD; b++) {
        mb_cube(b, 0.75, TOOL_SHOVEL, 0, SFX_SOFT, b);
        CHECK_EQ_INT(tool_harvests(b, BLOCK_AIR), 1); /* by hand too */
    }
    CHECK_EQ_INT(block_face_tile(BLOCK_PODZOL, FACE_POS_Y), TILE_PODZOL_TOP);
    CHECK_EQ_INT(block_face_tile(BLOCK_PODZOL, FACE_POS_X), TILE_PODZOL_SIDE);
    CHECK_EQ_INT(block_face_tile(BLOCK_PODZOL, FACE_NEG_Y), TILE_DIRT);
    CHECK_EQ_INT(block_face_tile(BLOCK_COARSE_DIRT, FACE_NEG_Z), TILE_COARSE_DIRT);
    CHECK_EQ_INT(block_face_tile(BLOCK_MUD, FACE_POS_Y), TILE_MUD);
    /* Coarse dirt: two dirt and two gravel, on either diagonal, makes four. */
    CHECK_EQ_INT(mb_made(2, 2, k_diag, &n) == BLOCK_COARSE_DIRT && n == 4, 1);
    CHECK_EQ_INT(mb_made(2, 2, k_other, &n) == BLOCK_COARSE_DIRT && n == 4, 1);
    CHECK_EQ_INT(mb_made(2, 2, k_flat, &n), BLOCK_AIR); /* side by side is not */
    CHECK_EQ_INT(mb_made_all(1, 1, BLOCK_COARSE_DIRT, &n), BLOCK_AIR); /* podzol and mud have no recipe */
    /* None of them tills; grass, beside them, does. */
    test_world_cleared(&w);
    world_set(&w, 0, 40, 0, BLOCK_GRASS);
    CHECK_EQ_INT(farm_use(&w, ITEM_WOOD_HOE, 0, 40, 0), FARM_TILLED);
    for (b = BLOCK_PODZOL; b <= BLOCK_MUD; b++) {
        world_set(&w, 0, 40, 0, b);
        CHECK_EQ_INT(farm_use(&w, ITEM_WOOD_HOE, 0, 40, 0), FARM_NONE);
        CHECK_EQ_INT(world_get(&w, 0, 40, 0), b);
    }
    /* Pines and ferns root in podzol and coarse dirt, not in mud. */
    CHECK_EQ_INT(sapling_ground_ok(BLOCK_PODZOL) && sapling_ground_ok(BLOCK_COARSE_DIRT), 1);
    CHECK_EQ_INT(sapling_ground_ok(BLOCK_MUD), 0);
    /* Mud slows a walk to 0.6 of its pace; the floor under it is the only difference. */
    mud = (int)(walked_on(&w, BLOCK_MUD) * 1000.0f);
    stone = (int)(walked_on(&w, BLOCK_COARSE_DIRT) * 1000.0f);
    CHECK_EQ_INT(stone > 4000, 1);
    CHECK_EQ_INT(mud > 0 && mud < stone, 1);
    CHECK_NEAR((double)mud / (double)stone, PLAYER_MUD_SCALE, 0.02);
}

/* BLK-14: moss, a soft block (no block wants a hoe: test_farm.c), and mossy cobblestone made with it. */
static void check_moss(void)
{
    static World w;
    static const int k_pair[2] = { BLOCK_COBBLESTONE, BLOCK_MOSS_BLOCK };
    static const int k_back[2] = { BLOCK_MOSS_BLOCK, BLOCK_COBBLESTONE };
    static const int k_stone[2] = { BLOCK_STONE, BLOCK_MOSS_BLOCK };
    int n;

    CHECK_EQ_INT(BLOCK_MOSS_BLOCK, BLOCK_MUD + 1);
    mb_cube(BLOCK_MOSS_BLOCK, 0.3, TOOL_NONE, 0, SFX_SOFT, BLOCK_MOSS_BLOCK);
    CHECK_EQ_INT(block_face_tile(BLOCK_MOSS_BLOCK, FACE_NEG_Y), TILE_MOSS_BLOCK);
    CHECK_EQ_INT(mb_made(2, 1, k_pair, &n) == BLOCK_MOSSY_COBBLESTONE && n == 1, 1);
    CHECK_EQ_INT(mb_made(2, 1, k_back, &n) == BLOCK_MOSSY_COBBLESTONE && n == 1, 1);
    CHECK_EQ_INT(mb_made(2, 1, k_stone, &n), BLOCK_AIR); /* plain stone does not take it */
    test_world_cleared(&w);
    world_set(&w, 0, 40, 0, BLOCK_MOSS_BLOCK);
    CHECK_EQ_INT(farm_use(&w, ITEM_WOOD_HOE, 0, 40, 0), FARM_NONE); /* a hoe does not till it */
    CHECK_EQ_INT(world_get(&w, 0, 40, 0), BLOCK_MOSS_BLOCK);
}

/* BLK-24: the glow crystal is a pickaxe block that shines as a torch does. */
static void check_glow(void)
{
    static World w;
    const uint8_t seen[1] = { BLOCK_GLOW_CRYSTAL };

    CHECK_EQ_INT(BLOCK_GLOW_CRYSTAL, BLOCK_MOSS_BLOCK + 1);
    mb_cube(BLOCK_GLOW_CRYSTAL, 2.25, TOOL_PICKAXE, 1, SFX_STONE, BLOCK_GLOW_CRYSTAL);
    CHECK_EQ_INT(tool_harvests(BLOCK_GLOW_CRYSTAL, ITEM_WOOD_PICKAXE), 1);
    CHECK_EQ_INT(block_face_tile(BLOCK_GLOW_CRYSTAL, FACE_POS_Z), TILE_GLOW_CRYSTAL);
    CHECK_EQ_INT(block_emits_light(BLOCK_GLOW_CRYSTAL), 1);
    CHECK_EQ_INT(blk_find_light(seen, seen + 1) == seen, 1);
    test_world_cleared(&w); /* in the dark, a block off its side is lit by it */
    CHECK_EQ_INT(light_world_level(&w, 9, 40, 8), 0);
    world_set(&w, 8, 40, 8, BLOCK_GLOW_CRYSTAL);
    CHECK_EQ_INT(light_world_level(&w, 8, 40, 8), LIGHT_TORCH);
    CHECK_EQ_INT(light_world_level(&w, 9, 40, 8), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_world_level(&w, 8 + 4, 40, 8), LIGHT_TORCH - 4);
}

void test_more_blk2(void)
{
    int b, bad = 0;

    check_coal_bundle();
    check_framed_glass();
    check_bone();
    check_dirts();
    check_moss();
    check_glow();
    test_more_plants();
    test_more_pads();
    test_more_vines();
    test_gen_more();
    test_gen_more2();
    for (b = BLOCK_POLISHED_STONE; b <= BLOCK_MORE_LAST; b++) /* the net's check lets every one of them through */
        bad += !block_id_ok(b) || mb_in_picker(b) != !block_is_crop(b); /* PLAY-7: crop stages are not held */
    CHECK_EQ_INT(bad, 0);
}
