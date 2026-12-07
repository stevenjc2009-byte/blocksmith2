/* The chunk sets of save.h: which chunks have a file (moved out of save.c
 * when the look's settings bytes took it past 400 lines). */
#include "save.h"

#include <stdint.h>
#include <stdlib.h>

#define SET_CAP_MAX (1 << 24) /* the chunk set's most places: 8 million saved chunks */

/* --- Chunk sets --- */

void save_set_init(SaveChunkSet *s)
{
    s->xz = NULL;
    s->used = NULL;
    s->count = 0;
    s->cap = 0;
}

static uint32_t hash_xz(int cx, int cz)
{
    uint32_t h = (uint32_t)cx * 0x9E3779B1u ^ (uint32_t)cz * 0x85EBCA77u;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    return h ^ (h >> 12);
}

/* The index where (cx, cz) is, or the free one where it would go. */
static int find(const SaveChunkSet *s, int cx, int cz)
{
    int i = (int)(hash_xz(cx, cz) & (uint32_t)(s->cap - 1));

    while (s->used[i] && (s->xz[2 * i] != cx || s->xz[2 * i + 1] != cz))
        i = (i + 1) & (s->cap - 1);
    return i;
}

static bool grow(SaveChunkSet *s)
{
    SaveChunkSet bigger;
    int i;

    if (s->cap < 0 || s->cap >= SET_CAP_MAX)
        return false;
    bigger.cap = s->cap ? s->cap * 2 : 64;
    bigger.count = 0;
    bigger.xz = malloc((size_t)bigger.cap * 2 * sizeof(int32_t));
    bigger.used = calloc((size_t)bigger.cap, 1);
    if (!bigger.xz || !bigger.used) {
        free(bigger.xz);
        free(bigger.used);
        return false;
    }
    for (i = 0; i < s->cap; i++)
        if (s->used[i]) {
            int k = find(&bigger, s->xz[2 * i], s->xz[2 * i + 1]);

            bigger.used[k] = 1;
            bigger.xz[2 * k] = s->xz[2 * i];
            bigger.xz[2 * k + 1] = s->xz[2 * i + 1];
            bigger.count++;
        }
    save_set_free(s);
    *s = bigger;
    return true;
}

bool save_set_add(SaveChunkSet *s, int cx, int cz)
{
    int k;

    if (save_set_has(s, cx, cz))
        return true;
    if ((s->count + 1) * 2 > s->cap && !grow(s))
        return false;
    k = find(s, cx, cz);
    s->used[k] = 1;
    s->xz[2 * k] = cx;
    s->xz[2 * k + 1] = cz;
    s->count++;
    return true;
}

bool save_set_has(const SaveChunkSet *s, int cx, int cz)
{
    return s->cap > 0 && s->used[find(s, cx, cz)];
}

void save_set_remove(SaveChunkSet *s, int cx, int cz)
{
    int i, k, home;

    if (!save_set_has(s, cx, cz))
        return;
    i = find(s, cx, cz);
    s->used[i] = 0;
    s->count--;
    /* Pull back each pair after it that could not be found past the gap. */
    for (k = (i + 1) & (s->cap - 1); s->used[k]; k = (k + 1) & (s->cap - 1)) {
        home = (int)(hash_xz(s->xz[2 * k], s->xz[2 * k + 1]) & (uint32_t)(s->cap - 1));
        if (i <= k ? (home > i && home <= k) : (home > i || home <= k))
            continue;
        s->used[i] = 1;
        s->xz[2 * i] = s->xz[2 * k];
        s->xz[2 * i + 1] = s->xz[2 * k + 1];
        s->used[k] = 0;
        i = k;
    }
}

void save_set_free(SaveChunkSet *s)
{
    free(s->xz);
    free(s->used);
    save_set_init(s);
}
