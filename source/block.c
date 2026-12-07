#include "block.h"
#include "blk.h"
#include "more_blk.h"
#include "build_blk.h"
#include "under_blk.h"
#include "blocktex.h"
#include "circ.h"
#include "rail.h"
#include "shape.h"

#include <math.h>

/* Row 5-09: the side a turned block's front is on, by how far round it
 * is from its first id: +x, then on clockwise seen from above. */
static const int k_front[4] = { FACE_POS_X, FACE_POS_Z, FACE_NEG_X, FACE_NEG_Z };

/* shp-: each kind of door's tiles (block.h's BLOCK_DOORS()). */
static const struct {
    int first, low, top, icon;
} k_doors[] = {
    { BLOCK_DOOR, TILE_DOOR_LOW, TILE_DOOR_TOP, TILE_DOOR_ICON },
};

static int door_row(int block)
{
    int first = block_door_first(block), i;

    for (i = 0; i < (int)(sizeof k_doors / sizeof k_doors[0]); i++)
        if (k_doors[i].first == first)
            return i;
    return -1;
}

int block_door_icon(int block)
{
    int i = door_row(block);

    return i < 0 ? -1 : k_doors[i].icon;
}

int block_door_tile(int block)
{
    int i = door_row(block);

    if (i < 0)
        return -1;
    return block_door_upper(block) ? k_doors[i].top : k_doors[i].low;
}

