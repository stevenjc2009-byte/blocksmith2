#include <stdlib.h>
#include <string.h>

#include "mesh_pool.h"
#include "test.h"
#include "world.h"

/* opt-mesh (12-02), OPT-16: making room asks each slot once what it holds
 * (it asked them all again for every mesh freed), and frees the same
 * meshes in the same order as before: the farthest first, the first in
 * reading order of equals, only those strictly farther than the mesh
 * wanted. Checked against the old way (mesh_pool_victim() again before
 * each mesh freed) on made-up pools. */

typedef struct {
    size_t budget, used;
    size_t size[WORLD_SLOTS][WORLD_SLOTS];
    int at[WORLD_SLOTS][WORLD_SLOTS][2];
    bool held[WORLD_SLOTS][WORLD_SLOTS];
    int order[WORLD_SLOTS * WORLD_SLOTS]; /* slots freed, in order */
    int evictions;
    long asks; /* holds() calls */
    char dummy;
} Pool;

static Pool s_p, s_start;
static int s_evicting, s_none; /* rounds that freed 2 or more; that got nothing */

static void *p_alloc(void *ctx, size_t bytes)
{
    Pool *p = ctx;

    if (p->used + bytes > p->budget)
        return NULL;
    p->used += bytes;
    return &p->dummy;
}

static size_t p_space(void *ctx)
{
    Pool *p = ctx;

    return p->budget - p->used;
}

static bool p_holds(void *ctx, int i, int j, int *cx, int *cz)
{
    Pool *p = ctx;

    p->asks++;
    *cx = p->at[j][i][0];
    *cz = p->at[j][i][1];
    return p->held[j][i];
}

static void p_evict(void *ctx, int i, int j)
{
    Pool *p = ctx;

    p->used -= p->size[j][i];
    p->size[j][i] = 0;
    p->held[j][i] = false;
    p->order[p->evictions++] = j * WORLD_SLOTS + i;
}

static const MeshPoolOps s_ops = { &s_p, p_alloc, p_space, p_holds, p_evict };

/* The old mesh_pool_alloc(), kept here to check the new one against. */
static void *old_alloc(size_t bytes, int pcx, int pcz, int cx, int cz)
{
    void *q;
    int v;

    for (;;) {
        if (p_space(&s_p) >= bytes + MESH_POOL_RESERVE) {
            q = p_alloc(&s_p, bytes);
            if (q)
                return q;
        }
        v = mesh_pool_victim(&s_ops, pcx, pcz, cx, cz);
        if (v < 0)
            return NULL;
        p_evict(&s_p, v % WORLD_SLOTS, v / WORLD_SLOTS);
    }
}

/* A made-up pool round player chunk (pcx, pcz): most slots hold a mesh of
 * the chunk in them, of a few sizes (many at equal distance: ties). */
static void fill(int pcx, int pcz)
{
    int i, j, cx, cz;

    memset(&s_p, 0, sizeof s_p);
    for (cz = pcz - WORLD_SLOTS / 2; cz <= pcz + WORLD_SLOTS / 2; cz++)
        for (cx = pcx - WORLD_SLOTS / 2; cx <= pcx + WORLD_SLOTS / 2; cx++) {
            i = world_slot(cx);
            j = world_slot(cz);
            s_p.at[j][i][0] = cx;
            s_p.at[j][i][1] = cz;
            if (rand() % 5 == 0)
                continue;
            s_p.held[j][i] = true;
            s_p.size[j][i] = (size_t)(1 + rand() % 4) * 64u * 1024u;
            s_p.used += s_p.size[j][i];
        }
    s_p.budget = s_p.used + MESH_POOL_RESERVE - (size_t)(rand() % 8) * 64u * 1024u;
}

/* Round r: the same pool made room for the same chunk the old way and the
 * new: the same meshes freed, in the same order, and the same answer. */
static int same_as_old(int r)
{
    static int old[WORLD_SLOTS * WORLD_SLOTS];
    int pcx = rand() % 41 - 20, pcz = rand() % 41 - 20, cx, cz, n;
    size_t bytes = (size_t)(1 + rand() % 12) * 64u * 1024u;
    bool got;

    cx = pcx + rand() % 9 - 4;
    cz = pcz + rand() % 9 - 4;
    fill(pcx, pcz);
    if (r % 7 == 0)
        bytes = s_p.used + 1; /* more than every farther mesh frees: NULL */
    s_start = s_p;
    got = old_alloc(bytes, pcx, pcz, cx, cz) != NULL;
    n = s_p.evictions;
    s_evicting += n >= 2;
    s_none += !got;
    memcpy(old, s_p.order, sizeof old);
    s_p = s_start;
    if ((mesh_pool_alloc(&s_ops, bytes, pcx, pcz, cx, cz) != NULL) != got || s_p.evictions != n ||
        memcmp(s_p.order, old, (size_t)n * sizeof old[0]) != 0)
        return 1;
    return 0;
}

void test_mesh_pool_scan(void)
{
    int r, bad = 0, many = 0;

    srand(1202u);
    for (r = 0; r < 200; r++)
        bad += same_as_old(r);
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(s_evicting >= 100 && s_none >= 20, 1); /* not passed by freeing nothing */

    /* Freeing many meshes asks each slot once, not once a mesh freed. */
    for (r = 0; r < 20; r++) {
        fill(0, 0);
        s_p.budget = s_p.used + MESH_POOL_RESERVE;
        s_p.asks = 0;
        CHECK_EQ_INT(mesh_pool_alloc(&s_ops, 6u * 64u * 1024u * 4u, 0, 0, 0, 0) != NULL, 1);
        many += s_p.evictions >= 2;
        CHECK_EQ_INT(s_p.asks <= WORLD_SLOTS * WORLD_SLOTS, 1);
    }
    CHECK_EQ_INT(many, 20);
}
