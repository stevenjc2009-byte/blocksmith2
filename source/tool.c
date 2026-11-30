#include "tool.h"

#include "block.h"
#include "item.h"

bool tool_is(int id)
{
    return (id >= ITEM_WOOD_PICKAXE && id <= ITEM_STONE_SHOVEL) || id == ITEM_WOOD_HOE ||
           id == ITEM_STONE_HOE; /* row 6-03 */
}

int tool_kind(int id)
{
    switch (id) {
    case ITEM_WOOD_PICKAXE:
    case ITEM_STONE_PICKAXE:
        return TOOL_PICKAXE;
    case ITEM_WOOD_AXE:
    case ITEM_STONE_AXE:
        return TOOL_AXE;
    case ITEM_WOOD_SHOVEL:
    case ITEM_STONE_SHOVEL:
        return TOOL_SHOVEL;
    case ITEM_WOOD_HOE: /* row 6-03 */
    case ITEM_STONE_HOE:
        return TOOL_HOE;
    default:
        return TOOL_NONE;
    }
}

/* Is id one of the stone tools (else a wooden one, if a tool)? */
static bool stone(int id)
{
    return (id >= ITEM_STONE_PICKAXE && id <= ITEM_STONE_SHOVEL) || id == ITEM_STONE_HOE;
}

int tool_speed(int id)
{
    if (!tool_is(id))
        return 1;
    return stone(id) ? TOOL_STONE_SPEED : TOOL_WOOD_SPEED;
}

int tool_uses(int id)
{
    if (!tool_is(id))
        return 0;
    return stone(id) ? TOOL_STONE_USES : TOOL_WOOD_USES;
}

int tool_wants(int block)
{
    if (block_is_door(block)) /* row 5-10 */
        return TOOL_AXE;
    if (block_is_rail(block)) /* row 6-06: quicker with one, though a hand gets it too */
        return TOOL_PICKAXE;
    switch (block) {
    case BLOCK_STONE:
    case BLOCK_COBBLESTONE:
    case BLOCK_MOSSY_COBBLESTONE:
    case BLOCK_SANDSTONE:
    case BLOCK_TERRACOTTA:
    case BLOCK_TERRACOTTA_WHITE:
    case BLOCK_TERRACOTTA_YELLOW:
    case BLOCK_TERRACOTTA_RED:
    case BLOCK_TERRACOTTA_BROWN:
    case BLOCK_FURNACE: /* row 5-09: by hand it drops nothing */
    case BLOCK_FURNACE_SOUTH:
    case BLOCK_FURNACE_WEST:
    case BLOCK_FURNACE_NORTH:
    case BLOCK_ICE:
        return TOOL_PICKAXE;
    case BLOCK_PLANKS:
    case BLOCK_LOG:
    case BLOCK_BIRCH_LOG:
    case BLOCK_SPRUCE_LOG:
    case BLOCK_DARK_OAK_LOG:
    case BLOCK_JUNGLE_LOG:
    case BLOCK_ACACIA_LOG:
    case BLOCK_CRAFTING_TABLE: /* row 5-09 */
    case BLOCK_CHEST:
    case BLOCK_CHEST_SOUTH:
    case BLOCK_CHEST_WEST:
    case BLOCK_CHEST_NORTH:
    case BLOCK_LADDER: /* row 5-10 */
    case BLOCK_LADDER_SOUTH:
    case BLOCK_LADDER_WEST:
    case BLOCK_LADDER_NORTH:
        return TOOL_AXE;
    case BLOCK_DIRT:
    case BLOCK_GRASS:
    case BLOCK_SNOWY_GRASS:
    case BLOCK_SAND:
    case BLOCK_RED_SAND:
    case BLOCK_GRAVEL:
    case BLOCK_SNOW:
        return TOOL_SHOVEL;
    default:
        return TOOL_NONE;
    }
}

bool tool_needed(int block)
{
    return tool_wants(block) == TOOL_PICKAXE && block != BLOCK_ICE && !block_is_rail(block);
}

bool tool_harvests(int block, int id)
{
    return !tool_needed(block) || tool_kind(id) == TOOL_PICKAXE;
}
