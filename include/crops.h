#ifndef CROPS_H
#define CROPS_H

#include <stdbool.h>
#include <stdint.h>

#include "block.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "world.h"

/* PLAY-7: carrots and potatoes, grown as wheat is (farm.h: on farmland,
 * random ticks, slower when dry) but in three stages, planted with the
 * carrot or potato itself; and bone meal, which ripens a crop or grows a
 * sapling's tree at once. Pure C, no 3DS calls, so the PC tests run it. */

#define CROP_ROOTS_MIN 2 /* a ripe carrot or potato plant drops this many .. */
#define CROP_ROOTS_MAX 4 /* .. up to this many, a hash of the place picking */
#define BONE_MEAL_PER_BONE 3

/* Food points (item.c's item_food(), through item_more_food()). */
#define ITEM_CARROT_FOOD 3
#define ITEM_POTATO_FOOD 1
#define ITEM_BAKED_POTATO_FOOD 5

/* The ripe stage of a crop block's kind (wheat, carrots, potatoes) at any
 * stage; BLOCK_AIR for anything else (a melon stem grows its own way). */
int crop_ripe_of(int block);

/* Does block grow a stage when farm_grow() picks it (on farmland): a
 * wheat, carrot or potato plant not yet ripe? */
static inline bool crop_grows(int block)
{
    int ripe = crop_ripe_of(block);

    return ripe != BLOCK_AIR && block < ripe;
}

/* The crop held plants on farmland (its first stage): seeds wheat, a carrot
 * carrots, a potato potatoes; BLOCK_AIR if held plants none of them. */
int crop_planted_by(int held);

/* What a wheat, carrot or potato block breaks into besides farm_seeds()'s:
 * unripe wheat its seed, ripe wheat wheat, a carrot or potato plant its own
 * root at any stage. BLOCK_AIR for any other block. */
int crop_item_of(int block);

/* How many crop_item_of() a broken block drops: CROP_ROOTS_MIN to
 * CROP_ROOTS_MAX for ripe carrots or potatoes (a hash of the seed and the
 * place, the same every time), else 1. */
int crop_drop_count(uint32_t seed, int x, int y, int z, int block);

/* Bone meal on block (x, y, z): a wheat, carrot or potato plant not yet ripe
 * ripens, a sapling grows its tree (salt picks its height, sapling.h). True
 * if the world changed (one bone meal is used up); false leaves it. */
bool crop_bone_meal(World *w, int x, int y, int z, uint32_t salt);

/* L with the chosen slot's bone meal on (x, y, z): crop_bone_meal(), the
 * salt a hash of the place; in a survival world one bone meal is used when
 * it worked. False (nothing used) when the slot holds no bone meal or
 * nothing grew. */
bool crop_use_bone_meal(World *w, Hotbar *hb, const GameRules *r, int x, int y, int z);

/* The icon, food points and furnace result of the PLAY-7 items: -1, 0 and
 * BLOCK_AIR for any other id (item_more.c asks these). */
int crop_item_tile(int id);
int crop_item_food(int id);
int crop_cook(int id);

#endif
