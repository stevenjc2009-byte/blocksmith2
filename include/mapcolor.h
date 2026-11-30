#ifndef MAPCOLOR_H
#define MAPCOLOR_H

/* The map's colours (roadmap row 7-04): a small table of one colour for each
 * block as seen from above, and the relief shading. Pure C. */

#define MAP_UNSEEN_R 8 /* a column never seen: near-black */
#define MAP_UNSEEN_G 8
#define MAP_UNSEEN_B 12

/* The colour of block `block` seen from above, into rgb[3] (0..255). Leaves
 * green, water blue, sand pale, snow white; a block with no colour of its
 * own is grey. Flowers are the grass they stand in. */
void map_block_rgb(int block, int rgb[3]);

/* The relief shade of a colour: step +1 one shade lighter, -1 one shade
 * darker, 0 as it is. rgb[3] in and out. */
void map_shade(int rgb[3], int step);

/* The step for a column of height h whose neighbour on its -Z side is
 * height_north: +1 if it is higher, -1 if lower, 0 if level. */
int map_relief(int h, int height_north);

#endif
