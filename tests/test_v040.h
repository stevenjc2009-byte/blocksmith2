#ifndef TEST_V040_H
#define TEST_V040_H

/* The test groups added for v0.4.0 (test.h is at the 400-line limit). */

void test_grass_tint(void);
void test_backup_fail(void);
void test_net_boxinv(void);
void test_dropped_full(void);
void test_drown(void);
void test_texsky(void);
void test_stars(void);
void test_flicker(void);
void test_deepcave(void);
void test_hurtflash(void);
void test_lightning(void); /* LIGHT-5 */
void test_specks(void); /* LIGHT-17 */
void test_ripple(void); /* LIGHT-14 */
void test_held_light(void); /* LIGHT-10 */
void test_blobshadow(void);
void test_world_held(void); /* bugs-2: a chunk whose save failed is kept in memory */
void test_drop_dim(void); /* bugs-1: drops wait per world across a crossing */
void test_more_blk(void); /* the v0.4.0 blocks */
void test_more_blk2(void); /* the second batch (BLK-17 on), called by test_more_blk() */
void test_more_plants(void); /* BLK-18 on: the flowers and plants, called by test_more_blk2() */
void test_more_pads(void); /* BLK-21: the lily pad, called by test_more_blk2() */
void test_more_vines(void); /* BLK-20: vines, called by test_more_blk2() */
void test_gen_more(void); /* v0.4.0 world gen, the surface: plants, vines, podzol, mud, pads */
void test_gen_more2(void); /* ... and underground: cave rocks, moss, glow crystals */
void test_save_v031(void); /* OPT-14: a v0.3.1 world still loads */
void test_save_cost(void); /* OPT-14: files, file ops, bytes and ms per save */
void test_save_region(void); /* OPT-14: region files (test_save_region.c, test_save_region2.c) */
void test_save_pend(void); /* OPT-14b: changed chunks put away held, written at the next save (test_save_pend.c) */

/* test_more_blk.c's helpers, for test_more_blk2.c: what a w by h shape makes
 * (and how many); every cell of a shape the same; a solid cube that wants a
 * tool; nine of an item make a block and it makes them again. */
int mb_made(int w, int h, const int *cells, int *n);
int mb_made_all(int w, int h, int cell, int *n);
int mb_in_picker(int id);
void mb_cube(int block, double secs, int tool, int needs, int sfx, int drop);
void mb_nine(int item, int block);
void test_sprint(void); /* PLAY-5 */
void test_armor(void); /* PLAY-1 */
void test_armor_bk(void); /* PLAY-1: armor.dat in a backup */
void test_bow(void); /* PLAY-2 */
void test_bow_items(void); /* PLAY-2: its items and recipes (test_bow_items.c, CODE-1) */
void test_fire(void); /* PLAY-3 */
void test_fire_hurt(void); /* PLAY-3 */
void test_spare_groups(void); /* no two spare tile groups share a tile */
void test_crops(void); /* PLAY-7 */
void test_breed(void); /* PLAY-6 */
void test_shears(void); /* ITM-1 */
void test_ench_play(void); /* PLAY-9 */
void test_anvil(void);
void test_brew(void); /* PLAY-8 */
void test_boss(void); /* PLAY-10 */

#endif
