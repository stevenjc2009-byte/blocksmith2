#ifndef GEN_WORK_H
#define GEN_WORK_H

#include <stdbool.h>
#include <stdint.h>

#include "chunk.h"
#include "village.h"
#include "world.h"

/* core- (12-03): new chunks made by a second thread, the worker, and handed
 * to the game's. Pure C: the threads themselves are gen_core.c's (3DS).
 *
 * The game asks for a chunk (gen_work_ask()); the worker makes the one
 * asked for first (gen_work_step()); the game takes it when it is done
 * (gen_work_done()), copies it into the world if it is still wanted
 * (gen_work_give()) and frees its place. A place belongs to one thread at
 * a time, told by its state: FREE and DONE ones are the game's, RUNNING
 * ones the worker's; an ASKED one is whoever's takes it first.
 *
 * The worker makes ground from the seed and nothing else: it never looks at
 * the world, the meshes or a save. A chunk the save holds still comes from
 * the save, in gen_work_give(). */

#define GEN_WORK_JOBS 4  /* chunks asked for at once */
#define GEN_WORK_PLANS 4 /* most village regions one chunk looks at */

enum { GEN_WORK_FREE, GEN_WORK_ASKED, GEN_WORK_RUNNING, GEN_WORK_DONE };

typedef struct {
    int state;      /* read and written with __atomic */
    uint32_t order; /* asked for before those with a higher one */
    uint32_t seed;
    int dim, cx, cz;
    bool made; /* DONE: false when it was given up half way */
    int plans; /* the village plans it was made with, for the game's own cache */
    struct {
        int rx, rz;
        VillagePlan plan;
    } plan[GEN_WORK_PLANS];
    Chunk chunk;
} GenWorkJob;

typedef struct {
    GenWorkJob job[GEN_WORK_JOBS];
    uint32_t next; /* the next order */
    int stop;      /* the worker is to give up what it is making (__atomic) */
} GenWork;

void gen_work_init(GenWork *q);

/* ---- the game's thread ---- */

/* Ask for chunk (cx, cz) of the world with this seed, in dimension dim.
 * False: every place is taken. */
bool gen_work_ask(GenWork *q, uint32_t seed, int dim, int cx, int cz);

/* Is that chunk asked for, being made, or done and not yet taken? */
bool gen_work_pending(const GenWork *q, uint32_t seed, int dim, int cx, int cz);

/* Is there a free place? */
bool gen_work_room(const GenWork *q);

/* The done job asked for first, or NULL. It stays done until it is freed. */
GenWorkJob *gen_work_done(GenWork *q);
void gen_work_free(GenWorkJob *j);

/* Is j's chunk still worth having: of this world and dimension, not loaded
 * since, and no further from (pcx, pcz) than the stream loads chunks? */
bool gen_work_wanted(const GenWorkJob *j, const World *w, int pcx, int pcz, int view);

/* Take back every chunk asked for, not begun, and not wanted any more. */
void gen_work_drop(GenWork *q, const World *w, int pcx, int pcz, int view);

/* Put done, wanted j in the world, as world_load() would have: its village
 * plans in the game's cache, and the chunk from the save if it holds it. */
void gen_work_give(const GenWorkJob *j, World *w);

/* Every place free: nothing asked for, and what the worker is making given
 * up. wait(ctx) is called again and again until it has (it lets the worker
 * run). Before anything the worker may be using goes, or another world. */
void gen_work_drain(GenWork *q, void (*wait)(void *ctx), void *ctx);

/* ---- the worker's thread ---- */

/* Make the chunk asked for first; false if none is. */
bool gen_work_step(GenWork *q);

/* gen_work_step()'s two halves, for the tests: take the one asked for first
 * (NULL: none), and make it and hand it over. */
GenWorkJob *gen_work_claim(GenWork *q);
void gen_work_make(GenWork *q, GenWorkJob *j);

#endif
