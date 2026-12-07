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
void test_blobshadow(void);
void test_world_held(void); /* bugs-2: a chunk whose save failed is kept in memory */
void test_drop_dim(void); /* bugs-1: drops wait per world across a crossing */
void test_more_blk(void); /* the v0.4.0 blocks */
void test_sprint(void); /* PLAY-5 */
void test_armor(void); /* PLAY-1 */
void test_armor_bk(void); /* PLAY-1: armor.dat in a backup */
void test_bow(void); /* PLAY-2 */

#endif
