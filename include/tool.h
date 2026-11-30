#ifndef TOOL_H
#define TOOL_H

#include <stdbool.h>

/* Tools (roadmap row 5-08, kickoff P-4): a pickaxe, an axe and a shovel,
 * each of wood or of stone, made at the crafting grid (recipe.c). One in
 * the chosen hotbar slot digs the blocks it is made for faster, and every
 * block with a mining time it breaks wears it by one use; the last use
 * breaks it. Stone, cobblestone, sandstone and terracotta drop nothing
 * unless a pickaxe breaks them, and take much longer without one, as in
 * Minecraft. Row 6-03 adds the hoe, wood and stone, which tills grass or
 * dirt into farmland (farm.h) and digs nothing faster. Pure C, no 3DS
 * calls, so the PC tests run it.
 *
 * A tool never stacks: its slot's count (hotbar.h) is how many uses it has
 * left, 1 .. tool_uses(), so world.dat keeps the wear with no change to
 * its packing. A drop of a tool (dropped.h) carries the same count. */

enum { TOOL_NONE, TOOL_PICKAXE, TOOL_AXE, TOOL_SHOVEL, TOOL_HOE };

#define TOOL_WOOD_USES 59   /* as in Minecraft */
#define TOOL_STONE_USES 131
#define TOOL_WOOD_SPEED 2   /* how many times faster than a hand, on its blocks */
#define TOOL_STONE_SPEED 4

/* Is id one of the tools (item.h)? */
bool tool_is(int id);

/* What kind of tool id is: TOOL_PICKAXE, TOOL_AXE, TOOL_SHOVEL or TOOL_HOE;
 * TOOL_NONE for anything that is not a tool (a block, an apple, air). */
int tool_kind(int id);

/* How many times faster than a hand id digs the blocks its kind is for:
 * TOOL_WOOD_SPEED or TOOL_STONE_SPEED; 1 for anything that is not a tool. */
int tool_speed(int id);

/* How many uses a new id has: TOOL_WOOD_USES or TOOL_STONE_USES; 0 for
 * anything that is not a tool. */
int tool_uses(int id);

/* The kind of tool block is quicker to dig with: a pickaxe for stone,
 * cobblestone (mossy too), sandstone, every terracotta and ice; an axe for
 * planks and every log; a shovel for dirt, grass (snowy too), sand (red
 * too), gravel and snow; TOOL_NONE for anything else. */
int tool_wants(int block);

/* Does block drop only when a pickaxe breaks it? Stone, cobblestone (mossy
 * too), sandstone and every terracotta. */
bool tool_needed(int block);

/* Does breaking block with id in the hand drop it (item.h's
 * item_drop_of())? Always, unless block needs a pickaxe (tool_needed())
 * and id is not one. */
bool tool_harvests(int block, int id);

#endif
