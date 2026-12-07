#ifndef ENCHANT_H
#define ENCHANT_H

#include <stdbool.h>
#include <stddef.h>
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
 * enchanted one gets no offers, and cannot be upgraded.
 *
 * Silk Touch (silk.h) has one level and ids of its own, ITEM_SILK + v (item.h,
 * after every other item, so no saved id moves); a pickaxe, shovel or axe
 * may have it, and it is offered only as a table's top offer, rarely (as
 * Minecraft's "very rare", and costing the most). One enchantment a tool
 * is what keeps it and Fortune apart, as Minecraft does.
 *
 * PLAY-9: Fortune (a pickaxe, shovel or axe: more from the ores that drop
 * an item), Knockback and Looting (a sword: hits push further; kills drop
 * more), at levels 1 .. ENCH_LEVEL_MAX, ids of their own (item.h's
 * ITEM_FORTUNE and ITEM_SWORD_ENCH3, after every other item, so no saved
 * id moves); their effects are ench_play.h's. */

enum { ENCH_NONE, ENCH_EFFICIENCY, ENCH_UNBREAKING, ENCH_SHARPNESS, ENCH_SILK_TOUCH,
       ENCH_FORTUNE, ENCH_KNOCKBACK, ENCH_LOOTING }; /* PLAY-9: the last three */

#define ENCH_KINDS 7
#define ENCH_KINDS_LEVELLED 3 /* the first three come at 1 .. ENCH_LEVEL_MAX; Silk Touch at 1 only */
#define ENCH_SILK_COST 3      /* levels of experience Silk Touch costs */
#define ENCH_LEVEL_MAX 3
#define ENCH_VARIANTS (3 * ITEM_TOOL_BASES) /* plain, upgraded once, twice */
#define ENCH_OFFERS 3                       /* offer k: level k + 1, costing k + 1 levels */

_Static_assert(ITEM_ENCH_END - ITEM_ENCH == ENCH_KINDS_LEVELLED * ENCH_LEVEL_MAX * ENCH_VARIANTS, "item.h's range");
_Static_assert(ITEM_SILK_END - ITEM_SILK == ENCH_VARIANTS, "item.h's Silk Touch range");
_Static_assert(ITEM_IRON_SILK - ITEM_IRON_ENCH == ENCH_KINDS_LEVELLED * ENCH_LEVEL_MAX &&
                   ITEM_IRON_ENCH_END == ITEM_IRON_SILK + 1, "item.h's iron pickaxe range (swd-)");
_Static_assert(ITEM_SWORD_ENCH_END - ITEM_SWORD_ENCH == 2 * 2 * ENCH_LEVEL_MAX, "item.h's swords' range (swd-)");
_Static_assert(ITEM_SWORD_ENCH2_END - ITEM_SWORD_ENCH2 == 3 * 2 * ENCH_LEVEL_MAX, "item.h's iron, gold, diamond swords' range (row 9-08)");
_Static_assert(ITEM_FORTUNE_END - ITEM_FORTUNE == (ENCH_VARIANTS + 1) * ENCH_LEVEL_MAX, "item.h's Fortune range (PLAY-9)");
_Static_assert(ITEM_SWORD_ENCH3_END - ITEM_SWORD_ENCH3 == 5 * 2 * ENCH_LEVEL_MAX, "item.h's Knockback, Looting range (PLAY-9)");

typedef struct {
    int kind;  /* ENCH_* */
    int level; /* 1 .. ENCH_LEVEL_MAX */
    int cost;  /* levels of experience it takes (xp.h) */
} EnchOffer;

/* swd-: may id be enchanted? One of the 24 tools (tool_variant()), the
 * iron pickaxe or a plain sword, not enchanted already: the iron pickaxe's
 * and the swords' enchanted ids are ranges of their own (item.h's
 * ITEM_IRON_ENCH and ITEM_SWORD_ENCH, after every other item, so no saved
 * id moves), mapped only in enchant.c, and answer every tool.h question as
 * the plain tool does. */
bool ench_can(int id);

/* id's enchantment, ENCH_NONE for anything not enchanted, and its level
 * (0 for none). */
int ench_kind(int id);
int ench_level(int id);

/* The tool id was before its enchantment; anything else itself. */
int ench_strip(int id);

/* Tool id with kind at level: BLOCK_AIR (0) if id is not a tool that may
 * have it (ench_allowed()), is enchanted already, or level is out of range. */
int ench_apply(int id, int kind, int level);

/* May tool id have kind? Efficiency, Unbreaking, Silk Touch and Fortune on
 * a pickaxe, a shovel or an axe, Sharpness on an axe, Unbreaking alone on a
 * hoe, Sharpness, Unbreaking, Knockback and Looting on a sword (swd-;
 * PLAY-9); nothing on a fishing rod or anything not a tool. */
bool ench_allowed(int id, int kind);

/* The table at (x, y, z)'s three offers for id, with the player at
 * xp_level: offer k at level k + 1 for k + 1 levels, its kind picked from
 * those allowed by a hash of id, the table's place, xp_level and k (the
 * same each time, new after an enchanting), weighted as Minecraft's
 * rarities are (Efficiency 10, Sharpness 10, Unbreaking 5, Knockback 5,
 * Fortune 2, Looting 2; PLAY-9). The top offer
 * (k = 2) may instead be Silk Touch (weight 4), level 1 for ENCH_SILK_COST
 * levels; no other offer is. Returns ENCH_OFFERS, or 0 (out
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
/* Sharpness's hurt in half points, as Minecraft's 0.5 * level + 0.5:
 * 2, 3, 4 for levels I, II, III; ench_damage() is it in whole points, rounded down. */
int ench_damage_half(int id);

/* The kind's name in the font's letters ("EFFICIENCY"); "" for none. */
const char *ench_name(int kind);

/* Is kind shown with a level's numeral (I, II, III)? Not Silk Touch. */
bool ench_has_levels(int kind);

/* kind at level as the table's offer reads, into out (size bytes):
 * "EFFICIENCY II", but "SILK TOUCH" with no numeral. */
void ench_label(int kind, int level, char *out, size_t size);

#endif
