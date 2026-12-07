#ifndef SHEARS_H
#define SHEARS_H
/* ITM-1: shears (ITEM_SHEARS, a tool of no kind of TOOL_SHEARS_USES uses,
 * made of two iron ingots corner to corner). Broken with shears, leaves,
 * the short and tall grass, ferns, large ferns and vines drop themselves, with no apple,
 * sapling or seeds (use.c's broke()). L with them on a sheep with its wool
 * pops 1 .. SHEARS_WOOL_MAX wool of its colour and leaves it shorn, alive
 * (breed.h grows the wool back on grass); each wears the shears one use in
 * a survival world. */
#include <stdbool.h>
#include <stdint.h>

#include "creature.h"
#include "dropped.h"

#define SHEARS_WOOL_MAX 3 /* as Minecraft's 1 .. 3 */

/* What block drops broken with tool: itself if tool is shears and it is a
 * leaf, grass, fern or vine, else BLOCK_AIR (no change). */
int shears_drop(int block, int tool);

/* Shears tool used on c: if c is a grown sheep with its wool, pops 1 ..
 * SHEARS_WOOL_MAX of it (by roll) at c into d and makes it shorn. How many
 * popped: 0 if not. */
int shears_clip(Dropped *d, Creature *c, int tool, uint32_t roll);

#endif
