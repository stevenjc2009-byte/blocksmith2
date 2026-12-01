#include <string.h>

#include "mesh_pool.h"
#include "stream.h"
#include "test.h"
#include "world.h"

/* oom- (12-01): room for the chunk meshes (mesh_pool.h), on made-up
 * memory: the farthest meshes go first, only ones farther than the mesh
 * wanted, MESH_POOL_RESERVE is kept, memory in pieces is handled, and a
 * view that does not fit loses its far chunks, never its near ones. */

#define KB 1024u

typedef struct {
    size_t budget, used;
    size_t piece; /* the biggest piece alloc gives (memory in pieces); 0: any */
    size_t size[WORLD_SLOTS][WORLD_SLOTS];
    int at[WORLD_SLOTS][WORLD_SLOTS][2];
    bool held[WORLD_SLOTS][WORLD_SLOTS];
    int evictions;
    char dummy;
} Fake;

static Fake s_f;

static void *fake_alloc(void *ctx, size_t bytes)
{
    Fake *f = ctx;

    if (f->used + bytes > f->budget || (f->piece && bytes > f->piece))
        return NULL;
    f->used += bytes;
    return &f->dummy;
}

static size_t fake_space(void *ctx)
{
    Fake *f = ctx;

    return f->budget - f->used;
}

static bool fake_holds(void *ctx, int i, int j, int *cx, int *cz)
{
    Fake *f = ctx;

    *cx = f->at[j][i][0];
    *cz = f->at[j][i][1];
    return f->held[j][i];
}

static void fake_evict(void *ctx, int i, int j)
{
    Fake *f = ctx;

    f->used -= f->size[j][i];
    f->size[j][i] = 0;
    f->held[j][i] = false;
    f->evictions++;
}

static const MeshPoolOps s_ops = { &s_f, fake_alloc, fake_space, fake_holds, fake_evict };

static void fake_reset(size_t budget)
{
    memset(&s_f, 0, sizeof s_f);
    s_f.budget = budget;
}

/* Give chunk (cx, cz) bytes through the pool, the player in (pcx, pcz);
 * true if it got them. */
static bool take(int cx, int cz, size_t bytes, int pcx, int pcz)
{
    int i = world_slot(cx), j = world_slot(cz);

    if (!mesh_pool_alloc(&s_ops, bytes, pcx, pcz, cx, cz))
        return false;
    s_f.held[j][i] = true;
    s_f.size[j][i] = bytes;
    s_f.at[j][i][0] = cx;
    s_f.at[j][i][1] = cz;
    return true;
}

/* Is any held chunk strictly farther from (pcx, pcz) than (cx, cz)? */
static bool held_farther(int cx, int cz, int pcx, int pcz)
{
    int i, j;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            if (s_f.held[j][i] &&
                mesh_pool_farther(s_f.at[j][i][0], s_f.at[j][i][1], cx, cz, pcx, pcz))
                return true;
    return false;
}

static void farther(void)
{
    CHECK_EQ_INT(mesh_pool_farther(2, 0, 1, 1, 0, 0), 1); /* ring 2 past ring 1 */
    CHECK_EQ_INT(mesh_pool_farther(1, 1, 2, 0, 0, 0), 0);
    CHECK_EQ_INT(mesh_pool_farther(4, 0, 3, 3, 0, 0), 1); /* the ring, though nearer across */
    CHECK_EQ_INT(mesh_pool_farther(3, 3, 4, 0, 0, 0), 0);
    CHECK_EQ_INT(mesh_pool_farther(1, 1, 1, 0, 0, 0), 1); /* same ring, further across */
    CHECK_EQ_INT(mesh_pool_farther(1, 0, 1, 1, 0, 0), 0);
    CHECK_EQ_INT(mesh_pool_farther(1, 0, 0, 1, 0, 0), 0); /* equals: neither */
    CHECK_EQ_INT(mesh_pool_farther(0, 1, 1, 0, 0, 0), 0);
    CHECK_EQ_INT(mesh_pool_farther(-3, 0, -3, 0, 0, 0), 0);
    CHECK_EQ_INT(mesh_pool_farther(8, -3, 4, -3, 5, -3), 1); /* round the player, not 0, 0 */
    CHECK_EQ_INT(mesh_pool_farther(4, -3, 8, -3, 5, -3), 0);
}

static void victims(void)
{
    fake_reset(100 * KB * KB);
    take(1, 0, KB, 0, 0);
    take(-2, 1, KB, 0, 0);
    take(3, 0, KB, 0, 0);
    take(3, 3, KB, 0, 0);
    take(-3, -3, KB, 0, 0);
    /* The farthest: ring 3 corners, (3, 3) first in reading order. */
    CHECK_EQ_INT(mesh_pool_victim(&s_ops, 0, 0, 0, 1), world_slot(3) * WORLD_SLOTS + world_slot(3));
    CHECK_EQ_INT(mesh_pool_victim(&s_ops, 0, 0, 3, 3), -1); /* (-3, -3) is no farther */
    CHECK_EQ_INT(mesh_pool_victim(&s_ops, 0, 0, 3, 1), world_slot(3) * WORLD_SLOTS + world_slot(3));
    CHECK_EQ_INT(mesh_pool_victim(&s_ops, 0, 0, 3, 2), world_slot(3) * WORLD_SLOTS + world_slot(3));
    /* From the player at (3, 3), (-3, -3) is the farthest. */
    CHECK_EQ_INT(mesh_pool_victim(&s_ops, 3, 3, 2, 2),
                 world_slot(-3) * WORLD_SLOTS + world_slot(-3));
    CHECK_EQ_INT(mesh_pool_victim(&s_ops, 3, 3, -3, -3), -1);
}

