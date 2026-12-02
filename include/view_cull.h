#ifndef VIEW_CULL_H
#define VIEW_CULL_H

#include <stdbool.h>

#include "mat4.h"
#include "world.h"

/* OPT-1 (12-02): which chunks the camera can see, so meshes_draw() and
 * meshes_draw_water() skip the rest. Pure C, so the PC tests run it.
 *
 * The test is conservative: a box is skipped only when it lies wholly
 * outside one of the view's planes (left, right, top, bottom, near, far),
 * taken from the mvp the frame draws with, the GPU's clip space (-w..w
 * across, -w..0 deep: mat4.h). A box that crosses a plane, or holds the
 * eye, is kept. A chunk's box is its x and z extent, from y 0 to
 * WORLD_HEIGHT, VIEW_CULL_MARGIN bigger all round (plants and shapes that
 * reach a little past their cell, and rounding). */

#define VIEW_CULL_MARGIN 1.0f
/* The most chunks view_cull_seen() takes: every world slot. */
#define VIEW_CULL_MAX (WORLD_SLOTS * WORLD_SLOTS)

/* Is any of the box lo..hi (world blocks, lo <= hi each way) maybe on
 * screen through mvp? False only if it is surely not. */
bool view_cull_box_seen(const Mat4 *mvp, const float lo[3], const float hi[3]);

/* The same for chunk (cx, cz)'s box (above). */
bool view_cull_chunk_seen(const Mat4 *mvp, int cx, int cz);

/* Of the n chunks at[k] = (cx, cz) (n up to VIEW_CULL_MAX), the ones mvp
 * may show: their indices k, in at's order, into seen[]. Returns how many. */
int view_cull_seen(const Mat4 *mvp, const int at[][2], int n, int seen[]);

#endif
