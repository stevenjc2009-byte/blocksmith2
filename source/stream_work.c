#include "stream_work.h"

/* fps- (12-01): stream jobs a piece at a time (stream_work.h). */

void stream_budget_start(StreamBudget *b, uint64_t now, uint64_t ticks, int most)
{
    b->start = now;
    b->ticks = ticks;
    b->most = most;
    b->done = 0;
}

bool stream_budget_more(StreamBudget *b, uint64_t now)
{
    if (b->done > 0 && ((b->most > 0 && b->done >= b->most) ||
                        (b->ticks > 0 && now - b->start >= b->ticks)))
        return false;
    b->done++;
    return true;
}

bool stream_work(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                 int view, StreamBudget *b, const StreamWorkOps *ops)
{
    return stream_work_prep(w, meshed, pcx, pcz, view, b, ops, NULL);
}

bool stream_work_prep(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx,
                      int pcz, int view, StreamBudget *b, const StreamWorkOps *ops,
                      StreamPrep prep)
{
    StreamJob job;

    while (ops->busy(ops->ctx) || stream_next(w, meshed, pcx, pcz, view, &job)) {
        if (!stream_budget_more(b, ops->now(ops->ctx)))
            break;
        if (!ops->busy(ops->ctx)) {
            if (job.kind == STREAM_LOAD) {
                if (prep == NULL || prep(ops->ctx, job.cx, job.cz)) /* hitch- */
                    ops->load(ops->ctx, job.cx, job.cz);
                continue;
            }
            ops->begin(ops->ctx, job.cx, job.cz);
        }
        if (!ops->piece(ops->ctx))
            return false;
    }
    return true;
}
