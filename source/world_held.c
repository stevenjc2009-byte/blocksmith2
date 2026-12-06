#include <stdlib.h>
#include <string.h>

#include "world_held.h"

/* bugs-2: changed chunks the store refused (world_held.h). */

static void held_drop(World *w, int k)
{
    free(w->held[k]);
    for (; k + 1 < w->held_n; k++) {
        w->held[k] = w->held[k + 1];
        w->held_cx[k] = w->held_cx[k + 1];
        w->held_cz[k] = w->held_cz[k + 1];
        w->held_dim[k] = w->held_dim[k + 1];
    }
    w->held_n--;
}

int world_held(const World *w)
{
    return w->held_n;
}

void world_held_clear(World *w)
{
    while (w->held_n > 0)
        held_drop(w, w->held_n - 1);
}

/* bugs-2: a changed chunk the store refused, copied and held (at most
 * WORLD_HELD: the oldest goes, counted lost, when it is full; no memory for
 * the copy: lost). Held for its dimension, until loaded or saved. */
void world_hold(World *w, const WorldSlot *s)
{
    int k;
    Chunk *copy;

    if (w->store == NULL || s->chunk == NULL)
        return;
    for (k = 0; k < w->held_n; k++)
        if (w->held_cx[k] == s->cx && w->held_cz[k] == s->cz && w->held_dim[k] == w->dim) {
            held_drop(w, k);
            break;
        }
    if (w->held_n == WORLD_HELD) {
        held_drop(w, 0);
        w->lost++;
    }
    copy = malloc(sizeof *copy);
    if (copy == NULL)
        return;
    memcpy(copy, s->chunk, sizeof *copy);
    k = w->held_n++;
    w->held[k] = copy;
    w->held_cx[k] = s->cx;
    w->held_cz[k] = s->cz;
    w->held_dim[k] = w->dim;
}

/* Hand the held chunks of this dimension to the store again; how many
 * still would not go. */
int world_held_retry(World *w)
{
    int k = 0, left = 0;

    while (k < w->held_n) {
        if (w->held_dim[k] != w->dim) {
            k++;
        } else if (w->store != NULL &&
                   w->store->save(w->store->ctx, w->held[k], w->held_cx[k], w->held_cz[k])) {
            held_drop(w, k);
        } else {
            left++;
            k++;
        }
    }
    return left;
}

/* Take the held copy of (cx, cz), if any, into c. */
bool world_held_take(World *w, Chunk *c, int cx, int cz)
{
    int k;

    for (k = 0; k < w->held_n; k++)
        if (w->held_cx[k] == cx && w->held_cz[k] == cz && w->held_dim[k] == w->dim) {
            memcpy(c, w->held[k], sizeof *c);
            held_drop(w, k);
            return true;
        }
    return false;
}
