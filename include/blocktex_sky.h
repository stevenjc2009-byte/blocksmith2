#ifndef BLOCKTEX_SKY_H
#define BLOCKTEX_SKY_H

#include <stdbool.h>
#include <stdint.h>

/* Split out of blocktex.h (which includes it) to keep that under 400 lines. */

/* The sun and the moon's SKY_MOON_DAYS phases as 32 x 32 pictures
 * (overnight 11-30: lighting; blocktex_sky.c), each a 2 x 2 block of tiles
 * past TILE_COUNT that blocktex_build() draws them into. `which` is
 * BLOCKTEX_SKY_SUN, or BLOCKTEX_SKY_MOON + a phase (0 full .. 4 new .. 7). */
#define BLOCKTEX_SKY_PIC 32
#define BLOCKTEX_SKY_SUN 0
#define BLOCKTEX_SKY_MOON 1
#define BLOCKTEX_SKY_PICS 9

/* The top left tile of a picture's block (the sun's for a `which` out of range). */
int blocktex_sky_tile(int which);

/* Texture coordinates of a whole picture, as blocktex_tile_uv(). */
void blocktex_sky_uv(int which, float uv[4]);

/* Texel (x, y) (0 .. BLOCKTEX_SKY_PIC - 1 from the top left) of the sun and
 * of moon phase `phase`, 0xRRGGBBAA; alpha 0 off the disc. */
uint32_t blocktex_sun32_texel(int x, int y);
uint32_t blocktex_moon32_texel(int phase, int x, int y);

/* The texel at (ax, ay) of the whole picture, if it is in one of those
 * blocks: written to *out, and true. */
bool blocktex_sky_texel(int ax, int ay, uint32_t *out);

#endif
