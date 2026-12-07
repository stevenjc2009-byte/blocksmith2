#include "under.h"

#include <string.h>

#include "block.h"
#include "chunk_state.h"
#include "loot.h"

/* und- group: the underworld's ground (under.h). Caverns are where a 3D
 * value noise (two sizes, smoothed between lattice points) plus a bias by
 * height is above 0: the bias closes the rock towards the floor and the
 * ceiling and opens it wide just over the lava sea. */

#define BIG_XZ 16 /* the big noise's lattice step across, and up */
#define BIG_Y 16
#define FINE_XZ 8
#define FINE_Y 8
#define ONE 32768

/* A lattice value, -ONE .. ONE - 1, from the seed, the octave and the cell. */
static int lattice(uint32_t seed, uint32_t f, int x, int y, int z)
{
    uint32_t h = seed * 0x9E3779B1u ^ f * 0x85EBCA77u ^ (uint32_t)x * 0xC2B2AE3Du ^
                 (uint32_t)y * 0x27D4EB2Fu ^ (uint32_t)z * 0x165667B1u;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return (int)(h >> 16) - ONE;
}

/* Floor division: lattice cells for negative blocks too. */
static int fdiv(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* t (0 .. step) smoothed to 0 .. 256. */
static int smooth(int t, int step)
{
    int u = t * 256 / step;

    return u * u * (768 - 2 * u) / 65536;
}

static int mix(int a, int b, int t)
{
    return a + (b - a) * t / 256;
}

/* One octave's lattice for the chunk at block (bx, bz): corners every sxz
 * across and sy up, enough to cover 16 x WORLD_HEIGHT x 16. */
#define GRID_XZ (CHUNK_SIZE / FINE_XZ + 1)
#define GRID_Y (WORLD_HEIGHT / FINE_Y + 1)
typedef struct {
    int v[GRID_Y][GRID_XZ][GRID_XZ];
    int sxz, sy, x0, z0; /* the first corner's lattice cell */
} Octave;

static void octave_fill(Octave *o, uint32_t seed, uint32_t f, int bx, int bz, int sxz, int sy)
{
    int i, j, k, nxz = CHUNK_SIZE / sxz + 1 + 1, ny = WORLD_HEIGHT / sy + 1;

    o->sxz = sxz;
    o->sy = sy;
    o->x0 = fdiv(bx, sxz);
    o->z0 = fdiv(bz, sxz);
    if (nxz > GRID_XZ)
        nxz = GRID_XZ;
    for (j = 0; j < ny && j < GRID_Y; j++)
        for (k = 0; k < nxz; k++)
            for (i = 0; i < nxz; i++)
                o->v[j][k][i] = lattice(seed, f, o->x0 + i, j, o->z0 + k);
}

/* The octave at height y, across: its corners mixed up and down to y (a
 * slice), then each column's place between them (ix, tx), worked out once
 * a chunk, so a block costs one mix an octave (slice_row() a row), not
 * seven and divisions.
 * A chunk starts on a corner (sxz divides CHUNK_SIZE). */
typedef struct {
    int at[GRID_XZ][GRID_XZ];
    int ix[CHUNK_SIZE], tx[CHUNK_SIZE];
} Slice;

static void slice_cols(Slice *sl, const Octave *o)
{
    int x;

    for (x = 0; x < CHUNK_SIZE; x++) {
        sl->ix[x] = x / o->sxz;
        sl->tx[x] = smooth(x % o->sxz, o->sxz);
    }
}

static void slice_at(Slice *sl, const Octave *o, int y)
{
    int j = y / o->sy, ty = smooth(y - j * o->sy, o->sy), i, k, n = GRID_XZ; /* octave_fill() fills them all */

    for (k = 0; k < n; k++)
        for (i = 0; i < n; i++)
            sl->at[k][i] = mix(o->v[j][k][i], o->v[j + 1][k][i], ty);
}

/* The slice's corners mixed across to row z (row[], one a corner along x). */
static void slice_row(const Slice *sl, int z, int row[GRID_XZ])
{
    int k = sl->ix[z], i;

    for (i = 0; i < GRID_XZ; i++)
        row[i] = mix(sl->at[k][i], sl->at[k + 1][i], sl->tx[z]);
}

static int row_get(const Slice *sl, const int row[GRID_XZ], int x)
{
    return mix(row[sl->ix[x]], row[sl->ix[x] + 1], sl->tx[x]);
}

/* The bias at height y: shut at the floor and the ceiling, wide open over
 * the lava sea, a little open in the middle. */
static int bias(int y)
{
    if (y <= UNDER_FLOOR_TOP || y >= UNDER_CEIL_BOTTOM)
        return -4 * ONE;
    if (y <= UNDER_LAVA_Y + 3)
        return ONE / 2;
    if (y < UNDER_LAVA_Y + 12)
        return ONE / 2 - (y - UNDER_LAVA_Y - 3) * (ONE / 2 + ONE / 16) / 9;
    if (y > UNDER_CEIL_BOTTOM - 14)
        return -ONE / 16 - (y - (UNDER_CEIL_BOTTOM - 14)) * (ONE / 10);
    return -ONE / 16;
}

static uint32_t cell_hash(uint32_t seed, int x, int y, int z)
{
    return (uint32_t)lattice(seed, 7u, x, y, z) + (uint32_t)ONE;
}

static bool rock(int b)
{
    return b == BLOCK_CINDERROCK || b == BLOCK_ASHSAND;
}

/* WORLD-4: one chunk in UNDER_VAULT_ONE_IN, a treasure chest (loot.h) on
 * an obsidian stone in a small lava lake, on the first cavern floor over
 * the sea at a column the seed picks. Lava only where it is held in: rock
 * under it and no air beside it, so none of it ever runs. Inside the
 * chunk alone, so the order chunks are made in changes nothing. */
static void vault(Chunk *c, uint32_t s, int cx, int cz)
{
    uint32_t h = cell_hash(s, cx, 1000, cz);
    int x = 3 + (int)((h >> 4) % 10u), z = 3 + (int)((h >> 8) % 10u), y, dx, dz;
    bool lake[5][5] = { { false } };

    if (h % UNDER_VAULT_ONE_IN != 0u)
        return;
    for (y = UNDER_LAVA_Y + 2; y < UNDER_CEIL_BOTTOM - 4; y++)
        if (c->blocks[y][z][x] == BLOCK_AIR && c->blocks[y + 1][z][x] == BLOCK_AIR &&
            rock(c->blocks[y - 1][z][x]) && rock(c->blocks[y - 2][z][x]))
            break;
    if (y >= UNDER_CEIL_BOTTOM - 4)
        return;
    for (dz = -2; dz <= 2; dz++)
        for (dx = -2; dx <= 2; dx++) {
            int i = x + dx, k = z + dz;

            lake[dz + 2][dx + 2] = (dx != 0 || dz != 0) && rock(c->blocks[y - 1][k][i]) &&
                                   rock(c->blocks[y - 2][k][i]) && c->blocks[y - 1][k][i + 1] != BLOCK_AIR &&
                                   c->blocks[y - 1][k][i - 1] != BLOCK_AIR && c->blocks[y - 1][k + 1][i] != BLOCK_AIR &&
                                   c->blocks[y - 1][k - 1][i] != BLOCK_AIR;
        }
    for (dz = -2; dz <= 2; dz++)
        for (dx = -2; dx <= 2; dx++)
            if (lake[dz + 2][dx + 2])
                c->blocks[y - 1][z + dz][x + dx] = BLOCK_LAVA;
    c->blocks[y - 1][z][x] = BLOCK_OBSIDIAN;
    loot_put(c, x, y, z, BLOCK_CHEST + (int)((h >> 12) % 4u), LOOT_UNDER);
}

void under_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz)
{
    int bx = cx * CHUNK_SIZE, bz = cz * CHUNK_SIZE, x, y, z;
    uint32_t s = seed ^ 0x51A7E2D9u; /* its own noise, not the overworld's */
    Octave big, fine; /* on the stack (about 1.3 KB with the slices), as worldgen.c's grid: chunks load on more than one thread */
    Slice sb, sf;

    octave_fill(&big, s, 1u, bx, bz, BIG_XZ, BIG_Y);
    octave_fill(&fine, s, 2u, bx, bz, FINE_XZ, FINE_Y);
    slice_cols(&sb, &big);
    slice_cols(&sf, &fine);
    for (y = 0; y < WORLD_HEIGHT; y++) {
        int b = bias(y);

        if (b <= -ONE) { /* the floor and the ceiling: rock, whatever the noise */
            memset(c->blocks[y], BLOCK_CINDERROCK, sizeof c->blocks[y]);
            continue;
        }
        slice_at(&sb, &big, y);
        slice_at(&sf, &fine, y);
        for (z = 0; z < CHUNK_SIZE; z++) {
            int rb[GRID_XZ], rf[GRID_XZ];

            slice_row(&sb, z, rb);
            slice_row(&sf, z, rf);
            for (x = 0; x < CHUNK_SIZE; x++)
                c->blocks[y][z][x] = (uint8_t)(row_get(&sb, rb, x) + row_get(&sf, rf, x) / 2 + b <= 0 ? BLOCK_CINDERROCK
                                               : y <= UNDER_LAVA_Y                                    ? BLOCK_LAVA
                                                                                                      : BLOCK_AIR);
        }
    }
    /* Ash on cavern floors over the sea, emberglow in cavern roofs. */
    for (y = UNDER_LAVA_Y + 1; y < UNDER_CEIL_BOTTOM; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                uint8_t *below = &c->blocks[y - 1][z][x], *above = &c->blocks[y + 1][z][x];
                bool ash, ember;
                uint32_t h;

                if (c->blocks[y][z][x] != BLOCK_AIR)
                    continue;
                ash = *below == BLOCK_CINDERROCK;
                ember = *above == BLOCK_CINDERROCK && y > 40;
                if (!ash && !ember)
                    continue;
                h = cell_hash(s, bx + x, y, bz + z);
                if (ash && h % 3u != 0u)
                    *below = BLOCK_ASHSAND;
                if (ember && h % 29u == 1u)
                    *above = BLOCK_EMBERGLOW;
            }
    chunk_state_clear(c); /* none from whatever c held before */
    vault(c, s, cx, cz);
}
