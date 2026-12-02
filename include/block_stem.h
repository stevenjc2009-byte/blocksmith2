#ifndef BLOCK_STEM_H
#define BLOCK_STEM_H

/* Included from block.h, after its ids; kept apart only for block.h's
 * length (mel- group, melon.h). The stems of pumpkins and melons: four
 * stages each, BLOCK_PUMPKIN_STEM .. BLOCK_PUMPKIN_STEM + 3, then the
 * melon's from BLOCK_MELON_STEM. Plants and crops (block_is_plant(),
 * block_is_crop()), on farmland. */

#include <stdbool.h>

#define STEM_STAGES 4

static inline bool block_is_stem(int block)
{
    return block >= BLOCK_PUMPKIN_STEM && block <= BLOCK_STEM_LAST;
}

/* A stem's stage, 0 (just planted) to STEM_STAGES - 1 (full grown). */
static inline int block_stem_stage(int block)
{
    return (block - BLOCK_PUMPKIN_STEM) % STEM_STAGES;
}

/* Is the stem a melon's (not a pumpkin's)? */
static inline bool block_stem_is_melon(int block)
{
    return block >= BLOCK_MELON_STEM;
}

#endif
