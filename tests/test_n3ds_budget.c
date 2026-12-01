#include <string.h>

#include "chunk.h"
#include "n3ds.h"
#include "n3ds_budget.h"
#include "settings.h"
#include "stream.h"
#include "test.h"
#include "world.h"

/* Row 9-10: how much world a New 3DS sees and keeps (n3ds_budget.h): the
 * view limit per model and per memory, the sizes the pools need against
 * what is free, the view setting clamped to the limit, and chunks kept
 * past the view for walking back. The system's calls are stood in for. */

#define MB (1024u * 1024u)

static bool s_new, s_big;
static size_t s_heap, s_linear;

static bool stub_is_new(void)
{
    return s_new;
}

static void stub_speedup(bool on)
{
    (void)on;
}

static bool stub_big(void)
{
    return s_big;
}

static size_t stub_heap(void)
{
    return s_heap;
}

static size_t stub_linear(void)
{
    return s_linear;
}

static const N3dsHw STUB = { stub_is_new, stub_speedup, stub_big, stub_heap, stub_linear };
static const N3dsHw NO_SIZES = { stub_is_new, stub_speedup, stub_big, NULL, NULL };

static void hw(bool is_new, bool big, size_t heap_mb, size_t linear_mb)
{
    s_new = is_new;
    s_big = big;
    s_heap = heap_mb * MB;
    s_linear = linear_mb * MB;
    n3ds_use(&STUB);
}

static void test_sizes(void)
{
    CHECK_EQ_INT(n3ds_chunks(5), 121);
    CHECK_EQ_INT(n3ds_chunks(9), 361);
    CHECK_EQ_INT(n3ds_heap_need(6), 0); /* 169 chunks sit in the static pool */
    CHECK_EQ_INT(n3ds_heap_need(7), (225 - WORLD_POOL) * sizeof(Chunk));
    CHECK_EQ_INT(n3ds_heap_need(9), (361 - WORLD_POOL) * sizeof(Chunk));
    CHECK_EQ_INT(n3ds_mesh_need(8), 289u * N3DS_MESH_WORST);
    /* The bytes, stated: view 8 loads 361 chunks of 33794 bytes. */
    CHECK_EQ_INT(sizeof(Chunk), 33794);
    CHECK_EQ_INT(n3ds_heap_need(9) > 6 * MB && n3ds_heap_need(9) < 7 * MB, 1);
    CHECK_EQ_INT(WORLD_SLOTS >= 2 * (STREAM_VIEW_MAX_NEW + 1) + 1, 1);
}

/* Every heap and linear size: the view chosen fits, the next does not. */
static void test_fit(void)
{
    size_t h, l;
    int bad_fit = 0, bad_max = 0, bad_keep = 0, v;

    for (h = 0; h <= 64; h++)
        for (l = 0; l <= 80; l += 2) {
            v = n3ds_view_fit(h * MB, l * MB);
            if (v > STREAM_VIEW_MAX) /* above the old 3DS's own, it must fit */
                bad_fit += n3ds_heap_need(v + 1) + N3DS_HEAP_RESERVE > h * MB ||
                           n3ds_mesh_need(v) + N3DS_LINEAR_OTHER > l * MB;
            if (v < STREAM_VIEW_MAX_NEW) /* the next must not */
                bad_max += n3ds_heap_need(v + 2) + N3DS_HEAP_RESERVE <= h * MB &&
                           n3ds_mesh_need(v + 1) + N3DS_LINEAR_OTHER <= l * MB;
            bad_keep += n3ds_keep_fit(h * MB) < v + 1 && v > STREAM_VIEW_MAX;
        }
    CHECK_EQ_INT(bad_fit, 0);
    CHECK_EQ_INT(bad_max, 0);
    CHECK_EQ_INT(bad_keep, 0);
    CHECK_EQ_INT(n3ds_view_fit(0, 0), STREAM_VIEW_MAX);
    CHECK_EQ_INT(n3ds_view_fit(64 * MB, 80 * MB), STREAM_VIEW_MAX_NEW);
    CHECK_EQ_INT(n3ds_view_fit(64 * MB, 45 * MB), 7);
    CHECK_EQ_INT(n3ds_view_fit(64 * MB, 30 * MB), STREAM_VIEW_MAX);
    CHECK_EQ_INT(n3ds_view_fit(11 * MB, 80 * MB), 6);
    CHECK_EQ_INT(n3ds_keep_fit(64 * MB), (WORLD_SLOTS - 1) / 2);
    CHECK_EQ_INT(n3ds_keep_fit(14 * MB), 8); /* ring 9 needs 6.5 MB + 8 */
    CHECK_EQ_INT(n3ds_keep_fit(0), STREAM_VIEW_MAX + 1);
}

