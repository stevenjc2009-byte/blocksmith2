#ifndef TOOL_MORE_H
#define TOOL_MORE_H

#include <stdbool.h>

#include "tool.h"

/* ITM-13: the iron, gold and diamond axes, shovels and hoes (item.h's
 * ITEM_IRON_AXE .. ITEM_DIAMOND_HOE, nine ids in a row: axes, shovels, hoes,
 * each iron, gold, diamond). They are tools as the others (tool.h): they dig
 * and till as the stone ones do, faster (iron TOOL_IRON_SPEED, diamond
 * TOOL_DIAMOND_SPEED, gold TOOL_GOLD_SPEED, quickest but weakest) and last
 * longer (TOOL_IRON_USES, TOOL_GOLD_USES, the diamond ones' TOOL_DIAMOND_UNITS
 * counts of 7 uses, as the diamond sword's). None burns in a furnace, is
 * upgraded at a crafting table, or is enchanted. Pure C, no 3DS calls, so the
 * PC tests run it; tool.c, enchant.c and item.c ask these. */

#define TOOL_DIAMOND_SPEED 8 /* as Minecraft's: wood 2, stone 4, iron 6, diamond 8, gold 12 */
#define TOOL_GOLD_SPEED 12
#define TOOL_GOLD_USES 32
#define TOOL_DIAMOND_USES 1561
#define TOOL_DIAMOND_UNITS (TOOL_DIAMOND_USES / TOOL_DIAMOND_SWORD_PER_UNIT) /* 223, a count byte's worth */

/* Is id one of the nine? */
bool tool_more_is(int id);

/* Its tool.h kind (TOOL_AXE, TOOL_SHOVEL, TOOL_HOE); TOOL_NONE for any other. */
int tool_more_kind(int id);

/* How many times faster than a hand it digs, and its slot count when new
 * (0 for any other id). */
int tool_more_speed(int id);
int tool_more_uses(int id);

/* Is it a diamond one, whose count is a seventh of its uses (ench_wears())? */
bool tool_more_diamond(int id);

/* The tile of its icon (item_more_tiles.h); -1 for any other id. */
int tool_more_tile(int id);

#endif
