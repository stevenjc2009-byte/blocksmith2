#include "tool_more.h"

#include "blocktex.h"
#include "item.h"
#include "tool.h"

/* ITM-13: the iron, gold and diamond axes, shovels and hoes (tool_more.h). */

bool tool_more_is(int id)
{
    return id >= ITEM_IRON_AXE && id <= ITEM_DIAMOND_HOE;
}

/* 0 iron, 1 gold, 2 diamond. */
static int metal(int id)
{
    return (id - ITEM_IRON_AXE) % 3;
}

int tool_more_kind(int id)
{
    int k;

    if (!tool_more_is(id))
        return TOOL_NONE;
    k = (id - ITEM_IRON_AXE) / 3;
    return k == 0 ? TOOL_AXE : k == 1 ? TOOL_SHOVEL : TOOL_HOE;
}

int tool_more_speed(int id)
{
    if (!tool_more_is(id))
        return 0;
    return metal(id) == 0 ? TOOL_IRON_SPEED : metal(id) == 1 ? TOOL_GOLD_SPEED : TOOL_DIAMOND_SPEED;
}

int tool_more_uses(int id)
{
    if (!tool_more_is(id))
        return 0;
    return metal(id) == 0 ? TOOL_IRON_USES : metal(id) == 1 ? TOOL_GOLD_USES : TOOL_DIAMOND_UNITS;
}

bool tool_more_diamond(int id)
{
    return tool_more_is(id) && metal(id) == 2;
}

int tool_more_tile(int id)
{
    return tool_more_is(id) ? TILE_IRON_AXE + (id - ITEM_IRON_AXE) : -1;
}
