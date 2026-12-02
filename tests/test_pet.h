#ifndef TEST_PET_H
#define TEST_PET_H

#include "creature.h"
#include "world.h"

/* Shared by test_pet.c and test_pet_spawn.c: the world, the creatures, a
 * cleared small world with a grass floor (feet at 11), and a live creature. */
extern World pt_w;
extern Creatures pt_cs;
void pt_world(uint32_t seed);
Creature *pt_at(int i, int kind, float x, float z, uint32_t rng);

#define LO (SMALL_MIN * CHUNK_SIZE)
#define HI ((SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE - 1)


#endif
