#ifndef TEST_GRASS_H
#define TEST_GRASS_H

#include "mesh.h"
#include "world.h"

/* Tint a reference grass top of chunk (cx, cz) the slow way: each corner the
 * mean of the 4x4 columns round it (test_grass_tint.c). */
void test_ref_grass_at(const World *w, MeshVertex *v, int cx, int cz);

/* Colours that differ only by the order of a sum count as the same. */
void test_ref_near_rgb(MeshVertex *got, const MeshVertex *ref, int n);

#endif
