#ifndef FARM_H
#define FARM_H

#include <stdint.h>

/* Row 6-03: farming, as in Minecraft. A hoe (tool.h) tills grass or dirt
 * into farmland (block.h); seeds planted on farmland grow into wheat in
 * four stages, BLOCK_WHEAT to BLOCK_WHEAT_RIPE; ripe wheat breaks into
 * wheat and seeds, and three wheat make bread (recipe.c). Seeds come from
 * short grass too. Pure C, no 3DS calls, so the PC tests run it. */

#define FARM_GRASS_SEEDS 8    /* one short grass in this many drops a seed */
#define FARM_RIPE_SEEDS_MAX 3 /* ripe wheat drops 1 .. this many seeds, with its wheat */

/* How many seeds breaking block at (x, y, z) of the world with this seed
 * drops besides what item_drop_of() gives: short grass one, one in
 * FARM_GRASS_SEEDS of them; ripe wheat 1 to FARM_RIPE_SEEDS_MAX; 0 for
 * anything else (unripe wheat gives back its seed by item_drop_of()). A
 * hash of the seed and the place picks, as item_apple_drops() does. */
int farm_seeds(uint32_t seed, int x, int y, int z, int block);

#endif
