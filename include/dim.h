#ifndef DIM_H
#define DIM_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"

/* DIM-1: the dimensions, one row of a table each, instead of a two-value
 * World.dim special-cased where it mattered. A World's dim is the row's
 * index. Home (the world the player starts in) is row 0; every other one
 * is reached from home by a rift and leads back home (under_link.h). A new
 * dimension is a row here plus a generator. Pure C, no 3DS calls, so the
 * PC tests run it. */

enum {
    DIM_HOME,  /* the world above: its own generator, biomes, the day */
    DIM_UNDER, /* the underworld (under.h) */
    DIM_GLASS, /* DIM-5: the Glasswild (glass_gen.h) */
    DIM_COUNT
};

/* Chunk (cx, cz) of a dimension for seed into c (every block; biomes 0). */
typedef void (*DimGen)(Chunk *c, uint32_t seed, int cx, int cz);

/* DIM-14: what a dimension's row lets live there. */
#define DIM_SPAWN_WILD 1u     /* land animals' groups as new land loads (creatures_make_chunk()) */
#define DIM_SPAWN_WATER 2u    /* squid and fish round the player */
#define DIM_SPAWN_MONSTERS 4u /* monsters in the dark (monsters_step()) */
#define DIM_SPAWN_ALL 7u

typedef struct {
    const char *name;   /* the player's name for it */
    const char *folder; /* its files' folder inside the world's; NULL: the world's own */
    DimGen gen;         /* NULL: world_gen_chunk() and the biomes (home) */
    bool day;           /* the day's sky (sky_look()), its weather, clouds, sun and moon */
    /* not day: one look for any time and weather (under_sky()) */
    uint32_t clear;     /* the haze's colour, 0xRRGGBBAA */
    float light;        /* the world's brightness */
    float tint[3];      /* the light's colour, times light */
    float fog;          /* the fog starts this share of the way out */
    bool sky_light;     /* the sky lights cells from above; false: every cell LIGHT_SKY (a haze) */
    bool specks;        /* the air's drifting specks everywhere, not only in caves (hand_air()) */
    bool weather;       /* DIM-9: the weather reaches it (rain, storms, their darker sky, wet farmland); false: dry */
    /* A new rift's floor (under_link.c): the first floor from gate_lo up
     * to gate_hi; gate_lo < 0: the first from the top of the world down.
     * None: gate_else. */
    int gate_lo, gate_hi, gate_else;
    /* DIM-5: if set, a new rift's floor is this instead: the land's own
     * top at column (x, z) plus one (its generator's, so never a spire);
     * and gate_clear more rows of air are cut over the rift's pocket. */
    int (*gate_ground)(uint32_t seed, int x, int z);
    int gate_clear;
    /* DIM-2: the block set in a rift frame's keystone (under_portal.h)
     * that tunes the rift to this dimension; the underworld's is
     * obsidian (any plain frame); home's is none (0). */
    int key;
    /* DIM-14: what lives there (DIM_SPAWN_* bits), and of the monsters
     * made, ghouls in three (the rest crawlers; monster.h). */
    unsigned spawn;
    int ghoul_in_three;
    /* DIM-12: the story's chain (dim_story.h): the dimension this one's
     * key is found in (-1: home, no key), and the clue that says what to
     * look for there, in capitals (the font has no others). */
    int key_from;
    const char *clue;
    /* DIM-17: the crop found there (dim_crop.h): the block that now and
     * then breaks to its seed, the seed, and what it grows into; 0 for none. */
    int crop_from, crop_seed, crop_yield;
} DimInfo;

/* Is dim a row of the table? */
bool dim_ok(int dim);

/* Row dim (home's for one that is not a row). */
const DimInfo *dim_info(int dim);

/* DIM-2: the dimension whose keystone block is block; -1 if none. */
int dim_of_key(int block);

/* DIM-14: does dim's row let all of what (DIM_SPAWN_* bits) live there? */
bool dim_spawns(int dim, unsigned what);

#endif
