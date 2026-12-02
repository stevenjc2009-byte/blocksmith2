#include "caves.h"

#include <limits.h>
#include <stddef.h>

#include "block.h"
#include "structure.h"

/* Caves (caves.h). Three noises, each sampled on a grid of world points
 * SX blocks apart across and SY up, and blended in a straight line between
 * them. The tunnels' two are a coarse value noise (its random values every
 * 2 * SX across and 2 * SY up) plus a fine one at half the strength (every
 * grid point); the caverns' is the coarse kind only. A box of the grid
 * (SX by SY by SX cells) is walked cell by cell only when its corners
 * leave room for a cave: a straight blend never goes past its corners. */

#define SX 8
#define SY 4
#define NXS (CHUNK_SIZE / SX + 1)  /* grid points across a chunk, its edges both */
#define NYS (WORLD_HEIGHT / SY + 1)
#define FIELDS 3                   /* the two tunnel noises, the caverns' */
#define TUNNEL 3500                /* |noise| under this, both of them: a tunnel */
#define CHEESE 22000               /* the caverns' noise over this: a cavern */
#define TAPER 2200                 /* how much harder, a block nearer a cavern's top or bottom */
#define TAPER_BAND 8               /* blocks from CAVE_CHEESE_LO or _HI that taper */
#define BLEND (SY * SX * SX)       /* a cell's blend is this many times the noise */

/* Is block what the ground itself holds at height y of column k, as
 * terrain_fill_chunk() laid it (or ore in its stone, ores.h)? Not a tree,
 * a building or a path put down since. */
static bool ground(const TerrainColumn *k, int y, int block)
{
    int want;

    if (y > k->height)
        return false;
    if (y == k->height)
        want = k->surface;
    else if (y < k->height - k->depth)
        want = BLOCK_STONE;
    else
        want = k->under == BLOCK_TERRACOTTA ? terrain_band_block(y) : k->under;
    return block == want || (want == BLOCK_STONE && block_is_ore(block));
}

/* A random value -32768 .. 32767 for noise f at whole-number point (x, y, z). */
static int lattice(uint32_t seed, int f, int x, int y, int z)
{
    uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)f * 0x85EBCA77u ^ (uint32_t)x * 0xC2B2AE3Du ^
                 (uint32_t)y * 0x27D4EB2Fu ^ (uint32_t)z * 0x165667B1u;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return (int)(h >> 16) - 32768;
}

/* One chunk's carving: its grid of noise and its ground. */
typedef struct {
    Chunk *c;
    uint32_t seed;
    int cx, cz;
    const TerrainColumn (*col)[CHUNK_SIZE];
    TerrainGrid *grid;                   /* the chunk's grid (terrain_grid.h), or NULL */
    int s[FIELDS][NXS][NYS][NXS];        /* the noises at the grid points, [x][y][z] */
    int cap[CHUNK_SIZE][CHUNK_SIZE];     /* the highest cell each column may carve, [z][x] */
    int row_cap[CHUNK_SIZE][NXS - 1];    /* the highest of a box's row of them, [z][x / SX] */
} Carve;

/* The noises at every grid point of the chunk up to height level last
 * (no box above it is walked). A chunk is two grid steps across and the
 * coarse noise one, so grid point i sits on the coarse point i / 2 when i
 * is even and halfway between two when it is odd. */
