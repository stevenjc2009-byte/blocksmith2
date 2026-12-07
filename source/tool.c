#include "tool.h"

#include "blk.h"
#include "more_blk.h"
#include "build_blk.h"
#include "under_blk.h"
#include "block.h"
#include "circ.h"
#include "enchant.h"
#include "item.h"
#include "shape.h"
#include "tool_more.h"

/* Row 6-07: the plain tools in the order their upgrades' ids lie
 * (item.h's ITEM_TOOL_UP1 and ITEM_TOOL_UP2 ranges). */
static const int BASES[ITEM_TOOL_BASES] = {
    ITEM_WOOD_PICKAXE,  ITEM_WOOD_AXE,  ITEM_WOOD_SHOVEL, ITEM_STONE_PICKAXE,
    ITEM_STONE_AXE,     ITEM_STONE_SHOVEL, ITEM_WOOD_HOE, ITEM_STONE_HOE,
};

/* Is id a plain tool (no upgrade)? */
static bool plain(int id)
{
    return (id >= ITEM_WOOD_PICKAXE && id <= ITEM_STONE_SHOVEL) || id == ITEM_WOOD_HOE ||
           id == ITEM_STONE_HOE || /* row 6-03 */
           id == ITEM_WOOD_SWORD || id == ITEM_STONE_SWORD || /* swd- */
           (id >= ITEM_IRON_SWORD && id <= ITEM_DIAMOND_SWORD); /* row 9-08 */
}

bool tool_is(int id)
{
    return plain(id) || (id >= ITEM_TOOL_UP1 && id < ITEM_TOOL_UP2 + ITEM_TOOL_BASES) ||
           id == ITEM_FISHING_ROD || id == ITEM_FLINT_STEEL || id == ITEM_SHEARS || ench_kind(id) != ENCH_NONE || /* sto-; PLAY-3; ITM-1 */
           id == ITEM_IRON_PICKAXE || /* cav- group */
           tool_more_is(id); /* ITM-13: iron, gold and diamond axes, shovels, hoes */
}

int tool_variant(int id)
{
    int k;

    if (id >= ITEM_TOOL_UP1 && id < ITEM_TOOL_UP2 + ITEM_TOOL_BASES)
        return ITEM_TOOL_BASES + (id - ITEM_TOOL_UP1);
    for (k = 0; k < ITEM_TOOL_BASES; k++)
        if (BASES[k] == id)
            return k;
    return -1;
}

int tool_from_variant(int v)
{
    if (v < 0 || v >= 3 * ITEM_TOOL_BASES)
        return BLOCK_AIR;
    return v < ITEM_TOOL_BASES ? BASES[v] : ITEM_TOOL_UP1 + (v - ITEM_TOOL_BASES);
}

int tool_level(int id)
{
    id = ench_strip(id); /* sto-: as the tool it was made from */
    if (id >= ITEM_TOOL_UP1 && id < ITEM_TOOL_UP2)
        return 1;
    return id >= ITEM_TOOL_UP2 && id < ITEM_TOOL_UP2 + ITEM_TOOL_BASES ? 2 : 0;
}

int tool_base(int id)
{
    id = ench_strip(id);
    if (id >= ITEM_TOOL_UP1 && id < ITEM_TOOL_UP2 + ITEM_TOOL_BASES)
        return BASES[(id - ITEM_TOOL_UP1) % ITEM_TOOL_BASES];
    return id;
}

int tool_upgrade(int id)
{
    int v = tool_variant(id); /* sto-: -1 for a rod or an enchanted tool */

    if (v < 0 || tool_level(id) >= TOOL_LEVEL_MAX)
        return BLOCK_AIR;
    return tool_from_variant(v + ITEM_TOOL_BASES);
}

int tool_kind(int id)
{
    if (tool_more_is(id)) /* ITM-13 */
        return tool_more_kind(id);
    switch (tool_base(id)) {
    case ITEM_WOOD_PICKAXE:
    case ITEM_STONE_PICKAXE:
    case ITEM_IRON_PICKAXE: /* cav- group */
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
    case ITEM_WOOD_SWORD: /* swd- */
    case ITEM_STONE_SWORD:
    case ITEM_IRON_SWORD: /* row 9-08 */
    case ITEM_GOLD_SWORD:
    case ITEM_DIAMOND_SWORD:
        return TOOL_SWORD;
    default:
        return TOOL_NONE;
    }
}

/* Is id one of the stone tools (else a wooden one, if a tool)? */
static bool stone(int id)
{
    id = tool_base(id);
    return (id >= ITEM_STONE_PICKAXE && id <= ITEM_STONE_SHOVEL) || id == ITEM_STONE_HOE ||
           id == ITEM_STONE_SWORD; /* swd- */
}

bool tool_wooden(int id)
{
    int b = tool_base(id);

    return tool_is(id) && !stone(id) && b != ITEM_IRON_PICKAXE && !tool_more_is(id) && /* ITM-13: metal; cav- group: iron does not burn (swd-: enchanted either) */
           !(b >= ITEM_IRON_SWORD && b <= ITEM_DIAMOND_SWORD); /* nor the swords of row 9-08 */
}

