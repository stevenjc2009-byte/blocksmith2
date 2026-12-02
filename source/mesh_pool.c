#include <string.h>

#include "mesh_pool.h"
#include "stream.h"

/* oom- (12-01): room for the chunk meshes (mesh_pool.h). */

bool mesh_pool_farther(int ax, int az, int bx, int bz, int pcx, int pcz)
{
    int ra = stream_ring(ax, az, pcx, pcz), rb = stream_ring(bx, bz, pcx, pcz);
    long da = (long)(ax - pcx) * (ax - pcx) + (long)(az - pcz) * (az - pcz);
    long db = (long)(bx - pcx) * (bx - pcx) + (long)(bz - pcz) * (bz - pcz);

    return ra != rb ? ra > rb : da > db;
}

int mesh_pool_victim(const MeshPoolOps *ops, int pcx, int pcz, int cx, int cz)
{
    int i, j, x, z, best = -1, bx = cx, bz = cz;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++)
            if (ops->holds(ops->ctx, i, j, &x, &z) && mesh_pool_farther(x, z, bx, bz, pcx, pcz)) {
                best = j * WORLD_SLOTS + i;
                bx = x;
                bz = z;
            }
    return best;
}

/* opt-mesh (12-02): the meshes strictly farther than the one wanted, read
 * once in reading order with how far each is (ring, then squared straight
 * line, as mesh_pool_farther()); s_cand_n of them, freed ones dropped. */
typedef struct {
    int slot, ring;
    long d2;
} Cand;

static Cand s_cand[WORLD_SLOTS * WORLD_SLOTS];
static int s_cand_n;

static void key(Cand *c, int x, int z, int pcx, int pcz)
{
    c->ring = stream_ring(x, z, pcx, pcz);
    c->d2 = (long)(x - pcx) * (x - pcx) + (long)(z - pcz) * (z - pcz);
}

static void candidates(const MeshPoolOps *ops, int pcx, int pcz, int cx, int cz)
{
    Cand want;
    int i, j, x, z;

    key(&want, cx, cz, pcx, pcz);
    s_cand_n = 0;
    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            Cand *c = &s_cand[s_cand_n];

            if (!ops->holds(ops->ctx, i, j, &x, &z))
                continue;
            key(c, x, z, pcx, pcz);
            if (c->ring > want.ring || (c->ring == want.ring && c->d2 > want.d2)) {
                c->slot = j * WORLD_SLOTS + i;
                s_cand_n++;
            }
        }
}

/* The next to free: the farthest left, the first in reading order of
 * equals (mesh_pool_victim()'s choice); taken off the list. -1 if none. */
static int next_victim(void)
{
    int k, best = -1, slot;

    for (k = 0; k < s_cand_n; k++)
        if (best < 0 || s_cand[k].ring > s_cand[best].ring ||
            (s_cand[k].ring == s_cand[best].ring && s_cand[k].d2 > s_cand[best].d2))
            best = k;
    if (best < 0)
        return -1;
    slot = s_cand[best].slot;
    memmove(&s_cand[best], &s_cand[best + 1], (size_t)(s_cand_n - best - 1) * sizeof s_cand[0]);
    s_cand_n--;
    return slot;
}

void *mesh_pool_alloc(const MeshPoolOps *ops, size_t bytes, int pcx, int pcz, int cx, int cz)
{
    void *p;
    int v;
    bool read = false;

    for (;;) {
        if (ops->space(ops->ctx) >= bytes + MESH_POOL_RESERVE) {
            p = ops->alloc(ops->ctx, bytes);
            if (p)
                return p;
        }
        if (!read) { /* opt-mesh: each slot asked once, not once a mesh freed */
            candidates(ops, pcx, pcz, cx, cz);
            read = true;
        }
        v = next_victim();
        if (v < 0)
            return NULL;
        ops->evict(ops->ctx, v % WORLD_SLOTS, v / WORLD_SLOTS);
    }
}
