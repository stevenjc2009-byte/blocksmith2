#include <stdbool.h>
#include <string.h>

#include "block.h"
#include "light_sky.h"
#include "under.h"

/* The world-side sky light calls (light_sky.h; overnight 11-30: lighting):
 * one cell's sky level read straight from the loaded chunks, and which
 * chunks a block edit can change the sky light of. Split from light_sky.c,
 * which keeps light_sky_build() and its grid. */

#define R LIGHT_SKY_REACH
#define SIDE (2 * R + 1)

static const signed char k_step[6][3] = {
    { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 },
};

static bool is_leaf(int b)
{
    return b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES;
}

/* Does block b let sky light through sideways? */
static bool passes(int b)
{
    return !block_opaque(b) && !is_leaf(b);
}

/* The open sky left over world cell (x, y, z), counting the cells above it
 * only: LIGHT_SKY less a level a leaf, 0 once an opaque block covers it.
 * An unloaded chunk is air. */
static int column_level(const World *w, int x, int y, int z)
{
    const Chunk *o = world_chunk(w, block_to_chunk(x), block_to_chunk(z));
    int lx = x - block_to_chunk(x) * CHUNK_SIZE, lz = z - block_to_chunk(z) * CHUNK_SIZE;
    int l = LIGHT_SKY, yy;

    if (o == NULL)
        return LIGHT_SKY;
    for (yy = y + 1; yy < WORLD_HEIGHT && l > 0; yy++) {
        int b = o->blocks[yy][lz][lx];

        if (is_leaf(b))
            l -= LIGHT_SKY_LEAF;
        else if (block_opaque(b))
            return 0;
    }
    return l < 0 ? 0 : l;
}

/* The sky level of see-through world cell (x, y, z), y in the world. */
static int search(const World *w, int x, int y, int z)
{
    /* A search out from (x, y, z) through see-through cells, a step at a
     * time: a cell d steps away under sky level l gives l - d steps of
     * light. Stops once nothing farther can beat the best so far. */
    static unsigned char seen[SIDE][SIDE][SIDE];
    static short queue[SIDE * SIDE * SIDE][3];
    int head = 0, tail = 0, best = 0, d = 0, layer_end;

    memset(seen, 0, sizeof seen);
    seen[R][R][R] = 1;
    queue[tail][0] = 0;
    queue[tail][1] = 0;
    queue[tail++][2] = 0;
    layer_end = tail;
    while (head < tail) {
        int dx = queue[head][0], dy = queue[head][1], dz = queue[head][2], f, l;

        if (head == layer_end) { /* every cell d steps away is done */
            d++;
            layer_end = tail;
            if (best >= LIGHT_SKY - LIGHT_SKY_STEP * d)
                break;
        }
        head++;
        l = column_level(w, x + dx, y + dy, z + dz) - LIGHT_SKY_STEP * d;
        if (l > best)
            best = l;
        if (best >= LIGHT_SKY - LIGHT_SKY_STEP * d)
            break;
        if (d >= R)
            continue;
        for (f = 0; f < 6; f++) {
            int nx = dx + k_step[f][0], ny = dy + k_step[f][1], nz = dz + k_step[f][2];

            if (seen[ny + R][nz + R][nx + R] || y + ny < 0)
                continue;
            seen[ny + R][nz + R][nx + R] = 1;
            if (y + ny >= WORLD_HEIGHT) {
                l = LIGHT_SKY - LIGHT_SKY_STEP * (d + 1); /* the open sky over the world */
                if (l > best)
                    best = l;
                continue;
            }
            if (!passes(world_get(w, x + nx, y + ny, z + nz)))
                continue;
            queue[tail][0] = (short)nx;
            queue[tail][1] = (short)ny;
            queue[tail++][2] = (short)nz;
        }
    }
    return best;
}

int light_sky_world(const World *w, int x, int y, int z)
{
    int f, best = 0;

    if (y >= WORLD_HEIGHT || !dim_info(w->dim)->sky_light) /* und-: a haze (the one below) lights every cell */
        return LIGHT_SKY;
    if (y < 0)
        return 0;
    if (passes(world_get(w, x, y, z)))
        return search(w, x, y, z);
    /* An opaque cell: the light on its faces, its brightest see-through
     * neighbour's. */
    for (f = 0; f < 6; f++) {
        int nx = x + k_step[f][0], ny = y + k_step[f][1], nz = z + k_step[f][2], l = 0;

        if (ny >= WORLD_HEIGHT)
            l = LIGHT_SKY;
        else if (ny >= 0 && passes(world_get(w, nx, ny, nz)))
            l = search(w, nx, ny, nz);
        if (l > best)
            best = l;
    }
    return best;
}

bool light_sky_touched_box(const World *w, int x, int y, int z, int box[4])
{
    int dx, dz;

    if (y < 0 || y >= WORLD_HEIGHT)
        return false;
    /* Any cell within R steps under the open sky (over the highest opaque
     * block of its column; leaves dim but do not cover)? Then the edit can
     * have changed sky light: the column under it, and R steps sideways
     * from that, and the ring a mesh samples. Otherwise every cell it
     * could reach was dark before and is dark now. */
    for (dz = -R; dz <= R; dz++) {
        int rx = R - (dz < 0 ? -dz : dz);

        for (dx = -rx; dx <= rx; dx++) {
            int reach = rx - (dx < 0 ? -dx : dx); /* steps left for y */

            /* The highest cell in reach sees the most sky of its column. */
            if (column_level(w, x + dx, y + reach, z + dz) > 0)
                goto touched;
        }
    }
    return false;
touched:
    box[0] = block_to_chunk(x - R - 1);
    box[1] = block_to_chunk(z - R - 1);
    box[2] = block_to_chunk(x + R + 1);
    box[3] = block_to_chunk(z + R + 1);
    return true;
}
