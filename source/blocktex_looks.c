#include "blocktex_internal.h"

/* v0.4.0 looks job: tiles drawn so a wall of them does not show the
 * tile. Gravel as pebbles with grout (they wrap round the tile, so the
 * join is seamless), and the soft light and dark patches of the grass
 * top. Own pixel art, drawn in code. */

#define PEBBLE_CELL 4 /* a pebble's cell: 4 x 4 cells in a tile */
#define PEBBLE_N (BLOCKTEX_TILE / PEBBLE_CELL)

/* The point of a gravel cell, jittered inside it. */
static int pebble_at(int cell_x, int cell_y, int *px, int *py)
{
    uint32_t h = hash3((uint32_t)(cell_x & (PEBBLE_N - 1)), (uint32_t)(cell_y & (PEBBLE_N - 1)), 120);

    *px = cell_x * PEBBLE_CELL + (int)(h % PEBBLE_CELL);
    *py = cell_y * PEBBLE_CELL + (int)((h >> 8) % PEBBLE_CELL);
    return (int)(h >> 16);
}

/* Distance across the tile, the short way round. */
int blocktex_wrap(int d)
{
    d &= BLOCKTEX_TILE - 1;
    return d > BLOCKTEX_TILE / 2 ? d - BLOCKTEX_TILE : d;
}

uint32_t blocktex_gravel_texel(int x, int y)
{
    int best = 1 << 20, second = 1 << 20, id = 0, cx, cy, v, d;
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, 18);

    for (cy = y / PEBBLE_CELL - 1; cy <= y / PEBBLE_CELL + 1; cy++)
        for (cx = x / PEBBLE_CELL - 1; cx <= x / PEBBLE_CELL + 1; cx++) {
            int px, py, dx, dy, q, k = pebble_at(cx, cy, &px, &py);

            dx = blocktex_wrap(x - px);
            dy = blocktex_wrap(y - py);
            q = dx * dx + dy * dy;
            if (q < best) {
                second = best;
                best = q;
                id = k;
            } else if (q < second) {
                second = q;
            }
        }
    v = 128 + (id % 50) - 25 + wobble(h, 6);
    if (second - best < 3)
        v -= 26; /* grout between pebbles */
    d = id % 5 == 0 ? 6 : 0;
    return rgb(v + d + d / 2, v + d / 2, v - d);
}

/* The grass top's patches: a soft value noise on a 4-texel lattice that
 * wraps, -9 .. +9, added to the blades. */
int blocktex_grass_patch(int x, int y)
{
    int gx = x / 4, gy = y / 4, fx = x % 4, fy = y % 4;
    int a = (int)(hash3((uint32_t)(gx & 3), (uint32_t)(gy & 3), 121) % 19u) - 9;
    int b = (int)(hash3((uint32_t)((gx + 1) & 3), (uint32_t)(gy & 3), 121) % 19u) - 9;
    int c = (int)(hash3((uint32_t)(gx & 3), (uint32_t)((gy + 1) & 3), 121) % 19u) - 9;
    int e = (int)(hash3((uint32_t)((gx + 1) & 3), (uint32_t)((gy + 1) & 3), 121) % 19u) - 9;
    int top = a * (4 - fx) + b * fx, bottom = c * (4 - fx) + e * fx;

    return (top * (4 - fy) + bottom * fy) / 16;
}

/* Wrapping value noise on a lattice of `cell` texels (a divisor of 16),
 * -amp .. +amp; smooth between lattice points, seamless across tiles. */
int blocktex_vnoise(int x, int y, int cell, int amp, uint32_t seed)
{
    uint32_t span = (uint32_t)(2 * amp + 1);
    int n = BLOCKTEX_TILE / cell, gx = x / cell, gy = y / cell, fx = x % cell, fy = y % cell;
    int a = (int)(hash3((uint32_t)(gx % n), (uint32_t)(gy % n), seed) % span) - amp;
    int b = (int)(hash3((uint32_t)((gx + 1) % n), (uint32_t)(gy % n), seed) % span) - amp;
    int c = (int)(hash3((uint32_t)(gx % n), (uint32_t)((gy + 1) % n), seed) % span) - amp;
    int e = (int)(hash3((uint32_t)((gx + 1) % n), (uint32_t)((gy + 1) % n), seed) % span) - amp;
    int top = a * (cell - fx) + b * fx, bottom = c * (cell - fx) + e * fx;

    return (top * (cell - fy) + bottom * fy) / (cell * cell);
}

/* Stone: grey with two scales of soft light and dark, so a wall of it has
 * no blotch that repeats loudly. Also the ground of every ore tile. */
uint32_t blocktex_stone_texel(int x, int y)
{
    int v = 124 + wobble(hash3((uint32_t)x, (uint32_t)y, 3), 10) + blocktex_vnoise(x, y, 4, 10, 4) + blocktex_vnoise(x, y, 8, 9, 5);

    return rgb(v, v, v + 2);
}