int tool_speed(int id)
{
    int base;

    if (!tool_is(id) || tool_kind(id) == TOOL_NONE) /* sto-: a fishing rod digs as a hand */
        return 1;
    if (tool_base(id) == ITEM_IRON_PICKAXE) /* cav- group; swd-: enchanted too */
        return TOOL_IRON_SPEED + ench_speed(id);
    if (tool_more_is(id)) /* ITM-13: iron, gold or diamond, never enchanted */
        return tool_more_speed(id);
    base = stone(id) ? TOOL_STONE_SPEED : TOOL_WOOD_SPEED;
    return base * (2 + tool_level(id)) / 2 + ench_speed(id); /* sto-: Efficiency */
}

int tool_uses(int id)
{
    if (!tool_is(id))
        return 0;
    if (id == ITEM_FISHING_ROD) /* sto- */
        return TOOL_ROD_USES;
    if (id == ITEM_FLINT_STEEL) /* PLAY-3 */
        return TOOL_FLINT_STEEL_USES;
    if (id == ITEM_SHEARS) /* ITM-1 */
        return TOOL_SHEARS_USES;
    if (tool_base(id) == ITEM_IRON_PICKAXE) /* cav- group; swd-: enchanted too */
        return TOOL_IRON_USES;
    if (tool_more_is(id)) /* ITM-13 */
        return tool_more_uses(id);
    switch (tool_base(id)) { /* row 9-08 */
    case ITEM_IRON_SWORD:    return TOOL_IRON_SWORD_USES;
    case ITEM_GOLD_SWORD:    return TOOL_GOLD_SWORD_USES;
    case ITEM_DIAMOND_SWORD: return TOOL_DIAMOND_SWORD_UNITS;
    default:                 break;
    }
    return TOOL_UP_USES(stone(id) ? TOOL_STONE_USES : TOOL_WOOD_USES, tool_level(id));
}

int tool_wants(int block)
{
    if (block_is_door(block)) /* row 5-10 */
        return TOOL_AXE;
    if (block_is_rail(block)) /* row 6-06: quicker with one, though a hand gets it too */
        return TOOL_PICKAXE;
    if (block_is_circ(block)) /* circ- group: its table (circ.c) */
        return circ_tool(block);
    if (shape_kind(block) != SHAPE_NONE && shape_base(block) != block) /* shp-: what it is cut from wants (BUILD-4: not a banner, a frame: their own) */
        return tool_wants(shape_base(block));
    if (blk_is(block)) /* the blk- group: its table (blk.c) */
        return blk_tool(block);
    if (und_is(block)) /* und- group: its table (under_blk.c) */
        return und_tool(block);
    if (mor_is(block)) /* the v0.4.0 blocks: their table (more_blk.c) */
        return mor_tool(block);
    if (bld_is(block)) /* BUILD-5 and on: their table (build_blk.c) */
        return bld_tool(block);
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
    case BLOCK_ENCHANT_TABLE: /* sto-: by hand it drops nothing, like a furnace */
    case BLOCK_COAL_ORE: /* cav- group */
    case BLOCK_IRON_ORE:
    case BLOCK_GOLD_ORE:
    case BLOCK_DIAMOND_ORE:
    case BLOCK_LAPIS_ORE: /* dye- group */
    case BLOCK_EMERALD_ORE: /* vil- */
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
    case BLOCK_SIGN: /* row 7-10 */
    case BLOCK_SIGN_SOUTH:
    case BLOCK_SIGN_WEST:
    case BLOCK_SIGN_NORTH:
    case BLOCK_BARREL: /* sto- */
    case BLOCK_COCOA: /* dye- group: quicker with an axe, by hand too */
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
    if (blk_is(block))
        return blk_tool_needed(block);
    if (block_is_circ(block)) /* circ- */
        return circ_tool_needed(block);
    if (und_is(block))
        return und_tool_needed(block);
    if (mor_is(block))
        return mor_tool_tier(block) > 0;
    if (bld_is(block))
        return bld_tool_tier(block) > 0;
    return tool_wants(block) == TOOL_PICKAXE && block != BLOCK_ICE && !block_is_rail(block);
}

int tool_tier(int id)
{
    if (tool_kind(id) != TOOL_PICKAXE)
        return 0;
    if (tool_base(id) == ITEM_IRON_PICKAXE) /* swd-: enchanted too */
        return 3;
    return stone(id) ? 2 : 1;
}

int tool_tier_needed(int block)
{
    if (block == BLOCK_GOLD_ORE || block == BLOCK_DIAMOND_ORE || block == BLOCK_EMERALD_ORE) /* vil-: iron or better */
        return 3;
    if (block == BLOCK_IRON_ORE || block == BLOCK_LAPIS_ORE || /* dye-: lapis, stone or better */
        block == BLOCK_RED_ORE) /* circ-: red ore too */
        return 2;
    if (mor_is(block)) /* the v0.4.0 blocks */
        return mor_tool_tier(block);
    if (bld_is(block)) /* BUILD-5 and on */
        return bld_tool_tier(block);
    return tool_needed(block) ? 1 : 0;
}

bool tool_harvests(int block, int id)
{
    return !tool_needed(block) || tool_tier(id) >= tool_tier_needed(block);
}

bool tool_sword_web(int block, int id)
{
    return block == BLOCK_COBWEB && tool_kind(id) == TOOL_SWORD;
}
