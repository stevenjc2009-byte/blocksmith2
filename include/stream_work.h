#ifndef STREAM_WORK_H
#define STREAM_WORK_H

#include <stdbool.h>
#include <stdint.h>

#include "stream.h"

/* fps- (12-01): the stream's jobs (stream.h) run a piece at a time within
 * a budget, so walking into new chunks spreads their work over frames. A
 * load is one piece (hitch-: after its plans, prep below); a mesh is
 * several (mesh_job.h), or one when whoever runs them builds it whole.
 * Pure C, so the PC tests can run it with a count; the game gives it a
 * time (meshes.c). */

typedef struct {
    uint64_t start, ticks; /* ticks 0: no time limit */
    int most, done;        /* most 0 or less: no limit on pieces */
} StreamBudget;

/* A budget starting at now: pieces while less than ticks have passed since,
 * and no more than most of them. */
void stream_budget_start(StreamBudget *b, uint64_t now, uint64_t ticks, int most);

/* May another piece run at now? The first always may. True counts it. */
bool stream_budget_more(StreamBudget *b, uint64_t now);

typedef struct {
    uint64_t (*now)(void *ctx);
    bool (*busy)(void *ctx);                  /* a mesh started and not done */
    void (*load)(void *ctx, int cx, int cz);  /* a load job, whole */
    void (*begin)(void *ctx, int cx, int cz); /* start a mesh job; meshed set */
    bool (*piece)(void *ctx);                 /* its next piece; false: built wrong */
    void *ctx;
} StreamWorkOps;

/* Run pieces while b allows: the mesh started first, else the next job
 * (stream_next()). False only if a piece said built wrong. */
bool stream_work(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                 int view, StreamBudget *b, const StreamWorkOps *ops);

/* hitch- (12-01): a piece of what load (cx, cz) needs first (gen_job.h),
 * given ops->ctx; true when it needs nothing more, so the load runs. */
typedef bool (*StreamPrep)(void *ctx, int cx, int cz);

/* stream_work() with each load's prep pieces first, each a piece of the
 * budget (prep NULL: none, as stream_work()). */
bool stream_work_prep(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx,
                      int pcz, int view, StreamBudget *b, const StreamWorkOps *ops,
                      StreamPrep prep);

#endif