/* Is texel (x, y) in one of an ore's `n` clusters (3 to 5)? The centres
 * are spread over the tile by a fixed shuffle (no two share a row or a
 * column, none in line with the next), jittered by up to 4 texels, and the
 * distance wraps round the tile. The first cluster is always the big one;
 * the rest are a plus of 5 texels, 9 or about 13. 2 for a lit texel, 1 for
 * its shade, 0 for none. */
int blocktex_ore_cluster(int x, int y, uint32_t seed, int n)
{
    static const int k_row[6] = { 2, 4, 0, 3, 1, 5 };
    int k;

    for (k = 0; k < n; k++) {
        uint32_t h = hash3((uint32_t)k, seed, 61);
        int cx = k * BLOCKTEX_TILE / n + (int)(h % 5u);
        int cy = (n == 3 ? (k == 0 ? 1 : k == 1 ? 2 : 0) : k_row[k] % n) * BLOCKTEX_TILE / n + (int)((h >> 8) % 5u);
        int dx = blocktex_wrap(x - cx), dy = blocktex_wrap(y - cy), d2 = dx * dx + dy * dy;
        int size = k == 0 ? 2 : (int)((h >> 16) % 3u);

        if (d2 <= (size == 0 ? 1 : size == 1 ? 2 : 4) && (d2 != 4 || ((h >> 20) + (unsigned)(dx + dy)) % 2u == 0))
            return dx + dy < 0 ? 2 : 1;
    }
    return 0;
}

/* Leaves: the dark gaps are little blobs laid brick-fashion (every other
 * row of them slid a texel), and a soft light and dark lies over the lot. */
int blocktex_leaf_gap(int x, int y, int conifer)
{
    uint32_t h = hash3((uint32_t)x, (uint32_t)y, conifer ? 52 : 51);
    uint32_t blob = hash3((uint32_t)(((x + (int)(hash3((uint32_t)(y / 2), 0, 55) % 16u)) & 15) / 2), (uint32_t)(y / 2), conifer ? 53 : 54);

    if (conifer)
        return (h >> 11) % 6 == 0 || (x % 4 == 2 && (blob % 3) == 0 && y % 3 != 0);
    return (blob % 5) == 0 || (h >> 11) % 11 == 0;
}

int blocktex_leaf_soft(int x, int y)
{
    return blocktex_vnoise(x, y, 4, 9, 6);
}

/* Obsidian: near black with scattered purple glints, each one texel or
 * two (the hash of a texel, and of its left and upper neighbours). */
uint32_t blocktex_obsidian_texel(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 228), 5);
    uint32_t a = hash3((uint32_t)x, (uint32_t)y, 229);
    uint32_t l = hash3((uint32_t)((x + 15) & 15), (uint32_t)y, 229);
    uint32_t u = hash3((uint32_t)x, (uint32_t)((y + 15) & 15), 229);

    if (a % 10 == 0 || (l % 10 == 0 && (l >> 9) % 2 == 0) || (u % 10 == 0 && (u >> 9) % 2 == 0))
        return rgb(50 + d, 30 + d, 76 + d);
    return rgb(20 + d, 14 + d, 30 + d);
}

/* Cobblestone: ten round stones of mixed sizes laid so no seam runs
 * straight across, wrapping round the tile; each lit from the upper left,
 * dark where two of them meet. */
int blocktex_cobble_shade(int x, int y)
{
    static const signed char k_at[10][2] = { { 2, 1 }, { 8, 2 }, { 13, 0 }, { 5, 6 }, { 11, 6 },
                                             { 0, 8 }, { 3, 12 }, { 8, 11 }, { 13, 12 }, { 15, 4 } };
    int best = 1 << 20, second = 1 << 20, at = 0, k, v, gap;

    for (k = 0; k < 10; k++) {
        int dx = blocktex_wrap(x - k_at[k][0]), dy = blocktex_wrap(y - k_at[k][1]), q = dx * dx + dy * dy;

        if (q < best) {
            second = best;
            best = q;
            at = k;
        } else if (q < second) {
            second = q;
        }
    }
    gap = second - best;
    if (gap < 5)
        return 74 + wobble(hash3((uint32_t)x, (uint32_t)y, 19), 5); /* the gap */
    v = 118 + (int)(hash3((uint32_t)at, 3, 17) % 29u) - 14 + wobble(hash3((uint32_t)x, (uint32_t)y, 18), 5);
    return v - 4 * (blocktex_wrap(x - k_at[at][0]) + blocktex_wrap(y - k_at[at][1])); /* a round top, lit from the upper left */
}

/* Mossy cobble: moss over 4-texel patches (they wrap) and the gaps round them. */
int blocktex_moss_at(int x, int y, int v)
{
    uint32_t patch = hash3((uint32_t)((x / 4) & 3), (uint32_t)((y / 4) & 3), 20);

    return patch % 100 < 35 || (v < 90 && patch % 100 < 60);
}