static void sample(Carve *k, int last)
{
    int lat[FIELDS][2][NYS / 2 + 1][2]; /* the coarse values: [x][y][z] */
    int f, i, j, n;

    for (f = 0; f < FIELDS; f++)
        for (i = 0; i < 2; i++)
            for (j = 0; j <= (last + 1) / 2; j++)
                for (n = 0; n < 2; n++)
                    lat[f][i][j][n] = lattice(k->seed, f, k->cx + i, j, k->cz + n);
    for (f = 0; f < FIELDS; f++)
        for (i = 0; i < NXS; i++)
            for (j = 0; j <= last; j++)
                for (n = 0; n < NXS; n++) {
                    int i0 = i / 2, i1 = (i + 1) / 2, j0 = j / 2, j1 = (j + 1) / 2, n0 = n / 2, n1 = (n + 1) / 2;
                    int v = lat[f][i0][j0][n0] + lat[f][i1][j0][n0] + lat[f][i0][j1][n0] + lat[f][i1][j1][n0] +
                            lat[f][i0][j0][n1] + lat[f][i1][j0][n1] + lat[f][i0][j1][n1] + lat[f][i1][j1][n1];

                    v /= 8;
                    if (f < 2) /* the tunnels' fine noise, at half strength */
                        v += lattice(k->seed, f + FIELDS, 2 * k->cx + i, j, 2 * k->cz + n) / 2;
                    k->s[f][i][j][n] = v;
                }
}

/* Is column (x, z) under a sea or river (its ground no higher than
 * TERRAIN_SEA), or one beside it in this chunk? */
static bool wet_by(const Carve *k, int x, int z)
{
    const TerrainColumn(*col)[CHUNK_SIZE] = k->col;

    return col[z][x].height <= TERRAIN_SEA || (x > 0 && col[z][x - 1].height <= TERRAIN_SEA) ||
           (x + 1 < CHUNK_SIZE && col[z][x + 1].height <= TERRAIN_SEA) ||
           (z > 0 && col[z - 1][x].height <= TERRAIN_SEA) ||
           (z + 1 < CHUNK_SIZE && col[z + 1][x].height <= TERRAIN_SEA);
}

/* The same for the columns along the chunk's sides, against the next
 * chunks' columns just past them (terrain_edge_heights()), worked out only
 * for the side columns that may still carve. */
static void dry_edges(Carve *k)
{
    unsigned want[4] = { 0, 0, 0, 0 };
    int edge[4][CHUNK_SIZE], t, side;

    for (t = 0; t < CHUNK_SIZE; t++) {
        want[0] |= (unsigned)(k->cap[t][0] > 0) << t;
        want[1] |= (unsigned)(k->cap[t][CHUNK_SIZE - 1] > 0) << t;
        want[2] |= (unsigned)(k->cap[0][t] > 0) << t;
        want[3] |= (unsigned)(k->cap[CHUNK_SIZE - 1][t] > 0) << t;
    }
    if (k->grid != NULL)
        terrain_grid_edge_heights(k->grid, want, edge);
    else
        terrain_edge_heights(k->seed, k->cx, k->cz, want, edge);
    for (side = 0; side < 4; side++)
        for (t = 0; t < CHUNK_SIZE; t++)
            if (want[side] >> t & 1u && edge[side][t] <= TERRAIN_SEA) {
                int x = side == 0 ? 0 : side == 1 ? CHUNK_SIZE - 1 : t;
                int z = side == 2 ? 0 : side == 3 ? CHUNK_SIZE - 1 : t;

                k->cap[z][x] = 0;
            }
}

/* Carve local cell (x, y, z), if the ground there may be carved. */
static void carve(Carve *k, int x, int y, int z)
{
    uint8_t *cell = &k->c->blocks[y][z][x];
    int above = y + 1 < WORLD_HEIGHT ? k->c->blocks[y + 1][z][x] : BLOCK_AIR;

    if (y < 1 || y > k->cap[z][x] || !ground(&k->col[z][x], y, *cell))
        return;
    if (above != BLOCK_AIR && above != BLOCK_LAVA && !block_is_plant(above) && !ground(&k->col[z][x], y + 1, above))
        return; /* a log, a building, a path, water: nothing is left hanging over a cave */
    if (block_is_plant(above))
        k->c->blocks[y + 1][z][x] = BLOCK_AIR;
    *cell = y <= CAVE_LAVA_Y ? BLOCK_LAVA : BLOCK_AIR;
}

