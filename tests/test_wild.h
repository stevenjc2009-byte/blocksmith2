#ifndef TEST_WILD_H
#define TEST_WILD_H

#include "creature.h"
#include "world.h"

/* WORLD-5's tests' shared world and animals (test_wild.c), and the second
 * file's tests (test_wild_ride.c). */
#define L 20 /* the floor's top layer */
#define DT (1.0f / 30.0f)
#define s_w test_wild_w
#define s_cs test_wild_cs

extern World test_wild_w;
extern Creatures test_wild_cs;

/* The small world cleared, block on its floor at L, every column biome; no animals. */
void wild_floor(int block, int biome);
/* Animal i made afresh: kind at (x, y, z), whole, thinking later. */
Creature *wild_put(int i, int kind, float x, float y, float z);

void test_wild_ride(void); /* test_wild_ride.c */

#endif
