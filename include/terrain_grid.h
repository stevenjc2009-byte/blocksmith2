#ifndef TERRAIN_GRID_H
#define TERRAIN_GRID_H

#include <stdint.h>

#include "chunk.h"
#include "terrain.h"

/* fxp- group: the slow inputs of a new chunk and the land round it, kept
 * while world_gen_chunk() makes it, so the ground, the trees that reach it
 * from next door and the caves' look past its sides (terrain_edge_heights())
 * share each grid point instead of each working it out again. Every column
 * and height is exactly what terrain_column() gives; only quicker. Holds
 * the grid points from TERRAIN_GRID_LO cells before the chunk's first
 * column to past TERRAIN_GRID_LO cells after its last, each worked out the
 * first time it is needed. Pure C, about 7.5 KB: kept on the stack. */

#define TERRAIN_INPUTS 11 /* the slow inputs of a grid point (terrain_inputs.h) */
#define TERRAIN_GRID_LO 4 /* grid cells kept either side of the chunk */
#define TERRAIN_GRID_N (CHUNK_SIZE / BIOME_CELL + 2 * TERRAIN_GRID_LO + 1) /* points a side */

typedef struct {
    uint32_t seed;
    int cx, cz;                                     /* the chunk */
    int x0, z0;                                     /* world column of grid point [0][0] */
    uint8_t got[TERRAIN_GRID_N][TERRAIN_GRID_N];    /* [z][x]: 0 not yet, 1 shape, 2 climate too */
    int in[TERRAIN_GRID_N][TERRAIN_GRID_N][TERRAIN_INPUTS];
} TerrainGrid;

/* Start an empty grid round chunk (cx, cz) of the seed. */
void terrain_grid_init(TerrainGrid *g, uint32_t seed, int cx, int cz);

/* World column (x, z): the same as terrain_column(), from the grid when it
 * reaches (x, z). */
TerrainColumn terrain_grid_column(TerrainGrid *g, int x, int z);

/* Every column of the grid's chunk: the same as terrain_chunk_columns(). */
void terrain_grid_chunk_columns(TerrainGrid *g, TerrainColumn out[CHUNK_SIZE][CHUNK_SIZE]);

/* The heights just past each side of the grid's chunk: the same as
 * terrain_edge_heights() (terrain.h says which go where). */
void terrain_grid_edge_heights(TerrainGrid *g, const unsigned want[4], int out[4][CHUNK_SIZE]);

/* Fill the grid's chunk c with its ground and give its columns: the same as
 * terrain_fill_chunk_columns() (terrain_fill.c). */
void terrain_fill_chunk_grid(Chunk *c, TerrainGrid *g, TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE]);

#endif
