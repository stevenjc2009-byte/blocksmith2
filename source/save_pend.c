#include "save_pend.h"
#include "save.h"
#include "save_region.h"

#include <stdlib.h>
#include <string.h>

/* Changed chunks put away, held until the next save (save_pend.h). */

void save_pend_init(SavePendTable *t)
{
    t->n = 0;
    t->bytes = 0;
}

static int find(const SavePendTable *t, int cx, int cz)
{
    int i;

    for (i = 0; i < t->n; i++)
        if (t->e[i].cx == cx && t->e[i].cz == cz)
            return i;
    return -1;
}

/* Entry i out of t (its data freed if gone). */
static void take_out(SavePendTable *t, int i, bool gone)
{
    t->bytes -= t->e[i].n;
    if (gone)
        free(t->e[i].data);
    t->e[i] = t->e[--t->n];
}

/* Every chunk held for region (rx, rz) written to its file at once; false
 * if they could not be (they stay held). */
static bool write_region(SaveWorld *sw, int rx, int rz)
{
    SavePendTable *t = &sw->pend;
    SaveRegionNew nw[SAVE_REGION_SLOTS];
    char path[SAVE_PATH_MAX];
    uint32_t legacy = 0;
    int i, n = 0;

    for (i = 0; i < t->n && n < SAVE_REGION_SLOTS; i++)
        if (save_region_of(t->e[i].cx) == rx && save_region_of(t->e[i].cz) == rz) {
            nw[n].cx = t->e[i].cx;
            nw[n].cz = t->e[i].cz;
            nw[n].data = t->e[i].data;
            nw[n].n = t->e[i].n;
            legacy |= t->e[i].legacy;
            n++;
        }
    if (n == 0 || !save_region_path(path, sw->dir, rx * SAVE_REGION, rz * SAVE_REGION) ||
        !save_region_write(path, rx, rz, nw, n, legacy))
        return false;
    for (i = t->n - 1; i >= 0; i--)
        if (save_region_of(t->e[i].cx) == rx && save_region_of(t->e[i].cz) == rz)
            take_out(t, i, true);
    return true;
}

/* The region file with the most chunks held, written; false if none was. */
static bool write_most(SaveWorld *sw)
{
    const SavePendTable *t = &sw->pend;
    int i, k, best = -1, most = 0;

    for (i = 0; i < t->n; i++) {
        int rx = save_region_of(t->e[i].cx), rz = save_region_of(t->e[i].cz), got = 0;

        for (k = 0; k < t->n; k++)
            got += save_region_of(t->e[k].cx) == rx && save_region_of(t->e[k].cz) == rz;
        if (got > most) {
            most = got;
            best = i;
        }
    }
    return best >= 0 &&
           write_region(sw, save_region_of(t->e[best].cx), save_region_of(t->e[best].cz));
}

/* Room for n more bytes and one more chunk, by writing region files. */
static void make_room(SaveWorld *sw, size_t n)
{
    SavePendTable *t = &sw->pend;

    while (t->n > 0 && (t->n >= SAVE_PEND_MAX || t->bytes + n > SAVE_PEND_HARD))
        if (!write_most(sw))
            return;
}

static void add(SavePendTable *t, int cx, int cz, uint8_t *data, size_t n, uint32_t legacy)
{
    SavePend *e = &t->e[t->n++];

    e->cx = cx;
    e->cz = cz;
    e->data = data;
    e->n = n;
    e->legacy = legacy;
    t->bytes += n;
}

bool save_pend_put(SaveWorld *sw, const uint8_t *data, size_t n, int cx, int cz)
{
    SavePendTable *t = &sw->pend;
    SaveRegionNew nw;
    char path[SAVE_PATH_MAX];
    uint32_t legacy;
    uint8_t *copy;
    int i;

    /* Noted now, as a write would note it: its region file is where it is. */
    if (!save_region_claim(sw, cx, cz, &legacy))
        return false;
    i = find(t, cx, cz);
    if (i >= 0) {
        legacy |= t->e[i].legacy;
        take_out(t, i, true);
    }
    make_room(sw, n);
    copy = t->n < SAVE_PEND_MAX && t->bytes + n <= SAVE_PEND_HARD ? malloc(n) : NULL;
    if (copy != NULL) {
        memcpy(copy, data, n);
        add(t, cx, cz, copy, n, legacy);
        return true;
    }
    /* No room or no memory: written at once, as before OPT-14b. */
    nw.cx = cx;
    nw.cz = cz;
    nw.data = data;
    nw.n = n;
    return save_region_path(path, sw->dir, cx, cz) &&
           save_region_write(path, save_region_of(cx), save_region_of(cz), &nw, 1, legacy);
}

bool save_pend_read(const SaveWorld *sw, Chunk *c, int cx, int cz)
{
    int i = find(&sw->pend, cx, cz);

    return i >= 0 && save_chunk_unpack(sw->pend.e[i].data, (long)sw->pend.e[i].n, cx, cz, c);
}

void save_pend_drop(SaveWorld *sw, int cx, int cz)
{
    int i = find(&sw->pend, cx, cz);

    if (i >= 0)
        take_out(&sw->pend, i, true);
}

void save_pend_back(SaveWorld *sw, int cx, int cz, uint8_t *data, size_t n, uint32_t legacy)
{
    SavePendTable *t = &sw->pend;

    int i = find(t, cx, cz);

    if (i >= 0) { /* put away again since: that one is newer */
        t->e[i].legacy |= legacy;
        free(data);
        return;
    }
    make_room(sw, n);
    if (t->n < SAVE_PEND_MAX)
        add(t, cx, cz, data, n, legacy); /* (past SAVE_PEND_HARD if the card is full) */
    else
        free(data);
}

uint32_t save_pend_legacy(const SaveWorld *sw, int cx, int cz)
{
    int i = find(&sw->pend, cx, cz);

    return i >= 0 ? sw->pend.e[i].legacy : 0;
}

void save_pend_out(SavePendTable *t, int i)
{
    take_out(t, i, false);
}

bool save_pend_due(const SaveWorld *sw)
{
    return sw->pend.bytes >= SAVE_PEND_SOFT;
}

bool save_pend_flush(SaveWorld *sw)
{
    while (sw->pend.n > 0)
        if (!write_most(sw))
            return false;
    return true;
}

void save_pend_free(SavePendTable *t)
{
    while (t->n > 0)
        take_out(t, t->n - 1, true);
    t->bytes = 0;
}
