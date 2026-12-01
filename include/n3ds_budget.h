#ifndef N3DS_BUDGET_H
#define N3DS_BUDGET_H

#include <stdbool.h>
#include <stddef.h>

/* Row 9-10: how much world a New 3DS can see and keep, from the memory it
 * really has. Pure C, so the PC tests can run it.
 *
 * A view distance v loads the square out to ring v + 1 (stream.h):
 * (2v + 3)^2 chunks of Chunk bytes each, the first WORLD_POOL from the
 * static pool and the rest from malloc() (the heap), and draws the square
 * out to ring v: (2v + 1)^2 meshes in linear memory. The two are asked
 * separately: how much of each is free (n3ds.h). Chunks past the view's
 * need are kept too, as far as the heap allows, so walking back does not
 * generate them again (stream_cache_ring()). */

/* Heap kept free besides the chunks (the save job's buffers, malloc's
 * pieces, a new world's start). */
#define N3DS_HEAP_RESERVE (8u * 1024u * 1024u)

/* Linear memory the meshes may not take: the GPU's command list, the block
 * picture, sound, creatures', clouds' and hand's vertices, the pool's
 * reserve and room for memory in pieces (the 8 MB of 32 that test_mesh_pack
 * leaves). */
#define N3DS_LINEAR_OTHER (8u * 1024u * 1024u)

/* Bytes one chunk mesh takes on average over a whole view, at the worst of
 * five spots of seed 2026 (the forest at -95, -134): 160 KB at view 7
 * (35.19 MB for 225) and 149 KB at view 8 (43.13 MB for 289), 164 KB with
 * margin. tests/test_mesh_pack.c keeps it honest. */
#define N3DS_MESH_WORST (164u * 1024u)

/* Chunks held with the square out to ring r loaded. */
size_t n3ds_chunks(int ring);

/* Heap bytes the chunks out to ring r take beyond the static pool. */
size_t n3ds_heap_need(int ring);

/* Linear bytes the meshes of view v take, at the worst (N3DS_MESH_WORST each). */
size_t n3ds_mesh_need(int view);

/* The longest view that fits: the largest v up to STREAM_VIEW_MAX_NEW whose
 * ring v + 1 fits heap_free (with N3DS_HEAP_RESERVE) and whose meshes fit
 * linear_free (with N3DS_LINEAR_OTHER); never under STREAM_VIEW_MAX. */
int n3ds_view_fit(size_t heap_free, size_t linear_free);

/* The farthest ring worth keeping loaded for the heap: the largest r up to
 * the world's own limit (WORLD_SLOTS) whose chunks fit heap_free with the
 * reserve; never under STREAM_VIEW_MAX + 1. */
int n3ds_keep_fit(size_t heap_free);

#endif
