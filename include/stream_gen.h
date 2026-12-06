#ifndef STREAM_GEN_H
#define STREAM_GEN_H

#include "gen_work.h"
#include "stream_work.h"

/* core- (12-03): the stream's work (stream_work.h) with the chunks made by
 * a worker (gen_work.h): the game only takes them in and builds meshes.
 *
 * Chunks are asked for nearest first, in stream_next()'s order, as many as
 * the worker has places for. A mesh is built as soon as its chunk and its
 * eight neighbours are loaded, the nearest ring's first, so meshes are not
 * held up by chunks still being made further out. Taking a chunk in and a
 * piece of a mesh are each a piece of the budget, in turn, so neither can
 * hold up the other. */

/* The nearest chunk round (pcx, pcz) not loaded and not asked for, in
 * (*cx, *cz); false if none. */
bool stream_gen_load(const World *w, const GenWork *q, int pcx, int pcz, int view, int *cx, int *cz);

/* The nearest chunk loaded, with its eight neighbours, and not meshed. */
bool stream_gen_mesh(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx,
                     int pcz, int view, int *cx, int *cz);

typedef struct {
    StreamWorkOps ops;                             /* load is not used */
    void (*take)(void *ctx, const GenWorkJob *j);  /* take a wanted chunk in (gen_work_give()) */
    void (*kick)(void *ctx);                       /* chunks were asked for: the worker wakes */
} StreamGenOps;

/* Ask, take and mesh while b allows; as stream_work(). */
bool stream_gen(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                int view, StreamBudget *b, const StreamGenOps *ops, GenWork *q);

#endif
