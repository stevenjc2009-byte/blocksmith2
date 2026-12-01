#include "netclient.h"

#include <stdlib.h>
#include <string.h>

#include "chunk.h"
#include "chunk_state.h"

/* mp-: the block edits the client keeps, a chunk at a time (netclient.h).
 * The chunks sit in an open hash (linear probing); each chunk's edits are
 * kept sorted by cell so a lookup is a binary search and a whole list
 * from the server (sent in cell order) is a run of appends. */

static unsigned hash(int32_t cx, int32_t cz)
{
    uint32_t h = (uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u;

    return (h ^ (h >> 15)) % NETC_CHUNKS;
}

NetChunkEdits *netclient_chunk_find(NetClient *nc, int32_t cx, int32_t cz, bool make)
{
    unsigned i = hash(cx, cz), k;

    for (k = 0; k < NETC_CHUNKS; k++, i = (i + 1) % NETC_CHUNKS) {
        NetChunkEdits *ce = &nc->chunks[i];

        if (!ce->used) {
            /* keep a quarter free so probes stay short */
            if (!make || nc->chunk_count >= NETC_CHUNKS * 3 / 4)
                return NULL;
            ce->used = true;
            ce->cx = cx;
            ce->cz = cz;
            ce->n = 0;
            nc->chunk_count++;
            return ce;
        }
        if (ce->cx == cx && ce->cz == cz)
            return ce;
    }
    return NULL;
}

void netclient_chunk_forget(NetClient *nc, int32_t cx, int32_t cz)
{
    NetChunkEdits *ce = netclient_chunk_find(nc, cx, cz, false);
    unsigned i, j;

    if (!ce)
        return;
    free(ce->e);
    memset(ce, 0, sizeof *ce);
    nc->chunk_count--;
    /* Move later entries of the run back so no probe stops short. */
    i = (unsigned)(ce - nc->chunks);
    for (j = (i + 1) % NETC_CHUNKS; nc->chunks[j].used; j = (j + 1) % NETC_CHUNKS) {
        unsigned home = hash(nc->chunks[j].cx, nc->chunks[j].cz);
        /* j may move to the hole at i unless its home lies in (i, j] */
        bool stays = i <= j ? (home > i && home <= j) : (home > i || home <= j);

        if (stays)
            continue;
        nc->chunks[i] = nc->chunks[j];
        memset(&nc->chunks[j], 0, sizeof nc->chunks[j]);
        i = j;
    }
}

bool netclient_chunk_put(NetChunkEdits *ce, const NetCellEdit *e)
{
    int lo = 0, hi = ce->n;

    if (ce->n > 0 && ce->e[ce->n - 1].cell < e->cell) {
        lo = hi = ce->n; /* in order: append */
    } else {
        while (lo < hi) {
            int mid = (lo + hi) / 2;

            if (ce->e[mid].cell < e->cell)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo < ce->n && ce->e[lo].cell == e->cell) {
            ce->e[lo] = *e;
            return true;
        }
    }
    if (ce->n == ce->cap) {
        int cap = ce->cap ? ce->cap * 2 : 16;
        NetCellEdit *grown;

        if (cap > NET_CELLS)
            cap = NET_CELLS;
        grown = realloc(ce->e, (size_t)cap * sizeof *grown);
        if (!grown || cap == ce->cap)
            return false;
        ce->e = grown;
        ce->cap = cap;
    }
    memmove(ce->e + lo + 1, ce->e + lo, (size_t)(ce->n - lo) * sizeof *ce->e);
    ce->e[lo] = *e;
    ce->n++;
    return true;
}

int netclient_chunk_edits(const NetClient *nc, int cx, int cz, const NetCellEdit **e)
{
    const NetChunkEdits *ce = netclient_chunk_find((NetClient *)nc, cx, cz, false);

    *e = ce && ce->n ? ce->e : NULL;
    return ce ? ce->n : 0;
}

int netclient_apply(const NetClient *nc, Chunk *c, int cx, int cz)
{
    const NetCellEdit *e;
    int n = netclient_chunk_edits(nc, cx, cz, &e), i;

    for (i = 0; i < n; i++) {
        int lx, y, lz;

        net_uncell(e[i].cell, &lx, &y, &lz);
        chunk_set(c, lx, y, lz, e[i].block);
        chunk_state_set(c, lx, y, lz, e[i].state);
    }
    return n;
}
