#ifndef ITEMMODEL_H
#define ITEMMODEL_H

#include <stdint.h>

#include "blocktex.h"
#include "mesh.h"

/* Row 9-05: a flat item (a tool, a stick, food, a dye...) held in the hand
 * as Minecraft draws it: its 16 x 16 tile pulled out into a thin 3D shape.
 * The model fills the unit square round the origin (x right, y up, the
 * tile's top edge at +y), ITEMMODEL_THICK deep (z from +half to -half). It
 * has a front (+z) and a back (-z) quad for each horizontal run of opaque
 * texels, and an edge strip wherever an opaque texel meets a see-through
 * one (or the tile's border), so it has the tile's outline and nothing
 * else. Every face is wound counter-clockwise from outside. t is 0 on
 * every vertex; the colour is 1 on the front and back, a little less on
 * the edges. Pure C, so the PC tests run it.
 *
 * A tile with so many runs and edges that it would pass ITEMMODEL_MAX_VERTS
 * (a dither) comes out as one whole front and back quad alone. */

#define ITEMMODEL_THICK (1.0f / 16.0f)
/* Every tile of the atlas, past TILE_COUNT too: item art lives in the later rows. */
#define ITEMMODEL_TILES (BLOCKTEX_PER_ROW * BLOCKTEX_PER_ROW)
#define ITEMMODEL_MAX_VERTS 1536
#define ITEMMODEL_EDGE_SHADE 0.8f

/* Build tile `tile` of atlas (BLOCKTEX_SIZE square, 0xRRGGBBAA; a texel
 * with alpha under 0x80 is see-through) into out, room for max vertices.
 * Returns the vertices written: 0 for a tile with nothing opaque. */
int itemmodel_build(const uint32_t *atlas, int tile, MeshVertex *out, int max);

/* The atlas the cache builds from (main.c's), which also forgets every
 * model built; itemmodel_flush() does that alone (a texture pack or look
 * changed the pictures). */
void itemmodel_use_atlas(const uint32_t *atlas);
void itemmodel_flush(void);

/* Tile's model, built the first time and the same pointer after, until a
 * flush; *n its vertices (0 and NULL for a tile out of range, no atlas, or
 * nothing opaque). */
const MeshVertex *itemmodel_get(int tile, int *n);

/* How many models itemmodel_get() has built since start-up (tests). */
int itemmodel_builds(void);

#endif
