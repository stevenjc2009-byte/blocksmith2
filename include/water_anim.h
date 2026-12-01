#ifndef WATER_ANIM_H
#define WATER_ANIM_H

#include <stddef.h>
#include <stdint.h>

#include "blocktex.h"

/* Overnight 11-30: water. The water moves. Still water's tile (TILE_WATER)
 * shimmers through WATER_ANIM_FRAMES pictures of ripples, and flowing
 * water's (TILE_WATER_FLOW) streaks run down their tile one texel row a
 * picture, round and round. Each picture is drawn in code like every
 * other tile (blocktex.h), all of them once, straight into the order the
 * GPU reads (texswizzle.h); then each time the picture a tile should show
 * changes, only that tile's 256 texels in the block texture are written
 * over, two runs of WATER_ANIM_HALF texels (a tile is four of the GPU's
 * 8 x 8 blocks, two side by side in each of two rows). Nothing in the
 * meshes changes, so it costs no rebuild. Pure C, so the PC tests can run
 * it; gpu.c puts it on the 3DS's texture. */

#define WATER_ANIM_FRAMES 16
#define WATER_STILL_FPS 8  /* ripple pictures a second: the round takes 2 s */
#define WATER_FLOW_FPS 16  /* streak pictures a second: the tile runs by once a second */
#define LAVA_FPS 4          /* fxi-: lava's pictures a second: slower, the round takes 4 s */
#define WATER_ANIM_HALF (8 * BLOCKTEX_TILE) /* texels in each run */

/* What water_anim_update() wrote. */
#define WATER_ANIM_STILL 1
#define WATER_ANIM_FLOW 2
#define WATER_ANIM_LAVA 4 /* fxi- */

/* Texel (x, y) (0 to 15, y down from the top) of picture `frame` (any
 * whole number: it goes round every WATER_ANIM_FRAMES) of still water's
 * ripples and of flowing water's streaks, 0xRRGGBBAA, every texel
 * BLOCKTEX_WATER_ALPHA solid. Picture 0 is what blocktex_build() draws.
 * The streaks of picture f + 1 are those of picture f one row lower, the
 * bottom row coming back in at the top. In source/blocktex_water.c. */
uint32_t blocktex_water_still_texel(int frame, int x, int y);
uint32_t blocktex_water_flow_texel(int frame, int x, int y);

/* fxi-: texel (x, y) of picture `frame` of lava (TILE_LAVA), as above:
 * picture 0 is what blocktex_build() draws. In source/blocktex_ores.c. */
uint32_t blocktex_lava_texel(int frame, int x, int y);

/* The picture to show `ms` milliseconds into the game at fps pictures a
 * second: 0 to WATER_ANIM_FRAMES - 1. */
int water_anim_frame(uint64_t ms, int fps);

/* Where run `half` (0 the tile's top eight rows, 1 its bottom eight) of
 * tile `tile` starts in the GPU's copy of the block texture
 * (tex_swizzle() of blocktex_build(), BLOCKTEX_SIZE across). */
size_t water_anim_half_at(int tile, int half);

/* Bring the two water tiles (fxi-: and lava's, WATER_ANIM_LAVA) in `tiled` (the GPU's copy of the block
 * texture) up to the pictures for `ms`: only a tile whose picture has
 * changed since the last call is written. Returns WATER_ANIM_STILL and
 * WATER_ANIM_FLOW for the tiles written (0 for none). The first call after
 * water_anim_reset() writes both. Nothing else in `tiled` is touched. */
int water_anim_update(uint32_t *tiled, uint64_t ms);

/* The texture was drawn afresh (picture 0): the next update writes both. */
void water_anim_reset(void);

#endif
