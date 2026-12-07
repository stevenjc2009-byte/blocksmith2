#include "build.h"

#include <string.h>

#include "block.h"
#include "shape_world.h"
#include "world_coords.h"

/* BUILD-1: undo for the build tools (build.h). */

int build_undo_steps(const Build *bd)
{
    return bd->nsteps;
}

/* Forget the oldest step, moving the rest (and their cells) down. */
static void drop_oldest(Build *bd)
{
    int i, gone = bd->steps[0].n;

    memmove(bd->undo, bd->undo + gone, (size_t)(bd->steps[bd->nsteps - 1].start + bd->steps[bd->nsteps - 1].n - gone) *
                                           sizeof bd->undo[0]);
    for (i = 1; i < bd->nsteps; i++) {
        bd->steps[i - 1] = bd->steps[i];
        bd->steps[i - 1].start -= gone;
    }
    bd->nsteps--;
}

static int used(const Build *bd)
{
    return bd->nsteps ? bd->steps[bd->nsteps - 1].start + bd->steps[bd->nsteps - 1].n : 0;
}

void build_undo_begin(Build *bd, const World *w, const int anchor[3], int cells)
{
    BuildUndoStep *s;

    if (cells > BUILD_UNDO_CELLS)
        cells = BUILD_UNDO_CELLS;
    while (bd->nsteps > 0 && (bd->nsteps == BUILD_UNDO_STEPS || used(bd) + cells > BUILD_UNDO_CELLS))
        drop_oldest(bd);
    s = &bd->steps[bd->nsteps];
    memcpy(s->anchor, anchor, sizeof s->anchor);
    s->dim = w->dim;
    s->start = used(bd);
    s->n = 0;
    bd->nsteps++;
    bd->recording = true;
}

void build_undo_keep(Build *bd, const World *w, int x, int y, int z)
{
    BuildUndoStep *s = &bd->steps[bd->nsteps - 1];
    BuildUndoCell *c;

    if (!bd->recording || s->start + s->n >= BUILD_UNDO_CELLS)
        return;
    c = &bd->undo[s->start + s->n++];
    c->dx = (int16_t)(x - s->anchor[0]);
    c->dz = (int16_t)(z - s->anchor[2]);
    c->y = (uint8_t)y;
    c->block = (uint8_t)world_get(w, x, y, z);
    c->state = (uint8_t)world_shape_state(w, x, y, z);
    c->pad = 0;
}

void build_undo_end(Build *bd)
{
    if (bd->recording && bd->steps[bd->nsteps - 1].n == 0)
        bd->nsteps--; /* it changed nothing: nothing to take back */
    bd->recording = false;
}

bool build_undo_start(Build *bd, const World *w)
{
    BuildJob *j = &bd->job;

    while (bd->nsteps > 0 && bd->steps[bd->nsteps - 1].dim != w->dim)
        bd->nsteps--; /* made in the other dimension: never written here */
    if (bd->nsteps == 0)
        return false;
    memset(j, 0, sizeof *j);
    j->op = BOP_UNDO;
    j->total = bd->steps[bd->nsteps - 1].n;
    return true;
}

int build_undo_put(Build *bd, World *w, int pos, int out[3])
{
    const BuildUndoStep *s = &bd->steps[bd->nsteps - 1];
    const BuildUndoCell *c = &bd->undo[s->start + s->n - 1 - pos]; /* newest first */
    int x = s->anchor[0] + c->dx, y = c->y, z = s->anchor[2] + c->dz;

    if (world_get(w, x, y, z) == c->block && world_shape_state(w, x, y, z) == c->state)
        return 0;
    if (world_chunk(w, block_to_chunk(x), block_to_chunk(z)) == NULL)
        return 0; /* not loaded: skipped, as the tools skip it */
    if (c->state != 0)
        world_set_shape(w, x, y, z, c->block, c->state);
    else
        world_set(w, x, y, z, c->block);
    out[0] = x;
    out[1] = y;
    out[2] = z;
    return 1;
}

void build_undo_done(Build *bd)
{
    if (bd->nsteps > 0)
        bd->nsteps--;
}
