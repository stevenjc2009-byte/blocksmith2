#ifndef TEST_WORLD1_H
#define TEST_WORLD1_H

#include "world.h"

/* The opt/world1 picks' tests (WORLD-1 .. 5), each in its own file. */
void test_loot(void); /* WORLD-4: test_loot.c */
void test_snow(void); /* WORLD-3: test_snow.c */
void test_wild(void); /* WORLD-5: test_wild.c */
void test_dungeon(void); /* WORLD-2: test_dungeon.c */
void test_mushroom(void); /* WORLD-1: test_mushroom.c */

/* WORLD-2: test_world.c's meshes are checked against a reference that
 * draws whole blocks and plants only, so the shaped blocks a mineshaft or a
 * dungeon puts (fences, rails, chests) in x and z lo .. hi - 1 are taken out
 * of w first (test_dungeon.c). How many. */
int test_dungeon_unshape(World *w, int lo, int hi);
/* WORLD-2: no column of chunk (cx, cz) kept out (dungeon_keep_out()) for
 * test_dungeon.c's seed, the chunk all stone (test_dungeon.c). */
bool test_dungeon_clear(int cx, int cz);

#endif
