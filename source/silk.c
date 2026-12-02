#include "silk.h"

#include "block.h"
#include "enchant.h"

/* Silk Touch's drops (silk.h). */

int silk_drop_of(int block)
{
    switch (block) {
    case BLOCK_GRASS:
    case BLOCK_STONE:
    case BLOCK_ICE:
    case BLOCK_GLASS:
    case BLOCK_GLASS_PANE:
    case BLOCK_OAK_LEAVES:
    case BLOCK_BIRCH_LEAVES:
    case BLOCK_SPRUCE_LEAVES:
    case BLOCK_DARK_OAK_LEAVES:
    case BLOCK_JUNGLE_LEAVES:
    case BLOCK_ACACIA_LEAVES:
    case BLOCK_COAL_ORE:
    case BLOCK_DIAMOND_ORE:
    case BLOCK_LAPIS_ORE: /* dye- */
    case BLOCK_RED_ORE: /* circ- */
    case BLOCK_EMERALD_ORE: /* vil- */
        return block;
    case BLOCK_SNOWY_GRASS: /* fix2-: snowy is only a state in Minecraft: Silk Touch gives plain grass */
        return BLOCK_GRASS;
    default:
        return BLOCK_AIR;
    }
}

bool silk_works(int block, int id)
{
    return ench_kind(id) == ENCH_SILK_TOUCH && silk_drop_of(block) != BLOCK_AIR;
}
