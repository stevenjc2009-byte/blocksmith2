#include "stream_gen.h"

/* core- (12-03): the stream's work with a worker (stream_gen.h). */

/* As stream_next(): the ring of a cell round the player, then how far it
 * is, then reading order (north to south, west to east). */
static bool nearer(int d, int r2, int best_d, int best_r2)
{
    return best_d < 0 || d < best_d || (d == best_d && r2 < best_r2);
}

bool stream_gen_load(const World *w, const GenWork *q, int pcx, int pcz, int view, int *cx, int *cz)
{
    int keep = stream_view(view) + 1, dx, dz, best_d = -1, best_r2 = 0;

    for (dz = -keep; dz <= keep; dz++)
        for (dx = -keep; dx <= keep; dx++) {
            int x = pcx + dx, z = pcz + dz, d = stream_ring(x, z, pcx, pcz), r2 = dx * dx + dz * dz;

            if (!nearer(d, r2, best_d, best_r2) || world_chunk(w, x, z) != NULL ||
                gen_work_pending(q, w->seed, w->dim, x, z))
                continue;
            best_d = d;
            best_r2 = r2;
            *cx = x;
            *cz = z;
        }
    return best_d >= 0;
}

static bool all_round(const World *w, int cx, int cz)
{
    int dx, dz;

    for (dz = -1; dz <= 1; dz++)
        for (dx = -1; dx <= 1; dx++)
            if (world_chunk(w, cx + dx, cz + dz) == NULL)
                return false;
    return true;
}

bool stream_gen_mesh(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx,
                     int pcz, int view, int *cx, int *cz)
{
    int keep = stream_view(view), dx, dz, best_d = -1, best_r2 = 0;

    for (dz = -keep; dz <= keep; dz++)
        for (dx = -keep; dx <= keep; dx++) {
            int x = pcx + dx, z = pcz + dz, d = stream_ring(x, z, pcx, pcz), r2 = dx * dx + dz * dz;

            if (!nearer(d, r2, best_d, best_r2) || meshed[world_slot(z)][world_slot(x)] ||
                !all_round(w, x, z))
                continue;
            best_d = d;
            best_r2 = r2;
            *cx = x;
            *cz = z;
        }
    return best_d >= 0;
}

/* Every free place of the queue asks for the next chunk. */
static void ask(const World *w, GenWork *q, int pcx, int pcz, int view, const StreamGenOps *ops)
{
    bool asked = false;
    int cx, cz;

    while (gen_work_room(q) && stream_gen_load(w, q, pcx, pcz, view, &cx, &cz))
        asked = gen_work_ask(q, w->seed, w->dim, cx, cz);
    if (asked)
        ops->kick(ops->ops.ctx);
}

/* A done chunk to take in: those not wanted any more are thrown away. */
static GenWorkJob *ready(const World *w, GenWork *q, int pcx, int pcz, int view)
{
    GenWorkJob *j;

    while ((j = gen_work_done(q)) != NULL && !(j->made && gen_work_wanted(j, w, pcx, pcz, view)))
        gen_work_free(j);
    return j;
}

bool stream_gen(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                int view, StreamBudget *b, const StreamGenOps *ops, GenWork *q)
{
    const StreamWorkOps *o = &ops->ops;
    bool took = false;

    gen_work_drop(q, w, pcx, pcz, view);
    for (;;) {
        GenWorkJob *j = ready(w, q, pcx, pcz, view);
        bool busy = o->busy(o->ctx), mesh;
        int cx = 0, cz = 0;

        ask(w, q, pcx, pcz, view, ops);
        mesh = busy || stream_gen_mesh(w, meshed, pcx, pcz, view, &cx, &cz);
        if ((j == NULL && !mesh) || !stream_budget_more(b, o->now(o->ctx)))
            break;
        if (j != NULL && !(took && mesh)) { /* in turn with the meshes */
            ops->take(o->ctx, j);
            gen_work_free(j);
            took = true;
            continue;
        }
        took = false;
        if (!busy)
            o->begin(o->ctx, cx, cz);
        if (!o->piece(o->ctx))
            return false;
    }
    return true;
}