int block_face_tile(int block, int face)
{
    if (face < 0 || face >= FACE_COUNT)
        return -1;

    switch (block) {
    case BLOCK_GRASS:
        if (face == FACE_POS_Y)
            return TILE_GRASS_TOP;
        if (face == FACE_NEG_Y)
            return TILE_DIRT;
        return TILE_GRASS_SIDE;
    case BLOCK_DIRT:
        return TILE_DIRT;
    case BLOCK_STONE:
        return TILE_STONE;
    case BLOCK_TORCH:
        return TILE_TORCH;
    case BLOCK_SAND:
        return TILE_SAND;
    case BLOCK_SNOWY_GRASS:
        if (face == FACE_POS_Y)
            return TILE_SNOW;
        if (face == FACE_NEG_Y)
            return TILE_DIRT;
        return TILE_SNOWY_GRASS_SIDE;
    case BLOCK_SNOW:
        return TILE_SNOW;
    case BLOCK_ICE:
        return TILE_ICE;
    case BLOCK_SANDSTONE:
        return face == FACE_POS_Y || face == FACE_NEG_Y ? TILE_SANDSTONE_TOP : TILE_SANDSTONE_SIDE;
    case BLOCK_RED_SAND:
        return TILE_RED_SAND;
    case BLOCK_TERRACOTTA:
        return TILE_TERRACOTTA;
    case BLOCK_TERRACOTTA_WHITE:
        return TILE_TERRACOTTA_WHITE;
    case BLOCK_TERRACOTTA_YELLOW:
        return TILE_TERRACOTTA_YELLOW;
    case BLOCK_TERRACOTTA_RED:
        return TILE_TERRACOTTA_RED;
    case BLOCK_TERRACOTTA_BROWN:
        return TILE_TERRACOTTA_BROWN;
    case BLOCK_GRAVEL:
        return TILE_GRAVEL;
    case BLOCK_PLANKS:
        return TILE_PLANKS;
    case BLOCK_LOG:
        return face == FACE_POS_Y || face == FACE_NEG_Y ? TILE_LOG_TOP : TILE_LOG_SIDE;
    case BLOCK_COBBLESTONE:
        return TILE_COBBLE;
    case BLOCK_MOSSY_COBBLESTONE:
        return TILE_MOSSY_COBBLE;
    case BLOCK_BIRCH_LOG:
    case BLOCK_SPRUCE_LOG:
    case BLOCK_DARK_OAK_LOG:
    case BLOCK_JUNGLE_LOG:
    case BLOCK_ACACIA_LOG: {
        int i = block - BLOCK_BIRCH_LOG;

        return TILE_BIRCH_LOG_SIDE + 2 * i + (face == FACE_POS_Y || face == FACE_NEG_Y);
    }
    case BLOCK_OAK_LEAVES:
    case BLOCK_BIRCH_LEAVES:
    case BLOCK_DARK_OAK_LEAVES:
    case BLOCK_JUNGLE_LEAVES:
    case BLOCK_ACACIA_LEAVES:
        return TILE_LEAVES;
    case BLOCK_SPRUCE_LEAVES:
        return TILE_LEAVES_CONIFER;
    case BLOCK_CACTUS:
        return face == FACE_POS_Y || face == FACE_NEG_Y ? TILE_CACTUS_TOP : TILE_CACTUS_SIDE;
    case BLOCK_SHORT_GRASS:
    case BLOCK_FERN:
    case BLOCK_DANDELION:
    case BLOCK_POPPY:
    case BLOCK_OXEYE_DAISY:
    case BLOCK_BLUE_ORCHID:
    case BLOCK_DEAD_BUSH:
        return TILE_SHORT_GRASS + (block - BLOCK_SHORT_GRASS);
    case BLOCK_CRAFTING_TABLE: /* row 5-09: the saw on the z sides, the hammer on the x */
        if (face == FACE_POS_Y)
            return TILE_TABLE_TOP;
        if (face == FACE_NEG_Y)
            return TILE_PLANKS;
        return face == FACE_POS_Z || face == FACE_NEG_Z ? TILE_TABLE_FRONT : TILE_TABLE_SIDE;
    case BLOCK_CHEST:
    case BLOCK_CHEST_SOUTH:
    case BLOCK_CHEST_WEST:
    case BLOCK_CHEST_NORTH:
        if (face == FACE_POS_Y || face == FACE_NEG_Y)
            return TILE_CHEST_TOP;
        return face == k_front[block - BLOCK_CHEST] ? TILE_CHEST_FRONT : TILE_CHEST_SIDE;
    case BLOCK_FURNACE:
    case BLOCK_FURNACE_SOUTH:
    case BLOCK_FURNACE_WEST:
    case BLOCK_FURNACE_NORTH:
        if (face == FACE_POS_Y || face == FACE_NEG_Y)
            return TILE_FURNACE_TOP;
        return face == k_front[block - BLOCK_FURNACE] ? TILE_FURNACE_FRONT : TILE_FURNACE_SIDE;
    case BLOCK_SIGN: /* row 7-10: the board on its front, planks round it */
    case BLOCK_SIGN_SOUTH:
    case BLOCK_SIGN_WEST:
    case BLOCK_SIGN_NORTH:
        return face == k_front[block - BLOCK_SIGN] ? TILE_SIGN : TILE_PLANKS;
    case BLOCK_GLASS: /* row 5-10 */
        return TILE_GLASS;
    case BLOCK_LADDER: /* row 5-10: every face, though only one panel is drawn */
    case BLOCK_LADDER_SOUTH:
    case BLOCK_LADDER_WEST:
    case BLOCK_LADDER_NORTH:
        return TILE_LADDER;
    case BLOCK_FARMLAND: /* row 6-03: furrows on top, dirt round them */
        return face == FACE_POS_Y ? TILE_FARMLAND : TILE_DIRT;
    case BLOCK_BARREL: /* sto-: the lid top and bottom, staves round */
        return face == FACE_POS_Y || face == FACE_NEG_Y ? TILE_BARREL_TOP : TILE_BARREL_SIDE;
    case BLOCK_ENCHANT_TABLE: /* sto-: the cloth and book on top */
        return face == FACE_POS_Y ? TILE_ENCHANT_TOP : TILE_ENCHANT_SIDE;
    case BLOCK_COAL_ORE: /* cav- group: every face */
        return TILE_COAL_ORE;
    case BLOCK_IRON_ORE:
        return TILE_IRON_ORE;
    case BLOCK_GOLD_ORE:
        return TILE_GOLD_ORE;
    case BLOCK_DIAMOND_ORE:
        return TILE_DIAMOND_ORE;
    case BLOCK_LAVA:
    case BLOCK_LAVA_FLOW_1: /* fxi-: flowing and falling lava too */
    case BLOCK_LAVA_FLOW_2:
    case BLOCK_LAVA_FLOW_3:
    case BLOCK_LAVA_FALL:
        return TILE_LAVA;
    case BLOCK_SUGAR_CANE: /* itm- group: crossed quads, every face */
        return TILE_SUGAR_CANE;
    case BLOCK_COBWEB:
        return TILE_COBWEB;
    case BLOCK_LAPIS_ORE: /* dye- group: every face */
        return TILE_LAPIS_ORE;
    case BLOCK_EMERALD_ORE: /* vil-: every face */
        return TILE_EMERALD_ORE;
    case BLOCK_LILY_OF_THE_VALLEY: /* crossed quads */
        return TILE_LILY_OF_THE_VALLEY;
    case BLOCK_COCOA: /* the pod's box shows its part of the tile (mesh_cocoa()) */
    case BLOCK_COCOA_SOUTH:
    case BLOCK_COCOA_WEST:
    case BLOCK_COCOA_NORTH:
        return TILE_COCOA;
    default:
        if (block_is_circ(block)) /* circ- group: its table (circ.c) */
            return circ_face_tile(block, face);
        if (blk_is(block)) /* the blk- group: its table (blk.c) */
            return blk_face_tile(block, face);
        if (und_is(block)) /* und- group: its table (under_blk.c) */
            return und_face_tile(block, face);
        if (mor_is(block)) /* the v0.4.0 blocks: their table (more_blk.c) */
            return mor_face_tile(block, face);
        if (bld_is(block) && (shape_kind(block) == SHAPE_NONE || shape_base(block) == block)) /* BUILD-5 and on: their table (build_blk.c); BUILD-4: a banner, a frame are their own base */
            return bld_face_tile(block, face);
        if (block_is_stem(block)) /* mel-: by its stage */
            return TILE_STEM_0 + block_stem_stage(block);
        if (block_is_crop(block)) /* row 6-03: wheat, by its stage */
            return TILE_WHEAT_0 + (block - BLOCK_WHEAT);
        if (block_is_cocoa(block)) /* cocoa-: a young pod, by its stage (ripe ones are the case above) */
            return block_cocoa_stage(block) == COCOA_SMALL ? TILE_COCOA_SMALL : TILE_COCOA_MID;
        if (block_is_door(block)) /* row 5-10: every face, though a thin box is drawn */
            return block_door_tile(block);
        if (block_is_bed(block)) { /* row 5-10: blanket (and pillow) on top, planks under */
            if (face == FACE_POS_Y)
                return block_bed_head(block) ? TILE_BED_TOP_HEAD : TILE_BED_TOP_FOOT;
            return face == FACE_NEG_Y ? TILE_PLANKS : TILE_BED_SIDE;
        }
        if (block_is_water(block)) /* every kind: its own mesh (water_mesh.h) */
            return TILE_WATER;
        if (block_is_rail(block)) /* row 6-06: every face, though one flat quad is drawn */
            return block - BLOCK_RAIL >= RAIL_PX_PZ && block - BLOCK_RAIL <= RAIL_PX_NZ ? TILE_RAIL_CORNER
                                                                                      : TILE_RAIL;
        if (block == BLOCK_OAK_TRAPDOOR) /* shp-: its own boards */
            return TILE_TRAPDOOR;
        if (shape_kind(block) != SHAPE_NONE) /* shp-: its material's */
            return block_face_tile(shape_base(block), face);
        return -1; /* air, or not a block */
    }
}

