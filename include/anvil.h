#ifndef ANVIL_H
#define ANVIL_H
/* PLAY-9: an anvil (BLOCK_ANVIL, three iron blocks over an iron ingot over
 * three ingots) mends and joins tools for levels of experience (xp.h).
 * Pure C, so the PC tests run it; its screen is anvil_ui.h's.
 *
 * Mending: a worn tool and what it is made of (planks, cobblestone, iron or
 * gold ingots, diamonds) gives back a quarter of its uses per one, as many
 * as it needs, a level each. Joining: two of the same tool (enchanted or
 * not) make one with both their uses left and an eighth more, at most a new
 * one's; it keeps the left one's enchantment, else takes the right one's,
 * and two the same at the same level go one level up (to ENCH_LEVEL_MAX),
 * for ANVIL_JOIN_COST levels and the enchantment's level more. One
 * enchantment a tool, as enchant.h has it. */
#include <stdbool.h>

#define ANVIL_JOIN_COST 2 /* levels a join costs before its enchantment's level */
#define ANVIL_MEND_PARTS 4 /* each piece of the stuff mends one part in this many */

typedef struct {
    int out;   /* the tool made */
    int count; /* its uses left (tool.h) */
    int used;  /* how many of the right slot it takes */
    int cost;  /* levels of experience */
} AnvilDeal;

/* What a tool is mended with: BLOCK_PLANKS, BLOCK_COBBLESTONE,
 * ITEM_IRON_INGOT, ITEM_GOLD_INGOT or ITEM_DIAMOND; BLOCK_AIR for anything
 * that wears but is made of none of them (a rod, flint and steel, shears)
 * or that is not a tool. */
int anvil_material(int id);

/* What the anvil makes of left (lcount uses left) and right (rcount of it,
 * or its uses left): true and *d, else false (d cleared) when they make
 * nothing new. */
bool anvil_deal(int left, int lcount, int right, int rcount, AnvilDeal *d);

#endif
