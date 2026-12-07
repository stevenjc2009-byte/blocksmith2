#ifndef FARM_H
#define FARM_H

#include <stdbool.h>
#include <stdint.h>

#include "world.h"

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

/* What farm_use() did (row 6-03b). */
#define FARM_NONE 0    /* nothing: the hand does what it would anyway */
#define FARM_TILLED 1  /* the block became farmland */
#define FARM_PLANTED 2 /* wheat (stage 0) went in the cell over it */

/* L on block (x, y, z) with held (the chosen slot's id) in the hand: a
 * hoe on grass, snowy grass or dirt tills it to farmland; seeds on
 * farmland plant wheat over it. Either only with air over the block, as
 * in Minecraft. Changes the world and says which; FARM_NONE leaves it. */
int farm_use(World *w, int held, int x, int y, int z);

/* Row 6-03c: wheat grows. As in Minecraft's random ticks, cells of the
 * chunks round the player are picked at random; wheat picked with
 * farmland under it grows one stage. Each cell is picked about once every
 * FARM_STAGE_SECONDS, so a crop takes about that long a stage, ripe in
 * three. Crops in chunks out of reach wait till the player comes back. */
#define FARM_STAGE_SECONDS 90
/* Water (as in Minecraft): farmland is wet with water in a cell within
 * FARM_WET_RANGE blocks sideways, at its level or the one above, or with
 * rain falling (FarmClock.rain). Dry farmland with nothing growing on it
 * dries back to dirt when picked; a crop on dry farmland stays, but grows
 * only one pick in FARM_DRY_ODDS as often. */
#define FARM_WET_RANGE 4
#define FARM_DRY_ODDS 3
/* MECH-15: light. A crop (wheat, a stem) grows at full pace only with light:
 * open sky over it (glass counts) or a torch of FARM_LIGHT_TORCH or more
 * about; in the dark, under a roof and away from torches, it grows only one
 * pick in FARM_DRY_ODDS as often (together with dry: not slower still). */
#define FARM_LIGHT_TORCH 6
#define FARM_REACH 2           /* chunks round the player's: 5 x 5 */
#define FARM_SAMPLES_MAX 4096  /* cells a chunk a call at most (a long frame) */

typedef struct {
    uint32_t rng; /* picks the cells */
    float carry;  /* the part of a pick owed from the last call */
    bool rain;    /* it is raining: every farmland is wet (the caller sets it) */
} FarmClock;

void farm_clock_init(FarmClock *f, uint32_t seed);

/* MECH-15: does the crop in cell (x, y, z) have light (see FARM_LIGHT_TORCH)? */
bool farm_lit(const World *w, int x, int y, int z);

/* Is the farmland at (x, y, z) wet: rain, or water within FARM_WET_RANGE? */
bool farm_wet(const World *w, bool rain, int x, int y, int z);

/* dt seconds of growth, the player in chunk (pcx, pcz). Changes one block
 * at most, a crop growing or dry farmland drying to dirt: true and its
 * block in at[0..2] (x, y, z) for its chunk to be rebuilt; false if none
 * changed. */
bool farm_grow(FarmClock *f, World *w, int pcx, int pcz, float dt, int at[3]);

#endif
