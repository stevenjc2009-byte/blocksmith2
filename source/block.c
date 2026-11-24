#include "block.h"
#include "blocktex.h"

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
    default:
        if (block_is_water(block)) /* every kind: its own mesh (water_mesh.h) */
            return TILE_WATER;
        return -1; /* air, or not a block */
    }
}

bool block_solid(int block)
{
    return block == BLOCK_GRASS || block == BLOCK_DIRT || block == BLOCK_STONE ||
           block == BLOCK_SAND || (block >= BLOCK_SNOWY_GRASS && block <= BLOCK_MOSSY_COBBLESTONE) ||
           (block >= BLOCK_BIRCH_LOG && block <= BLOCK_CACTUS) || /* row 4-03: logs, leaves, cactus */
           block == BLOCK_CRAFTING_TABLE;                          /* row 5-09 */
}

bool block_is_water(int block)
{
    return block == BLOCK_WATER || (block >= BLOCK_FLOW_1 && block <= BLOCK_FALL);
}