/* The caverns' bar at height y: CHEESE, higher near the top and bottom of
 * their range, out of reach outside it. */
static int cheese_bar(int y)
{
    int lo = y - CAVE_CHEESE_LO, hi = CAVE_CHEESE_HI - y;

    if (lo < 0 || hi < 0)
        return INT_MAX;
    return CHEESE + (lo < TAPER_BAND ? (TAPER_BAND - lo) * TAPER : 0) +
           (hi < TAPER_BAND ? (TAPER_BAND - hi) * TAPER : 0);
}

/* The least and most of noise f at box (i, j, n)'s eight corners. */
static void span(const Carve *k, int f, int i, int j, int n, int *lo, int *hi)
{
    int a, b, d;

    *lo = INT_MAX;
    *hi = INT_MIN;
    for (a = 0; a < 2; a++)
        for (b = 0; b < 2; b++)
            for (d = 0; d < 2; d++) {
                int v = k->s[f][i + a][j + b][n + d];

                *lo = v < *lo ? v : *lo;
                *hi = v > *hi ? v : *hi;
            }
}

/* Does a straight run between v0 and v1 come between -lim and lim? */
static bool within(int v0, int v1, int lim)
{
    return (v0 < v1 ? v0 : v1) < lim && (v0 > v1 ? v0 : v1) > -lim;
}

/* Might a layer of the box (its four corners, x SY) hold a hole? A
 * straight blend never goes past its corners, so where it cannot, the
 * cells are not walked. tunnel / bar as walk_box()'s. */
static bool may_hole(const int layer[FIELDS][2][2], bool tunnel, int bar)
{
    int lo[FIELDS], hi[FIELDS], f, e;

    for (f = 0; f < FIELDS; f++) {
        const int *c = &layer[f][0][0];

        lo[f] = hi[f] = c[0];
        for (e = 1; e < 4; e++) {
            lo[f] = c[e] < lo[f] ? c[e] : lo[f];
            hi[f] = c[e] > hi[f] ? c[e] : hi[f];
        }
        lo[f] *= SX * SX; /* to the cells' blend */
        hi[f] *= SX * SX;
    }
    if (tunnel && within(lo[0], hi[0], TUNNEL * BLEND) && within(lo[1], hi[1], TUNNEL * BLEND))
        return true;
    return bar != INT_MAX && hi[2] > bar * BLEND;
}

/* Walk box (i, j, n) cell by cell up to height top (no higher may carve),
 * carving where a noise says so. */
static void walk_box(Carve *k, int i, int j, int n, int top, bool tunnel, bool cheese)
{
    int dy, dz, dx, f;

    for (dy = 0; dy < SY && j * SY + dy <= top; dy++) {
        int y = j * SY + dy, layer[FIELDS][2][2], bar = cheese ? cheese_bar(y) : INT_MAX;

        for (f = 0; f < FIELDS; f++) { /* the four upright edges at this height, x SY */
            int a, d;

            for (a = 0; a < 2; a++)
                for (d = 0; d < 2; d++)
                    layer[f][a][d] = k->s[f][i + a][j][n + d] * (SY - dy) + k->s[f][i + a][j + 1][n + d] * dy;
        }
        if (!may_hole(layer, tunnel, bar))
            continue;
        for (dz = 0; dz < SX; dz++) {
            int z = n * SX + dz, row[FIELDS][2];
            bool may = false;

            if (y > k->row_cap[z][i])
                continue;
            for (f = 0; f < FIELDS; f++) { /* x SY * SX */
                row[f][0] = layer[f][0][0] * (SX - dz) + layer[f][0][1] * dz;
                row[f][1] = layer[f][1][0] * (SX - dz) + layer[f][1][1] * dz;
            }
            /* the row's first and last cells, x BLEND: may a hole lie between them? */
            if (tunnel)
                may = within(row[0][0] * SX, row[0][0] + row[0][1] * (SX - 1), TUNNEL * BLEND) &&
                      within(row[1][0] * SX, row[1][0] + row[1][1] * (SX - 1), TUNNEL * BLEND);
            if (!may && bar != INT_MAX)
                may = row[2][0] * SX > bar * BLEND || row[2][0] + row[2][1] * (SX - 1) > bar * BLEND;
            if (!may)
                continue;
            for (dx = 0; dx < SX; dx++) { /* x BLEND */
                int a = row[0][0] * (SX - dx) + row[0][1] * dx;
                int b = row[1][0] * (SX - dx) + row[1][1] * dx;
                bool hole = tunnel && a < TUNNEL * BLEND && a > -TUNNEL * BLEND &&
                            b < TUNNEL * BLEND && b > -TUNNEL * BLEND;

                if (!hole && bar != INT_MAX)
                    hole = (row[2][0] * (SX - dx) + row[2][1] * dx) / BLEND > bar;
                if (hole)
                    carve(k, i * SX + dx, y, z);
            }
        }
    }
}

