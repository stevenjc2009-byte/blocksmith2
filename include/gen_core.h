#ifndef GEN_CORE_H
#define GEN_CORE_H

#include "gen_work.h"

/* core- (12-03): the New 3DS's spare core (core 2) makes new land: a thread
 * there is gen_work.h's worker, so the game's own frames are not held up by
 * it. An old 3DS has no such core and never gets the thread; nor does a run
 * the system refuses it to (a .3dsx whose host title may not use core 2) or
 * one with no memory for it. There, and on a PC, gen_core() is NULL and the
 * game makes its own land as it always has. */

/* The worker's queue, the thread begun the first time; NULL: no worker. */
GenWork *gen_core(void);

/* Wake the worker: something was asked for. */
void gen_core_kick(void);

/* gen_work_drain(), if there is a worker: before the world goes, or its
 * dimension changes (meshes_free()). */
void gen_core_drain(void);

/* End the thread and free what it used: as the game ends. */
void gen_core_exit(void);

#endif
