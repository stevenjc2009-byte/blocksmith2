#ifndef TREES_INTERNAL_H
#define TREES_INTERNAL_H

/* Shared by source/trees.c, trees_shape.c and trees_plants.c (and trees_cane.c,
 * trees_cocoa.c). */

#include "terrain_grid.h"
#include "trees.h"

/* Where a column's TerrainColumn comes from: the 16 x 16 columns of the chunk
 * at (x0, z0) when cols is not NULL (much quicker), else the chunk's grid
 * when grid is not NULL (quicker, fxp- group), else terrain_column(). */
typedef struct {
    uint32_t seed;
    const TerrainColumn *cols; /* [z * CHUNK_SIZE + x], or NULL */
    int x0, z0;                /* world column of cols[0] */
    TerrainGrid *grid;         /* the grid round that chunk, or NULL */
} TreeCols;

TerrainColumn tree_col(const TreeCols *s, int x, int z);

/* The acacia's lean (one step on x or z), how many blocks it goes straight up
 * before it, and the cactus's height: trees.c needs them to check the ground
 * round the trunk. */
void tree_acacia_lean(const Tree *t, int *dx, int *dz);
int tree_acacia_straight(const Tree *t);
int tree_cactus_height(const Tree *t);

/* Plants in the canvas, after the trees (trees_plants.c). */
void trees_plants(const StructCanvas *cv, const TreeCols *s);

/* Patches of pumpkins and melons, after the plants (trees_melon.c, melon.h). */
void trees_melon(const StructCanvas *cv, const TreeCols *s);

/* itm- group: sugar cane on the ground beside water, before the plants
 * (trees_cane.c, cane.h). */
void trees_cane(const StructCanvas *cv, const TreeCols *s);

/* dye- group: cocoa pods on the n trees t's jungle trees, after their
 * logs and leaves, before the cane and the plants (trees_cocoa.c). */
void trees_cocoa(const StructCanvas *cv, const Tree *t, int n);

/* v0.4.0: vines on jungle trunks and podzol under spruces (trees_more.c),
 * after the trees (and the cocoa), before the cane and the plants. */
void trees_vines(const StructCanvas *cv, const Tree *t, int n);
void trees_podzol(const StructCanvas *cv, const TreeCols *s, const Tree *t, int n);

/* v0.4.0: mud on river banks and lily pads on swamp rivers (trees_wet.c),
 * after the cane, before the plants. */
void trees_wet(const StructCanvas *cv, const TreeCols *s);

#endif