static void alloc_rules(void)
{
    const size_t mb = KB * KB;

    /* Room with the reserve to spare: nothing freed. */
    fake_reset(4 * mb + MESH_POOL_RESERVE);
    CHECK_EQ_INT(take(2, 2, 2 * mb, 0, 0), 1);
    CHECK_EQ_INT(take(0, 1, 2 * mb, 0, 0), 1);
    CHECK_EQ_INT(s_f.evictions, 0);
    CHECK_EQ_INT((int)(s_f.used / KB), 4 * 1024);
    /* One byte into the reserve: the farthest goes for a nearer chunk. */
    CHECK_EQ_INT(take(0, 0, 1, 0, 0), 1);
    CHECK_EQ_INT(s_f.evictions, 1);
    CHECK_EQ_INT(s_f.held[world_slot(2)][world_slot(2)], 0);
    CHECK_EQ_INT(s_f.held[world_slot(1)][world_slot(0)], 1);
    /* Nothing farther than ring 1's (1, 1): it goes without, the rest kept. */
    fake_reset(3 * mb + MESH_POOL_RESERVE);
    CHECK_EQ_INT(take(0, 0, 2 * mb, 0, 0), 1);
    CHECK_EQ_INT(take(1, 0, mb, 0, 0), 1);
    CHECK_EQ_INT(take(1, 1, mb, 0, 0), 0);
    CHECK_EQ_INT(s_f.held[world_slot(0)][world_slot(0)] + s_f.held[world_slot(0)][world_slot(1)], 2);
    CHECK_EQ_INT(s_f.evictions, 0);
    /* Free memory in pieces too small: farther meshes go until it fits. */
    fake_reset(20 * mb);
    CHECK_EQ_INT(take(2, 0, mb, 0, 0), 1);
    CHECK_EQ_INT(take(3, 0, mb, 0, 0), 1);
    s_f.piece = mb / 2;
    CHECK_EQ_INT(take(0, 0, mb, 0, 0), 0); /* never fits whole, whatever is freed */
    CHECK_EQ_INT(s_f.evictions, 2);
    CHECK_EQ_INT(s_f.used, 0);
}

/* A view that does not fit, streamed nearest first as stream.h does: the
 * near rings all get their meshes, and a chunk goes without only when no
 * farther one is left holding memory. */
static void view_too_big(void)
{
    int order[49][2], n = 0, r, cx, cz, k, missing = 0, wrong = 0, near_missing = 0;
    size_t total = 0;

    for (r = 0; r <= 3; r++)
        for (cz = -r; cz <= r; cz++)
            for (cx = -r; cx <= r; cx++)
                if (stream_ring(cx, cz, 0, 0) == r) {
                    order[n][0] = cx;
                    order[n++][1] = cz;
                }
    fake_reset(12 * KB * KB + MESH_POOL_RESERVE);
    for (k = 0; k < n; k++) {
        size_t bytes = 300 * KB + (size_t)(k * 37 % 11) * 50 * KB;

        total += bytes;
        if (!take(order[k][0], order[k][1], bytes, 0, 0)) {
            missing++;
            near_missing += stream_ring(order[k][0], order[k][1], 0, 0) <= 1;
            wrong += held_farther(order[k][0], order[k][1], 0, 0);
        }
        wrong += s_f.used + MESH_POOL_RESERVE > s_f.budget;
    }
    CHECK_EQ_INT(total > s_f.budget, 1); /* it really does not fit */
    CHECK_EQ_INT(missing > 0, 1);
    CHECK_EQ_INT(near_missing, 0);
    CHECK_EQ_INT(wrong, 0);
    /* The player walks two chunks east: the chunks west of -1 are now
     * ring 4 or 5, and a mesh for (4, 0), new in ring 2, frees from those. */
    s_f.budget = s_f.used + MESH_POOL_RESERVE;
    k = mesh_pool_victim(&s_ops, 2, 0, 4, 0);
    CHECK_EQ_INT(k >= 0 && s_f.at[k / WORLD_SLOTS][k % WORLD_SLOTS][0] <= -2, 1);
    CHECK_EQ_INT(take(4, 0, 300 * KB, 2, 0), 1);
    CHECK_EQ_INT(held_farther(4, 0, 2, 0), 1); /* only as much as it needed */
    CHECK_EQ_INT(s_f.held[world_slot(0)][world_slot(4)], 1);
}

void test_mesh_pool(void)
{
    farther();
    victims();
    alloc_rules();
    view_too_big();
}
