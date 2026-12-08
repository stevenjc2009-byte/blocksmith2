#ifndef BLOCKTEX_INTERNAL_H
#define BLOCKTEX_INTERNAL_H

/* Shared by the files that draw the block tiles (source/blocktex.c and
 * source/blocktex_village.c) and by nothing else. */

#include <stdint.h>

#include "blocktex.h"

/* Every texel's wobble comes from a hash of where it is, so the picture is
 * the same on every run and every machine. */
static inline uint32_t hash3(uint32_t x, uint32_t y, uint32_t seed)
{
    uint32_t h = x * 0x8DA6B343u ^ y * 0xD8163841u ^ seed * 0xCB1AB31Fu;

    h ^= h >> 13;
    h *= 0x5BD1E995u;
    h ^= h >> 15;
    return h;
}

/* A whole number from -amount to +amount. */
static inline int wobble(uint32_t h, int amount)
{
    return (int)(h % (uint32_t)(2 * amount + 1)) - amount;
}

static inline int clamp255(int v)
{
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

static inline uint32_t rgb(int r, int g, int b)
{
    return ((uint32_t)clamp255(r) << 24) | ((uint32_t)clamp255(g) << 16) |
           ((uint32_t)clamp255(b) << 8) | 0xFF;
}

/* The row 4-05 tiles, in source/blocktex_village.c: (x, y) in 0..15. */
uint32_t blocktex_planks_texel(int x, int y);
uint32_t blocktex_log_side_texel(int x, int y);
uint32_t blocktex_log_top_texel(int x, int y);
uint32_t blocktex_cobble_texel(int x, int y);
uint32_t blocktex_mossy_cobble_texel(int x, int y);

/* v0.4.0 looks, source/blocktex_looks.c: gravel as pebbles, the grass top's
 * soft patches (-9 .. +9). */
uint32_t blocktex_gravel_texel(int x, int y);
int blocktex_grass_patch(int x, int y);
uint32_t blocktex_stone_texel(int x, int y);
int blocktex_ore_cluster(int x, int y, uint32_t seed, int n);
int blocktex_leaf_gap(int x, int y, int conifer);
int blocktex_leaf_soft(int x, int y);
uint32_t blocktex_obsidian_texel(int x, int y);
int blocktex_cobble_shade(int x, int y);
int blocktex_moss_at(int x, int y, int v);

/* The row 4-03 tiles, in source/blocktex_trees.c. */
uint32_t blocktex_tree_texel(int tile, int x, int y); /* TILE_BIRCH_LOG_SIDE .. TILE_APPLE */

/* The items' icons from row 5-06 on, in source/blocktex_items.c. */
uint32_t blocktex_item_texel(int tile, int x, int y); /* TILE_STICK .. TILE_STONE_SHOVEL, TILE_CHARCOAL, the hoes, the swords (swd-) */
/* Row 5-09's special blocks, in source/blocktex_boxes.c. */
uint32_t blocktex_box_texel(int tile, int x, int y); /* TILE_TABLE_TOP .. TILE_FURNACE_FRONT */
/* Row 5-10's blocks, in source/blocktex_house.c. */
uint32_t blocktex_house_texel(int tile, int x, int y); /* TILE_GLASS .. TILE_BED_ICON */
/* Row 6-01's animals, in source/blocktex_animals.c. */
uint32_t blocktex_animal_texel(int tile, int x, int y); /* TILE_PIG_SKIN .. before TILE_RAW_PORK */
uint32_t blocktex_food_texel(int tile, int x, int y);   /* TILE_RAW_PORK .. TILE_COOKED_CHICKEN (row 6-01) */
uint32_t blocktex_monster_texel(int tile, int x, int y); /* TILE_GHOUL_SKIN .. TILE_CRAWLER_LEG (row 6-02) */
uint32_t blocktex_farm_texel(int tile, int x, int y);    /* TILE_FARMLAND .. TILE_BREAD (row 6-03) */
uint32_t blocktex_ride_texel(int tile, int x, int y);    /* TILE_RAIL .. TILE_CART_SIDE (row 6-06) */
uint32_t blocktex_sign_texel(int tile, int x, int y);    /* TILE_SIGN .. TILE_GLYPHS_END (row 7-10) */
uint32_t blocktex_shape_texel(int tile, int x, int y);   /* TILE_TRAPDOOR (shp-) */
uint32_t blocktex_sto_texel(int tile, int x, int y);     /* TILE_BARREL_SIDE .. TILE_BOBBER (sto-) */
uint32_t blocktex_ore_texel(int tile, int x, int y);     /* TILE_COAL_ORE .. TILE_IRON_PICKAXE (cav- group) */

/* The blk- group's tiles, in source/blocktex_blk.c. */
uint32_t blocktex_blk_texel(int tile, int x, int y);     /* TILE_BIRCH_PLANKS .. TILE_LANTERN */

/* The bkt- group's bucket icons, in source/blocktex_bucket.c. */
uint32_t blocktex_bucket_texel(int tile, int x, int y);  /* TILE_EMPTY_BUCKET .. TILE_LAVA_BUCKET */

/* The itm- group's tiles, in source/blocktex_itm.c. */
uint32_t blocktex_itm_texel(int tile, int x, int y);     /* TILE_ITM_FIRST .. TILE_ITM_END - 1 */

/* cocoa-: the two young pods' spare tiles (TILE_COCOA_SMALL, TILE_COCOA_MID), source/blocktex_cocoa.c. */
uint32_t blocktex_cocoa_texel(int tile, int x, int y);

/* pets-: the pet tiles, in source/blocktex_pet.c. */
uint32_t blocktex_pet_texel(int tile, int x, int y);     /* TILE_PET_FIRST .. TILE_PET_END - 1 (pets-) */
uint32_t blocktex_ore_stone(int x, int y);               /* stone, as the ore tiles' ground (blocktex_dye.c) */
uint32_t blocktex_vill_texel(int tile, int x, int y);    /* TILE_VILL_FIRST .. TILE_VILL_END - 1 (vil-) */

/* mel-: the stems, seeds and slice, TILE_MELON_FIRST .. TILE_MELON_END - 1, source/blocktex_melon.c. */
uint32_t blocktex_melon_texel(int tile, int x, int y);

/* PLAY-1: the armor pieces, TILE_ARMOR_FIRST .. TILE_ARMOR_END - 1, source/blocktex_armor.c. */
uint32_t blocktex_armor_texel(int tile, int x, int y);

/* PLAY-2: the bow items and the arrow in flight, TILE_BOW_FIRST .. TILE_BOW_END - 1, source/blocktex_bow.c;
 * rows_ok: every row of its pictures is 16 wide. */
uint32_t blocktex_bow_texel(int tile, int x, int y);
int blocktex_bow_rows_ok(void);

/* PLAY-3: flint and steel and the flames, TILE_FIRE_FIRST .. TILE_FIRE_END - 1, source/blocktex_fire.c;
 * rows_ok: every row of its pictures is 16 wide. */
uint32_t blocktex_fire_texel(int tile, int x, int y);
int blocktex_fire_rows_ok(void);

/* PLAY-7: the carrots, potatoes and bone meal, TILE_CROP_FIRST .. TILE_CROP_END - 1, source/blocktex_crop.c;
 * rows_ok: every row of its icons is 16 wide. */
uint32_t blocktex_crop_texel(int tile, int x, int y);
int blocktex_crop_rows_ok(void);

/* ITM-1: the shears' icon, TILE_KIT_FIRST .. TILE_KIT_END - 1, source/blocktex_kit.c;
 * rows_ok: every row of it is 16 wide. */
uint32_t blocktex_kit_texel(int tile, int x, int y);
int blocktex_kit_rows_ok(void);

/* PLAY-8: the brewing stand and the potions, TILE_BREW_FIRST .. TILE_BREW_END - 1, source/blocktex_brew.c. */
uint32_t blocktex_brew_texel(int tile, int x, int y);

/* The opt/world1 picks' icons, TILE_W1_FIRST .. TILE_W1_END - 1, source/blocktex_world1.c. */
uint32_t blocktex_world1_texel(int tile, int x, int y);
/* DIM-17: TILE_DIM_FIRST .. TILE_DIM_END - 1, source/blocktex_dim.c. */
uint32_t blocktex_dim_texel(int tile, int x, int y);

/* circ-: the circuit group's tiles, in source/blocktex_circ.c. */
uint32_t blocktex_circ_texel(int tile, int x, int y);    /* TILE_CIRC_FIRST .. TILE_CIRC_END - 1 */
uint32_t blocktex_build_texel(int tile, int x, int y);   /* TILE_BUILD_FIRST .. TILE_BUILD_END - 1 (BUILD-5) */
/* und- group: TILE_RIFT .. TILE_EMBERGLOW (spare tiles), source/blocktex_under.c. */
uint32_t blocktex_under_texel(int tile, int x, int y);

/* The v0.4.0 blocks: TILE_MORE_FIRST .. TILE_MORE_END - 1, source/blocktex_more.c
 * (its plants: blocktex_more2.c). blocktex_vnoise() and blocktex_wrap(): blocktex_looks.c. */
uint32_t blocktex_more_texel(int tile, int x, int y);
uint32_t blocktex_item_more_texel(int tile, int x, int y); /* TILE_IM_FIRST .. TILE_IM_END - 1: the item picks (item_more_tiles.h) */
uint32_t blocktex_tool_texel(int kind, int metal, int x, int y); /* ITM-13: axe 0, shovel 1, hoe 2; metal 2 iron, 3 gold, 4 diamond (blocktex_items.c) */
uint32_t blocktex_item_pal(const char *pal, char ch);       /* one picture letter of a palette (blocktex_item_more.c) */
uint32_t blocktex_more2_texel(int tile, int x, int y);
uint32_t blocktex_more3_texel(int tile, int x, int y); /* the plants */
int blocktex_vnoise(int x, int y, int cell, int amp, uint32_t seed);
int blocktex_wrap(int d);
uint32_t blocktex_dirt_texel(int x, int y); /* blocktex.c: the dirt tile */

/* Any tile from TILE_SPARE_FIRST (page 2): its group's drawer, or the slate
 * spare square; source/blocktex_spare.c. A new page-2 group adds its branch there. */
uint32_t blocktex_spare_texel(int tile, int x, int y);

/* The dye- group's tiles, in source/blocktex_dye.c. */
uint32_t blocktex_dye_texel(int tile, int x, int y);     /* TILE_DYE_FIRST .. TILE_DYE_END - 1 */

#endif
