#ifndef WATER_LOOK_H
#define WATER_LOOK_H

/* Overnight 11-30: water. How a water surface is turned and in what order
 * the chunks' water is drawn. Pure C, so the PC tests can run it.
 *
 * A sloped top of flowing water (water_mesh.h) shows flowing water's tile
 * (TILE_WATER_FLOW, its streaks sliding down it: water_anim.h) turned so
 * the tile's bottom edge is downhill, so the streaks run the way the water
 * does. Which way is downhill comes from the top's four corner heights,
 * the same corners the faces are built from, snapped to one of eight ways
 * (the four sides and the four corners), as blocky as the rest. A top
 * whose corners are all one height is still: it keeps TILE_WATER, upright. */

#define WATER_DIR_NONE (-1) /* a flat top */
#define WATER_DIRS 8

/* Which way a top runs downhill, from its corner heights h[dx + 2 * dz]
 * (dx, dz 0 or 1 across the cell, as water_mesh.c): 0 to WATER_DIRS - 1,
 * going round from +z (0) through +x (2), -z (4) and -x (6), the odd ones
 * between; WATER_DIR_NONE if it is flat. */
int water_top_dir(const float h[4]);

/* Way `dir`'s step across x and z (each -1, 0 or 1); (0, 0) for
 * WATER_DIR_NONE or a number that is no way. */
void water_dir_step(int dir, int *dx, int *dz);

/* Texture coordinates for top corner (cx, cz) (each 0 or 1) of a top
 * running way `dir`, out of tile coordinates uv (blocktex_tile_uv()
 * order): the tile turned about its middle so its bottom edge faces the
 * way, and for a way across a corner shrunk to the square that fits
 * inside the tile turned that far, so no texel of a tile beside it shows.
 * Way 0 (+z) and WATER_DIR_NONE give the tile upright, as every top face
 * (mesh.h: -z up the picture). */
void water_top_uv(int dir, int cx, int cz, const float uv[4], float out[2]);

/* The order to draw n chunks' water in, the farthest first, so nearer
 * water is mixed over farther: order[0 .. n - 1] gets 0 to n - 1 sorted
 * by how far (x[k], z[k]) (a chunk's middle) is from the eye at (ex, ez),
 * farthest first, ties kept in the order given. Only the first
 * WATER_ORDER_MAX are sorted (a world holds 169 chunks: world.h). */
#define WATER_ORDER_MAX 256
void water_order_far_first(const float x[], const float z[], int n, float ex, float ez,
                           int order[]);

#endif
