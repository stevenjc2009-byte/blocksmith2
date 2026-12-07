#include "anvil.h"

#include <string.h>

#include "block.h"
#include "enchant.h"
#include "item.h"
#include "tool.h"

/* The anvil's mending and joining (anvil.h). */

int anvil_material(int id)
{
    int b = tool_base(id);

    if (!tool_is(id) || tool_kind(id) == TOOL_NONE)
        return BLOCK_AIR;
    if (tool_wooden(id))
        return BLOCK_PLANKS;
    switch (b) {
    case ITEM_IRON_PICKAXE:
    case ITEM_IRON_SWORD:
    case ITEM_IRON_AXE:
    case ITEM_IRON_SHOVEL:
    case ITEM_IRON_HOE:
        return ITEM_IRON_INGOT;
    case ITEM_GOLD_SWORD:
    case ITEM_GOLD_AXE:
    case ITEM_GOLD_SHOVEL:
    case ITEM_GOLD_HOE:
        return ITEM_GOLD_INGOT;
    case ITEM_DIAMOND_SWORD:
    case ITEM_DIAMOND_AXE:
    case ITEM_DIAMOND_SHOVEL:
    case ITEM_DIAMOND_HOE:
        return ITEM_DIAMOND;
    default:
        return BLOCK_COBBLESTONE; /* the stone ones: every other is wooden or above */
    }
}

/* Mend left with n of its stuff. */
static bool mend(int left, int lcount, int n, AnvilDeal *d)
{
    int most = tool_uses(left), part = most / ANVIL_MEND_PARTS > 0 ? most / ANVIL_MEND_PARTS : 1;
    int need = (most - lcount + part - 1) / part;

    if (lcount >= most || n <= 0)
        return false;
    d->used = n < need ? n : need;
    d->count = lcount + d->used * part > most ? most : lcount + d->used * part;
    d->out = left;
    d->cost = d->used;
    return true;
}

/* Join left and right, the same tool. */
static bool join(int left, int lcount, int right, int rcount, AnvilDeal *d)
{
    int most = tool_uses(left), base = ench_strip(left);
    int kind = ench_kind(left), level = ench_level(left), out;

    if (kind == ENCH_NONE) { /* the right one's */
        kind = ench_kind(right);
        level = ench_level(right);
    } else if (kind == ench_kind(right) && level == ench_level(right) && ench_has_levels(kind) &&
               level < ENCH_LEVEL_MAX) {
        level++; /* two the same: one level up */
    }
    out = kind == ENCH_NONE ? base : ench_apply(base, kind, level);
    if (out == BLOCK_AIR)
        return false;
    d->out = out;
    d->count = lcount + rcount + most / 8;
    d->count = d->count > most ? most : d->count;
    d->used = 1;
    d->cost = ANVIL_JOIN_COST + (kind == ENCH_NONE ? 0 : level);
    return d->out != left || d->count != lcount;
}

bool anvil_deal(int left, int lcount, int right, int rcount, AnvilDeal *d)
{
    memset(d, 0, sizeof *d);
    if (!tool_is(left) || tool_kind(left) == TOOL_NONE || right == BLOCK_AIR || lcount <= 0)
        return false;
    if (right == anvil_material(left) ? mend(left, lcount, rcount, d)
        : tool_is(right) && ench_strip(right) == ench_strip(left) ? join(left, lcount, right, rcount, d)
                                                                   : false)
        return true;
    memset(d, 0, sizeof *d);
    return false;
}
