#ifndef ARMOR_H
#define ARMOR_H

#include <stdbool.h>

#include "dropped.h"
#include "gamemode.h"
#include "hotbar.h"

/* PLAY-1: armor. Twelve items (leather, iron, diamond; helmet, chestplate,
 * leggings, boots), each worn in its own place; using one in a survival
 * world puts it on (a piece already there goes back into the hand's slot).
 * Worn armor takes off 4 hundredths of a monster's hit for each defence
 * point, Minecraft's rate (leather 1/3/2/1, iron 2/6/5/2, diamond 3/8/6/3);
 * a hit still always costs a half heart at least. Lava, drowning and falls
 * are not softened. No wear and tear. What is worn is kept in armor.dat
 * (save_armor.h), is spilled by a death under DEATH_NORMAL and kept under
 * DEATH_KEEP_ITEMS, like the inventory. Pure C, no 3DS calls. */

#define ARMOR_PLACES 4 /* helmet, chestplate, leggings, boots */
#define ARMOR_KINDS 3  /* leather, iron, diamond */
#define ARMOR_POINT_PCT 4 /* the percent each defence point takes off a hit */

enum { ARMOR_HEAD, ARMOR_CHEST, ARMOR_LEGS, ARMOR_FEET };
enum { ARMOR_LEATHER, ARMOR_IRON, ARMOR_DIAMOND };

typedef struct {
    int worn[ARMOR_PLACES]; /* the item worn in each place, 0 none */
} Armor;

/* Is id one of the twelve? Its place (ARMOR_HEAD ..) and kind (ARMOR_LEATHER ..),
 * -1 for anything else; the item for a place and kind; its defence points. */
bool armor_is(int id);
int armor_place(int id);
int armor_kind(int id);
int armor_item(int kind, int place);
int armor_points(int id);

/* Nothing worn. */
void armor_init(Armor *a);

/* The defence points worn, 0 .. 20. */
int armor_total(const Armor *a);

/* The half hearts a hit of damage costs through what is worn: ARMOR_POINT_PCT
 * of it off per point, rounded to the nearest, never under 1 for a hit and
 * never more than the hit. */
int armor_reduce(const Armor *a, int damage);

/* Survival worlds only: the held item, if it is a piece of armor, goes on;
 * a piece already worn in its place takes its slot in the hand. True if it
 * was armor (so the use is spent). */
bool armor_wear(Armor *a, Hotbar *hb, const GameRules *r);

/* A death: the worn pieces fall at (x, y, z) and are taken off, in a
 * survival world under DEATH_NORMAL; otherwise they stay on. */
void armor_spill(Armor *a, Dropped *d, const GameRules *r, float x, float y, float z);

/* The game's own, as stats_live() is. */
Armor *armor_live(void);

/* A monster's hit of damage through the game's worn armor. */
int armor_hit(int damage);

#endif
