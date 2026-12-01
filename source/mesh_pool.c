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

void *mesh_pool_alloc(const MeshPoolOps *ops, size_t bytes, int pcx, int pcz, int cx, int cz)
{
    void *p;
    int v;

    for (;;) {
        if (ops->space(ops->ctx) >= bytes + MESH_POOL_RESERVE) {
            p = ops->alloc(ops->ctx, bytes);
            if (p)
                return p;
        }
        v = mesh_pool_victim(ops, pcx, pcz, cx, cz);
        if (v < 0)
            return NULL;
        ops->evict(ops->ctx, v % WORLD_SLOTS, v / WORLD_SLOTS);
    }
}
