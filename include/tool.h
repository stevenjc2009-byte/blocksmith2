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
 * its packing. A drop of a tool (dropped.h) carries the same count.
 *
 * Row 6-07 (kickoff I-23, make tools stronger): any tool can be upgraded
 * twice at a crafting table (recipe.c). An upgraded tool is an item of
 * its own (item.h's ITEM_TOOL_UP1 and ITEM_TOOL_UP2 ranges), so slots,
 * drops and world.dat need nothing new. Each level digs faster (its
 * tool_speed() goes up by half the plain tool's), lasts longer
 * (TOOL_UP_USES()) and hits a creature one harder. */

enum { TOOL_NONE, TOOL_PICKAXE, TOOL_AXE, TOOL_SHOVEL, TOOL_HOE, TOOL_SWORD };

#define TOOL_WOOD_USES 59   /* as in Minecraft */
#define TOOL_STONE_USES 131
#define TOOL_WOOD_SPEED 2   /* how many times faster than a hand, on its blocks */
#define TOOL_STONE_SPEED 4
#define TOOL_IRON_USES 250  /* cav- group: the iron pickaxe, as in Minecraft */
#define TOOL_IRON_SPEED 6
#define TOOL_LEVEL_MAX 2 /* row 6-07: upgraded twice at most */
#define TOOL_ROD_USES 64 /* sto-: a fishing rod (fish.h), a tool of no kind */
#define TOOL_FLINT_STEEL_USES 64 /* PLAY-3: flint and steel (fire.h), a tool of no kind, as Minecraft's */
#define TOOL_SHEARS_USES 238 /* ITM-1: shears (shears.h), a tool of no kind, as Minecraft's */
/* swd- group: the wood and stone swords, TOOL_WOOD_USES and TOOL_STONE_USES
 * uses as Minecraft's, made of two planks or cobblestone on a stick
 * (recipe.c). A sword digs nothing faster but a cobweb (tool_sword_web()),
 * and hits a creature harder (creature_damage()). Not upgraded
 * (tool_variant() is -1 for one); enchanted only with Sharpness or
 * Unbreaking, in ids of its own (enchant.h's ench_can()). */
#define TOOL_IRON_SWORD_USES 250   /* row 9-08: the iron, gold and diamond swords, as Minecraft's */
#define TOOL_GOLD_SWORD_USES 32
#define TOOL_DIAMOND_SWORD_USES 1561
/* A slot's count is a byte in world.dat, so a diamond sword's 1561 uses are
 * kept as TOOL_DIAMOND_SWORD_UNITS counts of TOOL_DIAMOND_SWORD_PER_UNIT uses
 * each (7 * 223 = 1561): a use takes a count one time in seven
 * (ench_wears(), by the enchanting's own random numbers). */
#define TOOL_DIAMOND_SWORD_PER_UNIT 7
#define TOOL_DIAMOND_SWORD_UNITS (TOOL_DIAMOND_SWORD_USES / TOOL_DIAMOND_SWORD_PER_UNIT)
#define TOOL_SWORD_BLOCK_WEAR 2 /* swd-: uses a sword loses a block broken, as Minecraft's (a hit: 1) */
#define TOOL_SWORD_WEB_TIME 0.4f /* seconds a sword takes a cobweb in, as Minecraft's (20 s by hand) */
/* A tool's uses at level (0 .. TOOL_LEVEL_MAX), from base, the plain
 * tool's: +45% a level (wood 59, 85, 112; stone 131, 189, 248), all under
 * 256, a slot's count byte in world.dat. */
#define TOOL_UP_USES(base, level) ((base) + (base) * (level) * 45 / 100)

/* Is id one of the tools (item.h)? */
bool tool_is(int id);

/* What kind of tool id is: TOOL_PICKAXE, TOOL_AXE, TOOL_SHOVEL, TOOL_HOE or
 * TOOL_SWORD (swd-);
 * TOOL_NONE for anything that is not a tool (a block, an apple, air). */
int tool_kind(int id);

/* How many times faster than a hand id digs the blocks its kind is for:
 * TOOL_WOOD_SPEED or TOOL_STONE_SPEED, plus half that a level (row 6-07:
 * wood 2, 3, 4; stone 4, 6, 8); 1 for anything that is not a tool. */
int tool_speed(int id);

/* How many uses a new id has: TOOL_UP_USES() of TOOL_WOOD_USES or
 * TOOL_STONE_USES at its level; 0 for anything that is not a tool. The
 * iron, gold and diamond swords (row 9-08) have their own: 250, 32 and
 * TOOL_DIAMOND_SWORD_UNITS counts (see above). */
int tool_uses(int id);

/* Row 6-07: how many times id has been upgraded, 0 .. TOOL_LEVEL_MAX; 0
 * for a plain tool or anything that is not a tool. */
int tool_level(int id);

/* The plain tool id is an upgrade of (itself, for a plain tool); id itself
 * for anything that is not a tool. */
int tool_base(int id);

/* What upgrading id makes: the same tool a level up; 0 (BLOCK_AIR) for a
 * tool at TOOL_LEVEL_MAX or anything that is not a tool. */
int tool_upgrade(int id);

/* sto-: tool id's place among the 24 tools, 0 .. 3 * ITEM_TOOL_BASES - 1
 * (the plain ones in tool_base() order, then those upgraded once, then
 * twice); -1 for anything else: not a tool, a fishing rod, or a tool
 * enchanted already (enchant.h). tool_from_variant() is the way back
 * (BLOCK_AIR out of range). */
int tool_variant(int id);
int tool_from_variant(int v);

/* Is id a wooden tool (upgraded or not), which a furnace burns? */
bool tool_wooden(int id);

/* The kind of tool block is quicker to dig with: a pickaxe for stone,
 * cobblestone (mossy too), sandstone, every terracotta and ice; an axe for
 * planks and every log; a shovel for dirt, grass (snowy too), sand (red
 * too), gravel and snow; TOOL_NONE for anything else. */
int tool_wants(int block);

/* Does block drop only when a pickaxe breaks it? Stone, cobblestone (mossy
 * too), sandstone, every terracotta and every ore (cav- group). */
bool tool_needed(int block);

/* cav- group: how good a pickaxe id is: 1 wood, 2 stone, 3 iron (an
 * upgrade keeps its plain tool's); 0 for anything that is not a pickaxe. */
int tool_tier(int id);

/* cav- group: the least tool_tier() a pickaxe needs for block to drop:
 * 3 (iron) for gold and diamond ore, 2 (stone) for iron ore, 1 for every
 * other block tool_needed() names; 0 for the rest. */
int tool_tier_needed(int block);

/* Does breaking block with id in the hand drop it (item.h's
 * item_drop_of())? Always, unless block needs a pickaxe (tool_needed())
 * and id is not one, or not a good enough one (tool_tier_needed()). */
bool tool_harvests(int block, int id);

/* swd-: is block a cobweb and id a sword? Then it breaks in
 * TOOL_SWORD_WEB_TIME and drops a string (ITEM_STRING), as Minecraft's;
 * with anything else it is slow and drops nothing. */
bool tool_sword_web(int block, int id);

#endif
