#ifndef TEST_ITEM_MORE_H
#define TEST_ITEM_MORE_H

/* The v0.4.0 item picks' tests (tests/test_item_more*.c). */
void test_item_more(void);
void test_item_more2(void); /* the drops: feather, egg */
void test_item_more3(void); /* the foods: golden apple, cookie, fish */
void test_item_more4(void); /* the milk bucket */
void test_item_more5(void); /* the clock */
void test_item_more6(void); /* the iron, gold and diamond axes, shovels and hoes */
void test_item_more7(void); /* the zoom lens */
void test_item_more8(void); /* the glass bottle */

/* test_item_more.c's helpers, for the other files: what the grid makes (and
 * how many); a grid of `fill` with cell `mid` (or -1) holding `in`; is the
 * tile drawn cut out in the atlas (clear texels, no half alpha, not the
 * missing-tile check) and how many solid texels it has; the red, green and
 * blue of the solid texel of the tile at (x, y). */
int im_makes(const int g[9], int *n);
void im_grid(int g[9], int fill, int mid, int in);
int im_tile_solid(int tile);
int im_listed(int id); /* how many times the picker lists id */
void im_texel(int tile, int x, int y, int rgb[3]);

#endif
