#include "mapcolor.h"

#include "blk.h"
#include "circ.h"
#include "more_blk.h"
#include "build_blk.h"
#include "under_blk.h"
#include "block.h"
#include "shape.h"

/* The map's colours (mapcolor.h, row 7-04). */

static void set(int rgb[3], int r, int g, int b)
{
    rgb[0] = r;
    rgb[1] = g;
    rgb[2] = b;
}

void map_block_rgb(int block, int rgb[3])
{
    block = shape_base(block); /* shp-: a shaped block is its material's colour */
    if (block_is_circ(block)) { /* circ- group: its table (circ.c) */
        circ_map_rgb(block, rgb);
        return;
    }
    if (blk_is(block)) { /* the blk- group: its table (blk.c) */
        blk_map_rgb(block, rgb);
        return;
    }
    if (und_is(block)) { /* und- group: its table (under_blk.c) */
        und_map_rgb(block, rgb);
        return;
    }
    if (mor_is(block)) { /* the v0.4.0 blocks: their table (more_blk.c) */
        mor_map_rgb(block, rgb);
        return;
    }
    if (bld_is(block)) { /* BUILD-5 and on: their table (build_blk.c) */
        bld_map_rgb(block, rgb);
        return;
    }
    if (block_is_water(block)) {
        set(rgb, 48, 88, 200);
        return;
    }
    if (block_is_door(block) || block_is_ladder(block)) {
        set(rgb, 140, 105, 60);
        return;
    }
    if (block_is_bed(block)) {
        set(rgb, 170, 45, 45);
        return;
    }
    if (block_is_rail(block)) {
        set(rgb, 120, 115, 110);
        return;
    }
    if (block_is_chest(block)) {
        set(rgb, 140, 95, 45);
        return;
    }
    if (block_is_sign(block)) { /* row 7-10: its planks */
        set(rgb, 170, 135, 80);
        return;
    }
    if (block_is_furnace(block)) {
        set(rgb, 110, 110, 110);
        return;
    }
    if (block_is_stem(block)) { /* mel- */
        set(rgb, 90, 150, 55);
        return;
    }
    if (block >= BLOCK_WHEAT && block <= BLOCK_WHEAT_RIPE) {
        set(rgb, 190, 170, 70);
        return;
    }
    switch (block) {
    case BLOCK_GRASS:
    case BLOCK_SHORT_GRASS:
    case BLOCK_FERN:
    case BLOCK_DANDELION:
    case BLOCK_POPPY:
    case BLOCK_OXEYE_DAISY:
    case BLOCK_BLUE_ORCHID:
    case BLOCK_LILY_OF_THE_VALLEY: /* dye- */
        set(rgb, 95, 160, 55);
        break;
    case BLOCK_DIRT:
        set(rgb, 134, 96, 67);
        break;
    case BLOCK_STONE:
        set(rgb, 125, 125, 125);
        break;
    case BLOCK_TORCH:
        set(rgb, 240, 200, 80);
        break;
    case BLOCK_SAND:
        set(rgb, 224, 212, 150);
        break;
    case BLOCK_SNOWY_GRASS:
    case BLOCK_SNOW:
        set(rgb, 245, 249, 252);
        break;
    case BLOCK_ICE:
        set(rgb, 160, 200, 240);
        break;
    case BLOCK_SANDSTONE:
        set(rgb, 214, 200, 148);
        break;
    case BLOCK_RED_SAND:
        set(rgb, 190, 102, 40);
        break;
    case BLOCK_TERRACOTTA:
        set(rgb, 152, 94, 67);
        break;
    case BLOCK_TERRACOTTA_WHITE:
        set(rgb, 209, 178, 161);
        break;
    case BLOCK_TERRACOTTA_YELLOW:
        set(rgb, 186, 133, 36);
        break;
    case BLOCK_TERRACOTTA_RED:
        set(rgb, 143, 61, 46);
        break;
    case BLOCK_TERRACOTTA_BROWN:
        set(rgb, 77, 51, 35);
        break;
    case BLOCK_GRAVEL:
        set(rgb, 131, 127, 126);
        break;
    case BLOCK_PLANKS:
    case BLOCK_CRAFTING_TABLE:
        set(rgb, 162, 130, 78);
        break;
    case BLOCK_BARREL: /* sto- */
        set(rgb, 140, 100, 58);
        break;
    case BLOCK_ENCHANT_TABLE: /* sto- */
        set(rgb, 150, 32, 40);
        break;
    case BLOCK_COBBLESTONE:
        set(rgb, 110, 110, 110);
        break;
    case BLOCK_MOSSY_COBBLESTONE:
        set(rgb, 95, 118, 95);
        break;
    case BLOCK_LOG:
    case BLOCK_BIRCH_LOG:
    case BLOCK_SPRUCE_LOG:
    case BLOCK_DARK_OAK_LOG:
    case BLOCK_JUNGLE_LOG:
    case BLOCK_ACACIA_LOG:
        set(rgb, 102, 81, 50);
        break;
    case BLOCK_OAK_LEAVES:
        set(rgb, 55, 125, 38);
        break;
    case BLOCK_BIRCH_LEAVES:
        set(rgb, 100, 160, 60);
        break;
    case BLOCK_SPRUCE_LEAVES:
        set(rgb, 45, 88, 52);
        break;
    case BLOCK_DARK_OAK_LEAVES:
        set(rgb, 35, 98, 32);
        break;
    case BLOCK_JUNGLE_LEAVES:
        set(rgb, 40, 140, 28);
        break;
    case BLOCK_ACACIA_LEAVES:
        set(rgb, 90, 140, 40);
        break;
    case BLOCK_CACTUS:
        set(rgb, 30, 110, 50);
        break;
    case BLOCK_DEAD_BUSH:
        set(rgb, 130, 95, 50);
        break;
    case BLOCK_GLASS:
        set(rgb, 190, 220, 230);
        break;
    case BLOCK_FARMLAND:
        set(rgb, 95, 65, 40);
        break;
    case BLOCK_COAL_ORE: /* cav- group: stone with a hint of the ore */
        set(rgb, 100, 100, 100);
        break;
    case BLOCK_IRON_ORE:
        set(rgb, 140, 125, 115);
        break;
    case BLOCK_GOLD_ORE:
        set(rgb, 150, 140, 90);
        break;
    case BLOCK_DIAMOND_ORE:
        set(rgb, 110, 150, 150);
        break;
    case BLOCK_LAPIS_ORE: /* dye- group */
        set(rgb, 100, 110, 160);
        break;
    case BLOCK_EMERALD_ORE: /* vil- */
        set(rgb, 100, 150, 115);
        break;
    case BLOCK_COCOA:
    case BLOCK_COCOA_SOUTH:
    case BLOCK_COCOA_WEST:
    case BLOCK_COCOA_NORTH:
    case BLOCK_COCOA_SMALL:
    case BLOCK_COCOA_SMALL_SOUTH:
    case BLOCK_COCOA_SMALL_WEST:
    case BLOCK_COCOA_SMALL_NORTH:
    case BLOCK_COCOA_MID:
    case BLOCK_COCOA_MID_SOUTH:
    case BLOCK_COCOA_MID_WEST:
    case BLOCK_COCOA_MID_NORTH:
        set(rgb, 160, 95, 40);
        break;
    case BLOCK_LAVA:
    case BLOCK_LAVA_FLOW_1: /* fxi- */
    case BLOCK_LAVA_FLOW_2:
    case BLOCK_LAVA_FLOW_3:
    case BLOCK_LAVA_FALL:
        set(rgb, 230, 100, 20);
        break;
    case BLOCK_SUGAR_CANE: /* itm- group */
        set(rgb, 120, 180, 80);
        break;
    case BLOCK_COBWEB:
        set(rgb, 220, 220, 225);
        break;
    default:
        set(rgb, 150, 150, 150);
        break;
    }
}

void map_shade(int rgb[3], int step)
{
    int i;

    for (i = 0; i < 3; i++) {
        if (step > 0)
            rgb[i] = rgb[i] * 6 / 5 > 255 ? 255 : rgb[i] * 6 / 5;
        else if (step < 0)
            rgb[i] = rgb[i] * 4 / 5;
    }
}

int map_relief(int h, int height_north)
{
    return h > height_north ? 1 : h < height_north ? -1 : 0;
}