/* caves_apply(), the heights past the chunk's sides from grid when it is
 * not NULL. */
static void apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE],
                  TerrainGrid *grid)
{
    Carve k;
    int x, z, i, j, n, sx = 0, sz = 0, top = 0, box_top[NXS - 1][NXS - 1] = { { 0 } };
    bool spawn = structure_spawn(seed, &sx, &sz);

    k.c = c;
    k.seed = seed;
    k.cx = cx;
    k.cz = cz;
    k.col = col;
    k.grid = grid;
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z;
            bool clear = spawn && wx - sx <= CAVE_SPAWN_CLEAR && sx - wx <= CAVE_SPAWN_CLEAR &&
                         wz - sz <= CAVE_SPAWN_CLEAR && sz - wz <= CAVE_SPAWN_CLEAR;

            k.cap[z][x] = clear || wet_by(&k, x, z) ? 0 : col[z][x].height; /* no cave under water or beside it */
        }
    dry_edges(&k);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (i = 0; i < NXS - 1; i++) {
            int *r = &k.row_cap[z][i], *b = &box_top[i][z / SX];

            for (*r = 0, x = i * SX; x < i * SX + SX; x++)
                *r = k.cap[z][x] > *r ? k.cap[z][x] : *r;
            *b = *r > *b ? *r : *b;
            top = *r > top ? *r : top;
        }
    if (top < 1)
        return;
    sample(&k, top / SY + 1 < NYS - 1 ? top / SY + 1 : NYS - 1);
    for (i = 0; i < NXS - 1; i++)
        for (n = 0; n < NXS - 1; n++)
            for (j = 0; j * SY <= box_top[i][n] && j < NYS - 1; j++) {
                int alo, ahi, blo, bhi, clo, chi, y0 = j * SY, y1 = y0 + SY - 1;
                bool tunnel, cheese;

                span(&k, 0, i, j, n, &alo, &ahi);
                span(&k, 1, i, j, n, &blo, &bhi);
                tunnel = alo < TUNNEL && ahi > -TUNNEL && blo < TUNNEL && bhi > -TUNNEL;
                cheese = y1 >= CAVE_CHEESE_LO && y0 <= CAVE_CHEESE_HI;
                if (cheese) {
                    span(&k, 2, i, j, n, &clo, &chi);
                    cheese = chi > CHEESE;
                }
                if (tunnel || cheese)
                    walk_box(&k, i, j, n, box_top[i][n], tunnel, cheese);
            }
}

void caves_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    apply(c, seed, cx, cz, col, NULL);
    caves_webs(c, seed, cx, cz, col); /* itm- */
}

void caves_apply_grid(Chunk *c, TerrainGrid *g, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    apply(c, g->seed, g->cx, g->cz, col, g);
    caves_webs(c, g->seed, g->cx, g->cz, col); /* itm- */
}
