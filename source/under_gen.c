#include "under.h"

#include <string.h>

#include "block.h"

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

/* The octave's value at block (x, y, z) of the chunk at (bx, bz). */
static int octave_at(const Octave *o, int bx, int bz, int x, int y, int z)
{
    int gx = bx + x - o->x0 * o->sxz, gz = bz + z - o->z0 * o->sxz;
    int i = gx / o->sxz, k = gz / o->sxz, j = y / o->sy;
    int tx = smooth(gx - i * o->sxz, o->sxz), tz = smooth(gz - k * o->sxz, o->sxz);
    int ty = smooth(y - j * o->sy, o->sy);
    int a = mix(o->v[j][k][i], o->v[j][k][i + 1], tx), b = mix(o->v[j][k + 1][i], o->v[j][k + 1][i + 1], tx);
    int c = mix(o->v[j + 1][k][i], o->v[j + 1][k][i + 1], tx);
    int d = mix(o->v[j + 1][k + 1][i], o->v[j + 1][k + 1][i + 1], tx);

    return mix(mix(a, b, tz), mix(c, d, tz), ty);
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

void under_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz)
{
    int bx = cx * CHUNK_SIZE, bz = cz * CHUNK_SIZE, x, y, z;
    uint32_t s = seed ^ 0x51A7E2D9u; /* its own noise, not the overworld's */
    Octave big, fine; /* on the stack (about 1.2 KB), as worldgen.c's grid: chunks load on more than one thread */

    chunk_clear(c);
    octave_fill(&big, s, 1u, bx, bz, BIG_XZ, BIG_Y);
    octave_fill(&fine, s, 2u, bx, bz, FINE_XZ, FINE_Y);
    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                int b = bias(y), open = b > -ONE &&
                                        octave_at(&big, bx, bz, x, y, z) +
                                                octave_at(&fine, bx, bz, x, y, z) / 2 + b >
                                            0;

                c->blocks[y][z][x] = (uint8_t)(!open ? BLOCK_CINDERROCK
                                               : y <= UNDER_LAVA_Y ? BLOCK_LAVA
                                                                   : BLOCK_AIR);
            }
    /* Ash on cavern floors over the sea, emberglow in cavern roofs. */
    for (y = UNDER_LAVA_Y + 1; y < UNDER_CEIL_BOTTOM; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                uint8_t *here = &c->blocks[y][z][x];
                uint32_t h;

                if (*here != BLOCK_AIR)
                    continue;
                h = cell_hash(s, bx + x, y, bz + z);
                if (c->blocks[y - 1][z][x] == BLOCK_CINDERROCK && h % 3u != 0u)
                    c->blocks[y - 1][z][x] = BLOCK_ASHSAND;
                if (y + 1 < WORLD_HEIGHT && c->blocks[y + 1][z][x] == BLOCK_CINDERROCK && y > 40 && h % 29u == 1u)
                    c->blocks[y + 1][z][x] = BLOCK_EMBERGLOW;
            }
}
