#include "dropped.h"
#include "item.h"
#include "tool.h"

/* bugs-7: the place for a new drop when the list is full (dropped.c). */

#define DROPPED_COMPACT 3.0f /* blocks: equal drops this near join to make room */

/* Is a worth less than b? A plain stack before a tool, a small stack before
 * a big one, an old one before a young one. */
static int worth_less(const DroppedItem *a, const DroppedItem *b)
{
    int ta = tool_is(a->id), tb = tool_is(b->id);

    if (ta != tb)
        return ta < tb;
    if (a->count != b->count)
        return a->count < b->count;
    return a->age > b->age;
}

DroppedItem *dropped_room(Dropped *d)
{
    int i, j, worst = 0;

    for (i = 0; i < DROPPED_MAX; i++) { /* two equal ones near each other join */
        DroppedItem *a = &d->d[i];

        if (!a->live || tool_is(a->id))
            continue;
        for (j = i + 1; j < DROPPED_MAX; j++) {
            DroppedItem *b = &d->d[j];
            float dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z;

            if (b->live && b->id == a->id && a->count + b->count <= item_count_max(a->id) &&
                dx * dx + dy * dy + dz * dz <= DROPPED_COMPACT * DROPPED_COMPACT) {
                DroppedItem *keep = a->age >= b->age ? a : b, *gone = keep == a ? b : a;

                keep->count = a->count + b->count;
                gone->live = false;
                return gone;
            }
        }
    }
    for (i = 1; i < DROPPED_MAX; i++)
        if (worth_less(&d->d[i], &d->d[worst]))
            worst = i;
    return &d->d[worst];
}
