#include "save_shape.h"

#include "chunk_state.h"
#include "save.h"

/* shp-: a chunk file's cell states (save_shape.h). */

size_t save_state_pack(const Chunk *c, uint8_t *out)
{
    size_t n = 0;
    int i;

    if (c->state_n == 0)
        return 0;
    out[n++] = (uint8_t)(c->state_n & 0xFF);
    out[n++] = (uint8_t)(c->state_n >> 8);
    for (i = 0; i < c->state_n; i++) {
        out[n++] = (uint8_t)(c->state_at[i] & 0xFF);
        out[n++] = (uint8_t)(c->state_at[i] >> 8);
        out[n++] = c->state_val[i];
    }
    return n;
}

bool save_state_unpack(const uint8_t *in, size_t n, Chunk *c)
{
    size_t count, i;
    long last = -1;

    chunk_state_clear(c);
    if (n == 0)
        return true;
    if (n < 2)
        return false;
    count = (size_t)in[0] | (size_t)in[1] << 8;
    if (count == 0 || count > CHUNK_STATE_MAX || n != 2 + 3 * count)
        return false;
    for (i = 0; i < count; i++) {
        const uint8_t *p = in + 2 + 3 * i;
        long at = (long)p[0] | (long)p[1] << 8;

        if (at <= last || at >= SAVE_CHUNK_BLOCKS || p[2] == 0)
            return false;
        c->state_at[i] = (uint16_t)at;
        c->state_val[i] = p[2];
        last = at;
    }
    c->state_n = (uint16_t)count;
    return true;
}
