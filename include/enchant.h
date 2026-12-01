#ifndef ENCHANT_H
#define ENCHANT_H

#include <stdbool.h>
#include <stdint.h>

#include "item.h"

/* sto-: enchanting at an enchanting table (BLOCK_ENCHANT_TABLE). Pure C,
 * no 3DS calls, so the PC tests run it.
 *
 * An enchanted tool is an id of its own in item.h's ITEM_ENCH range, as an
 * upgraded one is (tool.h): ITEM_ENCH + ((kind - 1) * ENCH_LEVEL_MAX +
 * level - 1) * ENCH_VARIANTS + v, v the tool's place among the 24 tools
 * (tool_variant()). So a slot, a drop, a chest and every save keep it with
 * no change to their packing, and its count stays its uses left. Every
 * tool.h question about it is answered as for the tool it was made from.
 *
 * Efficiency digs faster (tool_speed() + level * level + 1), Unbreaking
 * wears it only one use in level + 1 (ench_wears()), Sharpness hits a
 * creature level harder (creature_damage()). One enchantment a tool: an
 * enchanted one gets no offers, and cannot be upgraded. */

enum { ENCH_NONE, ENCH_EFFICIENCY, ENCH_UNBREAKING, ENCH_SHARPNESS };

#define ENCH_KINDS 3
#define ENCH_LEVEL_MAX 3
#define ENCH_VARIANTS (3 * ITEM_TOOL_BASES) /* plain, upgraded once, twice */
#define ENCH_OFFERS 3                       /* offer k: level k + 1, costing k + 1 levels */

_Static_assert(ITEM_ENCH_END - ITEM_ENCH == ENCH_KINDS * ENCH_LEVEL_MAX * ENCH_VARIANTS, "item.h's range");

typedef struct {
    int kind;  /* ENCH_* */
    int level; /* 1 .. ENCH_LEVEL_MAX */
    int cost;  /* levels of experience it takes (xp.h) */
} EnchOffer;

/* id's enchantment, ENCH_NONE for anything not enchanted, and its level
 * (0 for none). */
int ench_kind(int id);
int ench_level(int id);

/* The tool id was before its enchantment; anything else itself. */
int ench_strip(int id);

/* Tool id with kind at level: BLOCK_AIR (0) if id is not a tool that may
 * have it (ench_allowed()), is enchanted already, or level is out of range. */
int ench_apply(int id, int kind, int level);

/* May tool id have kind? Efficiency and Unbreaking on a pickaxe, a shovel
 * or an axe, Sharpness on an axe, Unbreaking alone on a hoe; nothing on a
 * fishing rod or anything not a tool. */
bool ench_allowed(int id, int kind);

/* The table at (x, y, z)'s three offers for id, with the player at
 * xp_level: offer k at level k + 1 for k + 1 levels, its kind picked from
 * those allowed by a hash of id, the table's place, xp_level and k (the
 * same each time, new after an enchanting). Returns ENCH_OFFERS, or 0 (out
 * cleared) for anything that cannot be enchanted. */
int ench_offers(int id, int x, int y, int z, int xp_level, EnchOffer out[ENCH_OFFERS]);

/* Does a use of id wear it? Always, but with Unbreaking only one time in
 * level + 1, by a random number of the enchanting's own (ench_seed()). */
bool ench_wears(int id);
void ench_seed(uint32_t seed);

/* What id's enchantment adds to its digging speed (Efficiency) and to the
 * hurt a hit does (Sharpness); 0 for anything else. */
int ench_speed(int id);
int ench_damage(int id);

/* The kind's name in the font's letters ("EFFICIENCY"); "" for none. */
const char *ench_name(int kind);

#endif
