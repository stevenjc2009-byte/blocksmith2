#ifndef SILK_H
#define SILK_H

#include <stdbool.h>

/* Silk Touch (enchant.h's ENCH_SILK_TOUCH), a pickaxe, shovel or axe with it
 * takes a block whole, as Minecraft's does, where it would drop something
 * else or nothing. Pure C, no 3DS calls, so the PC tests run it.
 *
 * Whole: grass and snowy grass, stone (not cobblestone), ice, glass and
 * glass panes, the leaves of every wood, coal ore and diamond ore. What a
 * block drops by itself anyway (iron and gold ore, packed ice, bookshelves,
 * clay, ...) is left alone, and so is what drops nothing even with Silk Touch
 * in Minecraft (short grass, ferns, dead bushes, lava, water), or something
 * else (farmland's dirt, a crop's seed). The tool still has to be able to
 * take the block (tool_harvests(): stone wants a pickaxe), and no experience
 * comes from an ore (use_broke_xp()), no apple or sapling from a leaf. */

/* The block Silk Touch drops for block: BLOCK_AIR where it changes nothing
 * (item_drop_of() stands). */
int silk_drop_of(int block);

/* Does breaking block with id in the hand drop silk_drop_of(block)? */
bool silk_works(int block, int id);

#endif
