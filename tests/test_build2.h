#ifndef TEST_BUILD2_H
#define TEST_BUILD2_H

/* The build picks BUILD-4, BUILD-5 and BUILD-6 (pistons, hoppers, droppers,
 * note blocks, banners, item frames), and the spare tiles' ranges. */

void test_build2(void);
void test_build2_tiles(void); /* test_build2_tiles.c: no two spare groups share a tile */

void test_piston(void);      /* test_piston.c: BUILD-5 */
void test_hopper(void);      /* test_hopper.c: BUILD-6 */
void test_deco(void);        /* test_deco.c: BUILD-4 */

#endif
