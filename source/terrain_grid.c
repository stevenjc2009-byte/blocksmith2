#include "terrain_grid.h"

#include <string.h>

#include "terrain_inputs.h"

/* fxp- group: a chunk's grid of slow inputs (terrain_grid.h). Each column is
 * blended from the same four grid points, the same way, as terrain_column()
 * blends it, so every column and height comes out the same. */

#define CELL BIOME_CELL
#define SHAPE 1   /* got: the shape inputs only, the climate left 0 */
#define CLIMATE 2 /* got: the climate too */

/* Rounds down for negative a too (C division rounds toward zero). */
static int floor_div(int a, int size)
{
    return a >= 0 ? a / size : -((size - 1 - a) / size);
}

void terrain_grid_init(TerrainGrid *g, uint32_t seed, int cx, int cz)
{
    g->seed = seed;
    g->cx = cx;
    g->cz = cz;
    g->x0 = cx * CHUNK_SIZE - TERRAIN_GRID_LO * CELL;
    g->z0 = cz * CHUNK_SIZE - TERRAIN_GRID_LO * CELL;
    memset(g->got, 0, sizeof g->got);
}

/* Grid point [j][i], worked out as far as need (SHAPE or CLIMATE) if it
 * was not yet: what terrain_slow_shape() or terrain_slow_inputs() gives. */
static const int *point(TerrainGrid *g, int i, int j, int need)
{
    int *in = g->in[j][i];
    int x = g->x0 + i * CELL, z = g->z0 + j * CELL;

    if (g->got[j][i] < need) {
        if (g->got[j][i] == 0) {
            terrain_slow_shape(g->seed, x, z, in);
            in[IN_TEMP] = in[IN_HUMID] = 0;
        }
        if (need == CLIMATE)
            biome_climate_point(g->seed, x, z, &in[IN_TEMP], &in[IN_HUMID]);
        g->got[j][i] = (uint8_t)need;
    }
    return in;
}

/* The blended inputs of column (x, z), from grid points worked out as far as
 * need. Points weighted nothing (on a cell's west or north line) are not
 * worked out when need is SHAPE: they change only in[IN_COAST_SLOPE], which
 * no height reads. False if the grid does not reach (x, z). */
static bool inputs_at(TerrainGrid *g, int x, int z, int need, int in[IN_COUNT])
{
    int gx = floor_div(x, CELL), gz = floor_div(z, CELL);
    int i = gx - g->x0 / CELL, j = gz - g->z0 / CELL, fx = x - gx * CELL, fz = z - gz * CELL;
    const int *p00, *p10, *p01, *p11;

    if (i < 0 || j < 0 || i + 1 >= TERRAIN_GRID_N || j + 1 >= TERRAIN_GRID_N)
        return false;
    p00 = point(g, i, j, need);
    if (need == SHAPE) {
        p10 = fx ? point(g, i + 1, j, need) : p00;
        p01 = fz ? point(g, i, j + 1, need) : p00;
        p11 = fx && fz ? point(g, i + 1, j + 1, need) : fx ? p10 : p01;
    } else {
        p10 = point(g, i + 1, j, need);
        p01 = point(g, i, j + 1, need);
        p11 = point(g, i + 1, j + 1, need);
    }
    terrain_blend(p00, p10, p01, p11, fx, fz, in);
    return true;
}

TerrainColumn terrain_grid_column(TerrainGrid *g, int x, int z)
{
    int in[IN_COUNT];

    if (!inputs_at(g, x, z, CLIMATE, in))
        return terrain_column(g->seed, x, z);
    return terrain_make_column(g->seed, x, z, in);
}

void terrain_grid_chunk_columns(TerrainGrid *g, TerrainColumn out[CHUNK_SIZE][CHUNK_SIZE])
{
    int x0 = g->cx * CHUNK_SIZE, z0 = g->cz * CHUNK_SIZE, x, z;

    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            out[z][x] = terrain_grid_column(g, x0 + x, z0 + z);
}

/* The height of world column (x, z): terrain_height(), shape inputs only. */
static int grid_height(TerrainGrid *g, int x, int z)
{
    int in[IN_COUNT];

    if (!inputs_at(g, x, z, SHAPE, in))
        return terrain_height(g->seed, x, z);
    return terrain_make_column(g->seed, x, z, in).height;
}

void terrain_grid_edge_heights(TerrainGrid *g, const unsigned want[4], int out[4][CHUNK_SIZE])
{
    int x0 = g->cx * CHUNK_SIZE, z0 = g->cz * CHUNK_SIZE, t;

    for (t = 0; t < CHUNK_SIZE; t++) {
        if (want[0] >> t & 1u)
            out[0][t] = grid_height(g, x0 - 1, z0 + t);
        if (want[1] >> t & 1u)
            out[1][t] = grid_height(g, x0 + CHUNK_SIZE, z0 + t);
        if (want[2] >> t & 1u)
            out[2][t] = grid_height(g, x0 + t, z0 - 1);
        if (want[3] >> t & 1u)
            out[3][t] = grid_height(g, x0 + t, z0 + CHUNK_SIZE);
    }
}

void terrain_edge_heights(uint32_t seed, int cx, int cz, const unsigned want[4], int out[4][CHUNK_SIZE])
{
    TerrainGrid g;

    terrain_grid_init(&g, seed, cx, cz);
    terrain_grid_edge_heights(&g, want, out);
}