bool block_solid(int block)
{
    if (block_is_circ_part(block)) /* circ-: dust, torch, lever, button, repeater */
        return false;
    return block == BLOCK_GRASS || block == BLOCK_DIRT || block == BLOCK_STONE ||
           block == BLOCK_SAND || (block >= BLOCK_SNOWY_GRASS && block <= BLOCK_MOSSY_COBBLESTONE) ||
           (block >= BLOCK_BIRCH_LOG && block <= BLOCK_CACTUS) || /* row 4-03: logs, leaves, cactus */
           (block >= BLOCK_CRAFTING_TABLE && block <= BLOCK_FURNACE_NORTH) || /* row 5-09 */
           block == BLOCK_GLASS || /* row 5-10 */
           block == BLOCK_FARMLAND || /* row 6-03 */
           block_is_sign(block) || /* row 7-10 */
           shape_kind(block) != SHAPE_NONE || /* shp-: stairs, slabs, trapdoor, fence, gate, pane */
           block == BLOCK_BARREL || block == BLOCK_ENCHANT_TABLE || /* sto- */
           block_is_ore(block) || block_is_lava(block) || /* cav- group: lava stops the player too */
           block_is_lamp(block) || /* circ- */
           blk_solid(block) || /* blk- group: all but the saplings and the lantern */
           und_solid(block) || /* und- group: all but the rift */
           mor_solid(block) || bld_solid(block);
}