/* The model's limits through n3ds.h. */
static void test_limits(void)
{
    hw(false, false, 64, 80); /* an old 3DS */
    CHECK_EQ_INT(n3ds_view_max(), STREAM_VIEW_MAX);
    CHECK_EQ_INT(n3ds_keep_ring(), 0);
    hw(false, true, 64, 80); /* even if it claimed the memory */
    CHECK_EQ_INT(n3ds_view_max() == STREAM_VIEW_MAX && n3ds_keep_ring() == 0, 1);
    hw(true, false, 64, 80); /* New, launched without the extended memory */
    CHECK_EQ_INT(n3ds_view_max() == STREAM_VIEW_MAX && n3ds_keep_ring() == 0, 1);
    hw(true, true, 64, 80);
    CHECK_EQ_INT(n3ds_view_max(), STREAM_VIEW_MAX_NEW);
    CHECK_EQ_INT(n3ds_keep_ring(), 9);
    hw(true, true, 64, 45); /* less linear memory than view 8's meshes need */
    CHECK_EQ_INT(n3ds_view_max(), 7);
    hw(true, true, 11, 80); /* and less heap */
    CHECK_EQ_INT(n3ds_view_max(), 6);
    s_new = s_big = true;
    n3ds_use(&NO_SIZES); /* cannot say: view 6, as before */
    CHECK_EQ_INT(n3ds_view_max() == STREAM_VIEW_MAX + 1 && n3ds_keep_ring() == 0, 1);
    n3ds_use(NULL);
    CHECK_EQ_INT(n3ds_view_max() == STREAM_VIEW_MAX && n3ds_keep_ring() == 0, 1);
}

/* settings.dat's view as kept, loaded on each model; and the slider. */
static int loaded_view(bool is_new, bool big, size_t linear_mb, int kept_view, int *top)
{
    Settings s;
    SaveSettings kept;
    int k, at_start;

    hw(is_new, big, 64, linear_mb);
    settings_init(&s);
    settings_keep(&s, &kept);
    kept.view = kept_view;
    settings_take(&s, &kept);
    settings_hardware(&s);
    at_start = s.view;
    s.row = SETTINGS_VIEW;
    for (k = 0; k < 12; k++)
        settings_step(&s, 1);
    *top = s.view;
    return at_start;
}

static void test_clamp(void)
{
    int top;

    CHECK_EQ_INT(loaded_view(false, false, 80, 8, &top), STREAM_VIEW_MAX); /* a saved 8 on an old 3DS */
    CHECK_EQ_INT(top, STREAM_VIEW_MAX);
    CHECK_EQ_INT(loaded_view(false, true, 80, 8, &top), STREAM_VIEW_MAX);
    CHECK_EQ_INT(top, STREAM_VIEW_MAX);
    CHECK_EQ_INT(loaded_view(true, true, 80, 8, &top), 8); /* New with the memory */
    CHECK_EQ_INT(top, 8);
    CHECK_EQ_INT(loaded_view(true, true, 45, 8, &top), 7); /* New, memory for 7 only */
    CHECK_EQ_INT(top, 7);
    CHECK_EQ_INT(loaded_view(true, true, 80, 4, &top), 4); /* nearer ones stay */
    CHECK_EQ_INT(loaded_view(false, false, 80, 5, &top), 5);
}

static int count_loaded(const World *w)
{
    int i, j, n = 0;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            n += w->slots[j][i].loaded;
    return n;
}

/* Chunks kept past the view: walking away then back finds them loaded. */
static void test_cache(void)
{
    static World w;
    int cx, cz;

    world_init(&w, 2026u);
    for (cz = -9; cz <= 9; cz++)
        for (cx = -9; cx <= 9; cx++)
            world_load(&w, cx, cz);
    CHECK_EQ_INT(count_loaded(&w), 361);
    stream_cache_ring(0); /* an old 3DS: view 3 keeps ring 4 only */
    stream_put_away(&w, 0, 0, 3);
    CHECK_EQ_INT(count_loaded(&w), 81);
    for (cz = -9; cz <= 9; cz++)
        for (cx = -9; cx <= 9; cx++)
            world_load(&w, cx, cz);
    stream_cache_ring(9); /* a New 3DS with the heap: all of the world's square stays */
    stream_put_away(&w, 0, 0, 3);
    CHECK_EQ_INT(count_loaded(&w), 361);
    /* Walk 5 east: ring 9 round the new chunk drops the west edge only. */
    stream_put_away(&w, 5, 0, 3);
    CHECK_EQ_INT(world_chunk(&w, -4, 0) != NULL && world_chunk(&w, -5, 0) == NULL, 1);
    stream_cache_ring(6); /* under view + 1: the view's own ring wins */
    stream_put_away(&w, 5, 0, 5);
    CHECK_EQ_INT(world_chunk(&w, -1, 0) != NULL && world_chunk(&w, -2, 0) == NULL, 1);
    stream_cache_ring(50); /* more than the world holds: the world's limit */
    CHECK_EQ_INT(count_loaded(&w) <= WORLD_SLOTS * WORLD_SLOTS, 1);
    stream_cache_ring(-3);
    stream_put_away(&w, 5, 0, 3);
    CHECK_EQ_INT(world_chunk(&w, 1, 0) != NULL && world_chunk(&w, 0, 0) == NULL, 1);
    stream_cache_ring(0);
    world_release(&w);
}

void test_n3ds_budget(void)
{
    test_sizes();
    test_fit();
    test_limits();
    test_clamp();
    test_cache();
    n3ds_use(NULL);
    stream_cache_ring(0); /* settings_hardware() set it: leave it as the others expect */
}
