#ifndef MELON_H
#define MELON_H

#include <stdbool.h>
#include <stdint.h>

#include "world.h"

/* mel- group: pumpkins and melons you can grow, as in Minecraft. Pumpkin
 * seeds (from crafting a pumpkin) or melon seeds (from breaking a melon)
 * planted on farmland (farm.c) grow a stem in four stages (block_stem.h);
 * a full grown stem sets a pumpkin or melon on a free cell beside it, on
 * grass, dirt or farmland, and only one of its kind beside the stem. A
 * melon breaks into MELON_SLICES_MIN .. MELON_SLICES_MAX slices (food,
 * ITEM_MELON_SLICE) and sometimes seeds. Natural patches: trees_melon.c.
 * Pure C, no 3DS calls, so the PC tests run it. */

#define MELON_SLICES_MIN 3
#define MELON_SLICES_MAX 7
#define MELON_SEEDS_MAX 2 /* a broken melon drops 1 .. this many seeds */

/* The stem block (stage 0) the seed item plants, or BLOCK_AIR for any other item. */
int melon_stem_for(int item);
/* The fruit block a stem grows, and the seed item it gives back when broken. */
int melon_fruit_of(int stem);
int melon_seeds_of(int stem);

/* Slices and seeds a broken melon at (x, y, z) of the world with this seed drops. */
int melon_slices(uint32_t seed, int x, int y, int z);
int melon_seed_count(uint32_t seed, int x, int y, int z);

/* A random pick of the stem at (x, y, z), r the dice: a stem below full
 * grown grows a stage; a full grown one sets its fruit on a free cell beside
 * it (over grass, dirt or farmland, air in the cell, no fruit of its kind
 * already beside the stem). True if a block changed, its place in at[0..2]. */
bool melon_grow(World *w, int x, int y, int z, uint32_t r, int at[3]);

#endif
