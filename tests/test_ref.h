#ifndef TEST_REF_H
#define TEST_REF_H

#include "chunk_mesh.h"

/* CODE-1: kept apart only for test.h's length (test.h includes this). */

/* Row 3-03's reference torch light (test_light.c): fills a table for chunk
 * c and its neighbours (nb as chunk_mesh.h, NULL entries air) from the rule
 * in light.h; test_ref_level() reads it for local (x, y, z), x and z from
 * -CHUNK_SIZE to 2 * CHUNK_SIZE - 1 (0 outside, or outside the world). */
void test_ref_light(const Chunk *c, const Chunk *const nb[NB_COUNT]);
int test_ref_level(int x, int y, int z);

/* The reference sky light (test_light_sky.c; overnight 11-30: lighting),
 * from the rule in light_sky.h, as test_ref_light() and test_ref_level():
 * LIGHT_SKY above the world, 0 below it or outside the table. */
void test_ref_sky(const Chunk *c, const Chunk *const nb[NB_COUNT]);
int test_ref_sky_level(int x, int y, int z);

/* Row 3-01's reference corner shadow (test_ao.c): the level (0 to
 * MESH_AO_OPEN) of corner `corner` of face `face` of the block at (bx, by,
 * bz), from the rule in chunk_mesh.h, solid() answering for every cell. */
int test_ref_ao(int (*solid)(void *ctx, int x, int y, int z), void *ctx,
                int bx, int by, int bz, int face, int corner);

#endif
