#include "n3ds_budget.h"

#include "chunk.h"
#include "stream.h"
#include "world.h"

size_t n3ds_chunks(int ring)
{
    size_t side = 2u * (size_t)ring + 1u;

    return side * side;
}

size_t n3ds_heap_need(int ring)
{
    size_t n = n3ds_chunks(ring);

    return n > WORLD_POOL ? (n - WORLD_POOL) * sizeof(Chunk) : 0;
}

size_t n3ds_mesh_need(int view)
{
    return n3ds_chunks(view) * N3DS_MESH_WORST;
}

int n3ds_view_fit(size_t heap_free, size_t linear_free)
{
    int v;

    for (v = STREAM_VIEW_MAX_NEW; v > STREAM_VIEW_MAX; v--)
        if (n3ds_heap_need(v + 1) + N3DS_HEAP_RESERVE <= heap_free &&
            n3ds_mesh_need(v) + N3DS_LINEAR_OTHER <= linear_free)
            break;
    return v;
}

int n3ds_keep_fit(size_t heap_free)
{
    int r;

    for (r = (WORLD_SLOTS - 1) / 2; r > STREAM_VIEW_MAX + 1; r--)
        if (n3ds_heap_need(r) + N3DS_HEAP_RESERVE <= heap_free)
            break;
    return r;
}
