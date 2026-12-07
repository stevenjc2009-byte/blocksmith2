#ifndef XP_H
#define XP_H

#include <stdbool.h>

#include "survival.h"

/* sto-: experience, kept in the Survival (survival.h) and saved in
 * world.dat (version 11, save.h). Points come from kills, from taking
 * smelted things out of a furnace and from fishing; xp_need(level) of them
 * make the next level. Levels are spent at the enchanting table
 * (enchant.h). fxi-: mining an ore gives some (xp_for_block()). A death that
 * loses the items (DEATH_NORMAL) loses them too (use.h). Pure C, no 3DS
 * calls, so the PC tests run it. */

#define XP_LEVEL_MAX 999
#define XP_KILL_MONSTER 5 /* a ghoul or crawler */
#define XP_KILL_BOSS 50   /* PLAY-10: the underworld's brute */
#define XP_KILL_ANIMAL 2  /* a pig, cow, sheep or chicken */
#define XP_SMELT 1        /* each thing taken out of a furnace */
#define XP_FISH 2         /* each catch */

/* Points from `level` to the next: 7, 9, 11, ... */
int xp_need(int level);

/* Add n points (none if n <= 0), levelling up through as many levels as
 * they make; at XP_LEVEL_MAX the points stay 0. */
void xp_add(Survival *s, int n);

/* Take `levels` levels: false, with nothing changed, if there are not that
 * many. The points toward the next level are kept. */
bool xp_spend(Survival *s, int levels);

/* fxi-: the points mining block gives (an ore, as in Minecraft): coal
 * and iron ore XP_ORE_COAL, gold XP_ORE_GOLD, diamond XP_ORE_DIAMOND; 0
 * for anything else. */
#define XP_ORE_COAL 1
#define XP_ORE_GOLD 2
#define XP_ORE_DIAMOND 4
#define XP_ORE_LAPIS 3 /* dye-: lapis ore (Minecraft's 2 to 5) */
#define XP_ORE_RED 3   /* circ-: red ore (Minecraft's 1 to 5) */
#define XP_ORE_EMERALD 5 /* vil-: emerald ore (Minecraft's 3 to 7) */
int xp_for_block(int block);

/* The points for killing a creature of this kind (creature.h). */
int xp_for_kill(int kind);

/* Could these have been saved: level 0 .. XP_LEVEL_MAX, points under
 * xp_need(level) (0 at XP_LEVEL_MAX)? */
bool xp_ok(int level, int points);

/* How full the bar to the next level is, 0 .. 1. */
float xp_fill(const Survival *s);

#endif
