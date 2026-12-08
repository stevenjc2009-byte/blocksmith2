#ifndef GLASS_GEN_H
#define GLASS_GEN_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"

/* DIM-5: the Glasswild's land (dim.h's DIM_GLASS row). Rolling sand over
 * sandstone and stone, under the day's sky, with spires of glass standing
 * out of it, each tipped with a glow crystal. Everything is a pure function
 * of the world column, so chunks meet without seams and any thread can
 * make any chunk. Existing blocks only. Pure C, no 3DS calls, so the PC
 * tests run it. */

#define GLASS_GROUND_LO 44   /* the sand's top runs from here ... */
#define GLASS_GROUND_SPAN 12 /* ... to here more (exclusive) */
#define GLASS_CELL 12        /* one spire at most in each GLASS_CELL x GLASS_CELL of columns */
#define GLASS_SPIRE_ONE_IN 3 /* a cell has one, one time in this many */
#define GLASS_SPIRE_MIN 8    /* a spire's height over its ground, glass ... */
#define GLASS_SPIRE_SPAN 10  /* ... to this much more */

/* The sand's top at column (x, z): the highest ground block's y. */
int glass_ground(uint32_t seed, int x, int z);

/* The top of the spire over column (x, z) (the column's highest block),
 * or -1 if none stands there; *tip: that block is the spire's glow crystal
 * (its middle column), not glass (its sides, a third lower). */
int glass_spire_top(uint32_t seed, int x, int z, bool *tip);

/* Chunk (cx, cz) of the Glasswild (a DimGen, dim.h). */
void glass_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz);

#endif
