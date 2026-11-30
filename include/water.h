#ifndef WATER_H
#define WATER_H

#include <stdbool.h>
#include <stdint.h>

#include "blocktex.h"
#include "world.h"

/* Water (roadmap row 4-01): still, see-through water in seas and rivers.
 * It is not solid (block.h), so the player and light go through it; the
 * aiming ray passes through it (raycast.h), a placed block takes its place
 * (place.h), and it cannot be broken (world.h), held (hotbar.h) or placed.
 * Its triangles are kept apart from the solid ones and drawn after them,
 * blended (water_mesh.h). Pure C, so the PC tests can run it. */

/* A water cell with no water above it is only WATER_TOP high: its surface
 * sits WATER_TOP_TEXELS of the tile's texels up the cell (0.875), a little
 * under the ground beside it, as in Minecraft (about 0.89). A whole number
 * of texels, so the lowered sides show whole rows of the tile. */
#define WATER_TOP_TEXELS 14
#define WATER_TOP ((float)WATER_TOP_TEXELS / (float)BLOCKTEX_TILE)

/* Under water the fog closes in: none out to WATER_FOG_START blocks from
 * the eye, all fog from WATER_FOG_END on (overnight 11-30: water, measured
 * up and down too, gpu_set_fog_under(), so the bottom of a deep sea and
 * the surface far above fade as well). */
#define WATER_FOG_START 1.0f
#define WATER_FOG_END 14.0f

/* Overnight 11-30: water. Deeper under water is darker: the light (and the
 * fog's colour) times water_under_dim(), 1 at the surface, losing
 * WATER_DIM_PER_BLOCK a block of water over the eye, down to WATER_DIM_MIN;
 * and the light under water is tinted WATER_TINT_* (blue-green), so all
 * that is seen through it takes its colour. WATER_DEPTH_MAX cells over the
 * eye are counted at most. */
#define WATER_DIM_PER_BLOCK 0.035f
#define WATER_DIM_MIN 0.4f
#define WATER_DEPTH_MAX 24
#define WATER_TINT_R 0.68f
#define WATER_TINT_G 0.86f
#define WATER_TINT_B 1.0f

/* Row 4-04: water's level, read from its id (block.h). A source
 * (BLOCK_WATER) is level 0; flowing water is level 1 (beside a source) to
 * WATER_LEVEL_MAX (the thinnest); falling water is WATER_FALLING. */
#define WATER_LEVEL_MAX 7
#define WATER_FALLING 8

/* The level of block b: 0 to WATER_FALLING, or -1 if b is not water. */
int water_level(int b);

/* The block of water at level 0 to WATER_FALLING; BLOCK_AIR for any other
 * number. */
int water_block(int level);

/* How much water block b holds, as Minecraft counts it: 8 for a source and
 * for falling water, 8 - n for flowing water at level n, 0 for anything
 * that is not water. Water runs on to a cell with one less. */
int water_amount(int b);

/* How high the top of a water cell of block b sits up its cell when there
 * is no water above it: WATER_TOP for a source, (8 - n) / 9 for flowing
 * water at level n (7/9 down to 1/9), the whole cell (1) for falling
 * water; 0 for anything that is not water. A cell with water above is
 * always full. */
float water_height(int b);

/* Does row[0 .. n - 1] hold any water (block_is_water())? n a multiple of
 * 4; for whole layers of a chunk, four bytes at a time. */
bool water_row_has(const uint8_t *row, int n);

/* Does row[0 .. n - 1] hold any flowing or falling water (water that is not
 * a source)? n a multiple of 4. */
bool water_row_flowing(const uint8_t *row, int n);

/* Is the eye at (x, y, z) under water: in a water cell and below its
 * surface (water_height() up the cell, or the whole cell when there is
 * water above)? */
bool water_eye_under(const World *w, float x, float y, float z);

/* Row 4-04: which way the water in cell (x, y, z) runs, flat, as
 * Minecraft works it out: from each side, the cell's own amount / 9 less
 * the side's (a side that is open, not water, counts the water under it,
 * if any, one cell lower; a solid side counts nothing), added up as a
 * push toward the lower sides, then made one block long. (*fx, *fz) is
 * that, or (0, 0) for still water, for falling water (which only pours
 * down) and for a cell that is not water. */
void water_current(const World *w, int x, int y, int z, float *fx, float *fz);

/* The colour of the fog and the sky under water, 0xRRGGBBAA: a deep blue
 * times the world's light (sky.h: 1 by day, less at night), alpha 0xFF. */
uint32_t water_fog_color(float light);

/* Overnight 11-30: water. How far under the water's surface the eye at
 * (x, y, z) is, in blocks: 0 when it is not under water
 * (water_eye_under()); else up the water cells over it to the top one's
 * surface (water_height()), no more than WATER_DEPTH_MAX cells. */
float water_eye_depth(const World *w, float x, float y, float z);

/* How much of the light is left `depth` blocks under the surface (above). */
float water_under_dim(float depth);

#endif
