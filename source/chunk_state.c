#include "chunk_state.h"

#include <string.h>

/* shp-: the cells' states (chunk_state.h), a sorted list searched by
 * halves. */

static int cell(int x, int y, int z)
{
    return (y * CHUNK_SIZE + z) * CHUNK_SIZE + x;
}

static bool inside(int x, int y, int z)
{
    return x >= 0 && x < CHUNK_SIZE && y >= 0 && y < WORLD_HEIGHT && z >= 0 && z < CHUNK_SIZE;
}

/* The first place in the list at or past cell at. */
static int find(const Chunk *c, int at)
{
    int lo = 0, hi = c->state_n;

    while (lo < hi) {
        int mid = (lo + hi) / 2;

        if (c->state_at[mid] < at)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

void chunk_state_clear(Chunk *c)
{
    c->state_n = 0;
    memset(c->state_at, 0, sizeof c->state_at);
    memset(c->state_val, 0, sizeof c->state_val);
}

int chunk_state(const Chunk *c, int x, int y, int z)
{
    int at, i;

    if (c->state_n == 0 || !inside(x, y, z))
        return 0;
    at = cell(x, y, z);
    i = find(c, at);
    return i < c->state_n && c->state_at[i] == at ? c->state_val[i] : 0;
}

bool chunk_state_set(Chunk *c, int x, int y, int z, int state)
{
    int at, i, n = c->state_n;

    if (!inside(x, y, z) || state < 0 || state > 255)
        return false;
    at = cell(x, y, z);
    i = find(c, at);
    if (i < n && c->state_at[i] == at) {
        if (state != 0) {
            c->state_val[i] = (uint8_t)state;
            return true;
        }
        memmove(&c->state_at[i], &c->state_at[i + 1], (size_t)(n - i - 1) * sizeof c->state_at[0]);
        memmove(&c->state_val[i], &c->state_val[i + 1], (size_t)(n - i - 1) * sizeof c->state_val[0]);
        c->state_n--;
        c->state_at[n - 1] = 0; /* unused entries stay 0 (chunk_state_clear()) */
        c->state_val[n - 1] = 0;
        return true;
    }
    if (state == 0)
        return true;
    if (n >= CHUNK_STATE_MAX)
        return false;
    memmove(&c->state_at[i + 1], &c->state_at[i], (size_t)(n - i) * sizeof c->state_at[0]);
    memmove(&c->state_val[i + 1], &c->state_val[i], (size_t)(n - i) * sizeof c->state_val[0]);
    c->state_at[i] = (uint16_t)at;
    c->state_val[i] = (uint8_t)state;
    c->state_n++;
    return true;
}
