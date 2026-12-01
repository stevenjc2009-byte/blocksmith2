#ifndef TERRAIN_INPUTS_H
#define TERRAIN_INPUTS_H

/* Shared by source/terrain.c and terrain_grid.c only (fxp- group): the slow
 * inputs a column is made from, worked out at grid points every BIOME_CELL
 * blocks and blended in between (terrain.c says how). */

#include <stdint.h>

#include "terrain.h"
#include "terrain_grid.h"

enum { IN_CONT, IN_EROS, IN_HILL, IN_SWELL, IN_RIVER, IN_MOUNT, IN_PHASE, IN_CRAG,
       IN_TEMP, IN_HUMID, /* the climate (biome.h), only for the blocks, never the height */
       IN_BLEND,
       IN_COAST_SLOPE = IN_BLEND, IN_COUNT };

_Static_assert(IN_COUNT == TERRAIN_INPUTS, "TerrainGrid holds every input");

/* The slow inputs at grid point (x, z) but the climate (never needed for
 * the height). */
void terrain_slow_shape(uint32_t seed, int x, int z, int in[IN_COUNT]);

/* The same, the climate too. */
void terrain_slow_inputs(uint32_t seed, int x, int z, int in[IN_COUNT]);

/* The inputs at (fx, fz) blocks into the cell with grid points g00 (west,
 * north), g10 (east), g01 (south) and g11. A grid point weighted nothing
 * (g10 and g11 when fx is 0) changes nothing but in[IN_COAST_SLOPE]. */
void terrain_blend(const int *g00, const int *g10, const int *g01, const int *g11,
                   int fx, int fz, int in[IN_COUNT]);

/* World column (x, z) from its blended inputs. Its height never reads the
 * climate or in[IN_COAST_SLOPE] (only its kind and blocks do). */
TerrainColumn terrain_make_column(uint32_t seed, int x, int z, const int in[IN_COUNT]);

#endif