bool block_opaque(int block)
{
    return block_solid(block) && block != BLOCK_GLASS && block != BLOCK_ICE && !mor_clear(block) && !bld_clear(block) &&
           shape_kind(block) == SHAPE_NONE;
}

int block_turned(int block, float yaw)
{
    /* Which way the player looks, to the nearest quarter: 0 north (-z),
     * 1 east (+x), 2 south, 3 west. The front faces back the other way:
     * looking north it is to +z, one round from +x. */
    int look = (int)floorf(yaw / 1.5707963f + 0.5f) & 3;

    if (block != BLOCK_CHEST && block != BLOCK_FURNACE && block_door_first(block) != block &&
        block != BLOCK_BED && block != BLOCK_SIGN)
        return block;
    return block + ((look + 1) & 3);
}

int block_unturned(int block)
{
    if (block_is_ladder(block))
        return BLOCK_LADDER; /* row 5-10 */
    if (block_is_door(block))
        return block_door_first(block); /* shp-: its kind's first */
    if (block_is_bed(block))
        return BLOCK_BED;
    if (block_is_rail(block))
        return BLOCK_RAIL; /* row 6-06: every shape is the one rail */
    if (block_is_sign(block))
        return BLOCK_SIGN; /* row 7-10 */
    if (block_is_cocoa(block))
        return BLOCK_COCOA; /* dye- */
    if (block == BLOCK_LAMP_LIT)
        return BLOCK_LAMP; /* circ- */
    if (block == BLOCK_PISTON_HEAD || block == BLOCK_STICKY_HEAD) /* BUILD-5: its piston */
        return block == BLOCK_PISTON_HEAD ? BLOCK_PISTON : BLOCK_STICKY_PISTON;
    return block_is_chest(block) ? BLOCK_CHEST : block_is_furnace(block) ? BLOCK_FURNACE : block;
}

int block_ladder_facing(int face)
{
    int k;

    for (k = 0; k < 4; k++)
        if (k_front[k] == face)
            return BLOCK_LADDER + k;
    return BLOCK_AIR;
}

int block_ladder_face(int block)
{
    return block_is_ladder(block) ? k_front[block - BLOCK_LADDER] : -1;
}

int block_cocoa_facing(int face)
{
    int b = block_ladder_facing(face);

    return b == BLOCK_AIR ? BLOCK_AIR : BLOCK_COCOA + (b - BLOCK_LADDER); /* dye- */
}

/* cocoa-: which of the four facings a pod is, whatever its stage. */
static int cocoa_slot(int block)
{
    return block >= BLOCK_COCOA_SMALL ? (block - BLOCK_COCOA_SMALL) % 4 : block - BLOCK_COCOA;
}

int block_cocoa_face(int block)
{
    return block_is_cocoa(block) ? k_front[cocoa_slot(block)] : -1;
}

int block_cocoa_stage(int block)
{
    if (!block_is_cocoa(block))
        return -1;
    return block >= BLOCK_COCOA_SMALL ? (block - BLOCK_COCOA_SMALL) / 4 : COCOA_RIPE;
}

int block_cocoa_facing_stage(int face, int stage)
{
    int b = block_cocoa_facing(face);

    if (b == BLOCK_AIR || stage < COCOA_SMALL || stage > COCOA_RIPE)
        return BLOCK_AIR;
    return stage == COCOA_RIPE ? b : BLOCK_COCOA_SMALL + stage * 4 + (b - BLOCK_COCOA);
}

int block_cocoa_next(int block)
{
    int s = block_cocoa_stage(block);

    return s < 0 || s >= COCOA_RIPE ? BLOCK_AIR : block_cocoa_facing_stage(block_cocoa_face(block), s + 1);
}

int block_sign_face(int block)
{
    return block_is_sign(block) ? k_front[block - BLOCK_SIGN] : -1;
}

int block_door_face(int block)
{
    int k = (block - block_door_first(block)) & 3;

    if (!block_is_door(block))
        return -1;
    return k_front[block_door_open(block) ? (k + 1) & 3 : k];
}

int block_bed_face(int block)
{
    int f = k_front[(block - BLOCK_BED) & 3];

    if (!block_is_bed(block))
        return -1;
    return block_bed_head(block) ? f : (f ^ 1); /* FACE_* pairs: the other way is f ^ 1 */
}

bool block_is_water(int block)
{
    return block == BLOCK_WATER || (block >= BLOCK_FLOW_1 && block <= BLOCK_FALL);
}
