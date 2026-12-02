#include <math.h>
#include <stdint.h>
#include <string.h>

#include "block.h"
#include "light_sky.h"

/* Sky light for a chunk's mesh (light_sky.h; overnight 11-30: lighting).
 *
 * light_sky_build() works on the cells within LIGHT_SKY_REACH of the ring a
 * mesh samples (local x and z from -1 to CHUNK_SIZE): x and z from -SB to
 * CHUNK_SIZE - 1 + SB, rows ylo - LIGHT_SKY_REACH to yhi + LIGHT_SKY_REACH.
 * Light that spills sideways loses LIGHT_SKY_STEP a step and starts at most
 * LIGHT_SKY, so it reaches a sampled cell only from a cell under the open
 * sky at most LIGHT_SKY_REACH steps away, along a path whose every cell is
 * that near the sampled one: all inside this box. A cell near the box's
 * edge may come out darker than it really is (its light came from outside),
 * but no sampled cell does.
 *
 * Two passes. First every column of the square, top down: how much open
 * sky it has left (LIGHT_SKY, less a level a leaf, 0 once an opaque block
 * covers it), which is each see-through cell's own level. Then the cells
 * left darker than LIGHT_SKY - LIGHT_SKY_STEP take their brightest
 * see-through neighbour's level less LIGHT_SKY_STEP, and every cell that
 * rises passes the same on to its neighbours (a breadth-first spread). */
#define SB (LIGHT_SKY_REACH + 1)
#define SG (CHUNK_SIZE + 2 * SB)

_Static_assert(SB <= CHUNK_SIZE, "the sky square must fit in the 3 x 3 chunks");
_Static_assert(SG == 32, "queue cells pack x and z in 5 bits each");

/* Each cell: its level (low 4 bits), and PASS when light goes through it. */
#define PASS 0x80
#define LEVEL 0x0f

/* What each block is to sky light: lets it through, a leaf (stops sideways
 * light, dims the column by LIGHT_SKY_LEAF) or opaque. */
enum { KIND_PASS, KIND_LEAF, KIND_OPAQUE };

/* The spread's queue, a ring of packed cells (y << 10 | gz << 5 | gx). The
 * dark cells go in first; a world with more than this many waiting at once
 * (a huge cave in the band) sets s_full and settle() finishes the job. */
#define QUEUE (1u << 15)

static uint8_t s_sky[WORLD_HEIGHT][SG][SG];
static uint32_t s_queue[QUEUE];
static uint8_t s_col[SG][SG];          /* the column pass's open sky left */
static int s_y0, s_y1 = -1;            /* rows of s_sky the last build filled */
static int s_ylo, s_yhi = -1;          /* rows it was asked for */
static bool s_shaded;                  /* last build found a cell under LIGHT_SKY */
static bool s_full;
static const Chunk *s_at[3][3];        /* [dz + 1][dx + 1]: the chunk one over */
static uint8_t s_kind[256];
static uint8_t s_air_row[CHUNK_SIZE]; /* a row of a chunk not there: air */
static int s_top[3][3];                /* top_of() each of s_at */
static bool s_tables;

static const signed char k_nb_at[3][3] = {
    { NB_NEG_X_NEG_Z, NB_NEG_Z, NB_POS_X_NEG_Z },
    { NB_NEG_X, -1, NB_POS_X },
    { NB_NEG_X_POS_Z, NB_POS_Z, NB_POS_X_POS_Z },
};

static const signed char k_step[6][3] = {
    { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 },
};

static void make_tables(void)
{
    int b;

    for (b = 0; b < 256; b++)
        s_kind[b] = (uint8_t)(b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES ? KIND_LEAF
                              : block_opaque(b) ? KIND_OPAQUE : KIND_PASS);
    memset(s_air_row, BLOCK_AIR, sizeof s_air_row);
    s_tables = true;
}

/* One above the highest layer of o with any block in it (0 if none). */
static int top_of(const Chunk *o)
{
    static const uint8_t k_air[CHUNK_SIZE][CHUNK_SIZE];
    int y;

    for (y = WORLD_HEIGHT; y > 0; y--)
        if (memcmp(o->blocks[y - 1], k_air, sizeof k_air) != 0)
            break;
    return y;
}

static void push(unsigned *tail, unsigned head, int gx, int y, int gz)
{
    if (*tail - head < QUEUE)
        s_queue[(*tail)++ & (QUEUE - 1)] = (uint32_t)y << 10 | (uint32_t)gz << 5 | (uint32_t)gx;
    else
        s_full = true;
}

/* The kinds of row y of grid row gz, a chunk at a time (no chunk: air). */
static void row_kinds(int y, int gz, uint8_t kind[SG])
{
    int dz = gz < SB ? 0 : gz >= SB + CHUNK_SIZE ? 2 : 1;
    int lz = gz - SB - (dz - 1) * CHUNK_SIZE, gx;
    const uint8_t *src[3];

    for (gx = 0; gx < 3; gx++)
        src[gx] = s_at[dz][gx] ? s_at[dz][gx]->blocks[y][lz] : s_air_row;
    for (gx = 0; gx < SB; gx++)
        kind[gx] = s_kind[src[0][gx + CHUNK_SIZE - SB]];
    for (; gx < SB + CHUNK_SIZE; gx++)
        kind[gx] = s_kind[src[1][gx - SB]];
    for (; gx < SG; gx++)
        kind[gx] = s_kind[src[2][gx - SB - CHUNK_SIZE]];
}

/* The quick look first: is any see-through cell a mesh reads (local x and
 * z -1 to CHUNK_SIZE, rows s_ylo to s_yhi) under a block of its column?
 * If not, every one has the open sky and the build is not needed. A column
 * at a time, down from the top of its chunk (s_top) to s_ylo. */
static bool any_covered(void)
{
    int gz, gx, y;

    for (gz = SB - 1; gz <= SB + CHUNK_SIZE; gz++) {
        int dz = gz < SB ? 0 : gz >= SB + CHUNK_SIZE ? 2 : 1;
        int lz = gz - SB - (dz - 1) * CHUNK_SIZE;

        for (gx = SB - 1; gx <= SB + CHUNK_SIZE; gx++) {
            int dx = gx < SB ? 0 : gx >= SB + CHUNK_SIZE ? 2 : 1;
            int lx = gx - SB - (dx - 1) * CHUNK_SIZE;
            const Chunk *o = s_at[dz][dx];

            if (o == NULL) /* no chunk: air, open */
                continue;
            for (y = s_top[dz][dx] - 1; y >= s_ylo && s_kind[o->blocks[y][lz][lx]] == KIND_PASS; y--)
                ;
            for (y = y - 1 < s_yhi ? y - 1 : s_yhi; y >= s_ylo; y--) /* under its first block */
                if (s_kind[o->blocks[y][lz][lx]] == KIND_PASS)
                    return true;
        }
    }
    return false;
}

/* Row y of grid row gz: the cells of the three chunks it crosses, through
 * s_col (the column state, updated) into out (when out is not NULL).
 * Returns how many columns are still open after it, and adds the dark
 * see-through cells to the queue when out is not NULL. */
static int column_row(int y, int gz, uint8_t *out, unsigned *tail)
{
    int gx, open = 0;
    uint8_t *col = s_col[gz], kind[SG];

    row_kinds(y, gz, kind);
    for (gx = 0; gx < SG; gx++) {
        int k = kind[gx], l = col[gx];

        if (k == KIND_PASS) {
            if (out) {
                out[gx] = (uint8_t)(PASS | l);
                if (l < LIGHT_SKY - LIGHT_SKY_STEP)
                    push(tail, 0, gx, y, gz);
            }
        } else {
            if (out)
                out[gx] = 0;
            col[gx] = (uint8_t)(k == KIND_OPAQUE || l < LIGHT_SKY_LEAF ? 0 : l - LIGHT_SKY_LEAF);
        }
        open += col[gx] > 0;
    }
    return open;
}

/* After a build whose queue filled up: sweep the rows, raising each
 * see-through cell to its brightest see-through neighbour's level less
 * LIGHT_SKY_STEP, until nothing rises. */
static void settle(void)
{
    bool rose = true;
    int gx, gz, y, f;

    while (rose) {
        rose = false;
        for (y = s_y0; y <= s_y1; y++)
            for (gz = 0; gz < SG; gz++)
                for (gx = 0; gx < SG; gx++) {
                    int me = s_sky[y][gz][gx], best = me & LEVEL;

                    if (!(me & PASS))
                        continue;
                    for (f = 0; f < 6; f++) {
                        int nx = gx + k_step[f][0], ny = y + k_step[f][1], nz = gz + k_step[f][2];

                        if (nx >= 0 && nx < SG && nz >= 0 && nz < SG && ny >= s_y0 && ny <= s_y1 &&
                            (s_sky[ny][nz][nx] & PASS) &&
                            (s_sky[ny][nz][nx] & LEVEL) - LIGHT_SKY_STEP > best)
                            best = (s_sky[ny][nz][nx] & LEVEL) - LIGHT_SKY_STEP;
                    }
                    if (best > (me & LEVEL)) {
                        s_sky[y][gz][gx] = (uint8_t)(PASS | best);
                        rose = true;
                    }
                }
    }
}

/* The spread: the first `dark` cells in the queue first take their
 * brightest neighbour's level less a step; every cell taken off then gives
 * its own level less a step to each darker see-through neighbour. */
static void spread(unsigned dark, unsigned tail)
{
    unsigned head = 0;

    while (head != tail) {
        uint32_t q = s_queue[head & (QUEUE - 1)];
        int gx = (int)(q & 31), gz = (int)(q >> 5 & 31), y = (int)(q >> 10), f, l;
        uint8_t *me = &s_sky[y][gz][gx];

        if (head++ < dark) {
            int best = *me & LEVEL;

            for (f = 0; f < 6; f++) {
                int nx = gx + k_step[f][0], ny = y + k_step[f][1], nz = gz + k_step[f][2];
                int n;

                if (nx < 0 || nx >= SG || nz < 0 || nz >= SG || ny < s_y0 || ny > s_y1)
                    continue;
                n = s_sky[ny][nz][nx];
                if ((n & PASS) && (n & LEVEL) - LIGHT_SKY_STEP > best)
                    best = (n & LEVEL) - LIGHT_SKY_STEP;
            }
            *me = (uint8_t)(PASS | best);
        }
        l = (*me & LEVEL) - LIGHT_SKY_STEP;
        if (l <= 0)
            continue;
        for (f = 0; f < 6; f++) {
            int nx = gx + k_step[f][0], ny = y + k_step[f][1], nz = gz + k_step[f][2];
            uint8_t *n;

            if (nx < 0 || nx >= SG || nz < 0 || nz >= SG || ny < s_y0 || ny > s_y1)
                continue;
            n = &s_sky[ny][nz][nx];
            if ((*n & PASS) && (*n & LEVEL) < l) {
                *n = (uint8_t)(PASS | l);
                push(&tail, head, nx, ny, nz);
            }
        }
    }
}

static bool build(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi)
{
    unsigned tail = 0;
    int i, j, y, top = 0, lit_low;

    s_shaded = false;
    s_full = false;
    s_y1 = -1;
    s_ylo = ylo < 0 ? 0 : ylo;
    s_yhi = yhi > WORLD_HEIGHT - 1 ? WORLD_HEIGHT - 1 : yhi;
    if (c == NULL || s_ylo > s_yhi)
        return false;
    if (!s_tables)
        make_tables();
    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++) {
            s_at[j][i] = (i == 1 && j == 1) ? c : nb ? nb[k_nb_at[j][i]] : NULL;
            s_top[j][i] = s_at[j][i] != NULL ? top_of(s_at[j][i]) : 0;
            if (s_top[j][i] > top)
                top = s_top[j][i];
        }
    s_y0 = s_ylo - LIGHT_SKY_REACH < 0 ? 0 : s_ylo - LIGHT_SKY_REACH;
    s_y1 = s_yhi + LIGHT_SKY_REACH > WORLD_HEIGHT - 1 ? WORLD_HEIGHT - 1 : s_yhi + LIGHT_SKY_REACH;
    if (top <= s_y0 || !any_covered()) /* nothing over any cell of the box */
        return false;
    s_shaded = true;
    memset(s_col, LIGHT_SKY, sizeof s_col);
    /* Over the highest block: open sky. */
    for (y = s_y1; y >= top; y--)
        memset(s_sky[y], PASS | LIGHT_SKY, sizeof s_sky[y]);
    /* Down from it. Once no column is open, light gets only LIGHT_SKY_REACH
     * rows further down (from the lowest row that had one): under that
     * every cell is dark and the spread never reaches it. */
    lit_low = -1;
    for (y = top - 1; y >= s_y0; y--) {
        int open = 0, gz;

        if (lit_low >= 0 && y < lit_low - LIGHT_SKY_REACH) {
            memset(s_sky[s_y0], 0, (size_t)(y - s_y0 + 1) * sizeof s_sky[0]);
            break;
        }
        for (gz = 0; gz < SG; gz++)
            open += column_row(y, gz, y <= s_y1 ? s_sky[y][gz] : NULL, &tail);
        if (open == 0 && lit_low < 0)
            lit_low = y + 1;
    }
    spread(tail, tail);
    if (s_full)
        settle();
    return true;
}

/* fxp- (12-01): the last build's chunks, rows and answer, kept for
 * light_sky_reuse() until light_sky_forget() or a build that works nothing out. */
static bool s_kept, s_kept_shaded;
static bool s_open; /* und-: light_sky_open() */

void light_sky_open(bool open)
{
    s_open = open;
    s_kept = false;
}

bool light_sky_build(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi)
{
    if (s_open) { /* und-: the underworld's haze, LIGHT_SKY everywhere */
        s_shaded = false;
        s_kept = false;
        return false;
    }
    s_kept_shaded = build(c, nb, ylo, yhi);
    s_kept = c != NULL && s_ylo <= s_yhi; /* build() set s_at and the rows */
    return s_kept_shaded;
}

bool light_sky_reuse(const Chunk *c, const Chunk *const nb[NB_COUNT], int ylo, int yhi, bool *shaded)
{
    int i, j;

    ylo = ylo < 0 ? 0 : ylo;
    yhi = yhi > WORLD_HEIGHT - 1 ? WORLD_HEIGHT - 1 : yhi;
    if (!s_kept || ylo < s_ylo || yhi > s_yhi)
        return false;
    for (j = 0; j < 3; j++)
        for (i = 0; i < 3; i++)
            if (s_at[j][i] != ((i == 1 && j == 1) ? c : nb ? nb[k_nb_at[j][i]] : NULL))
                return false;
    *shaded = s_kept_shaded;
    return true;
}

void light_sky_forget(void)
{
    s_kept = false;
}

int light_sky_level(int x, int y, int z)
{
    if (!s_shaded || y < s_ylo || y > s_yhi || y < s_y0 || y > s_y1 || x < -1 || x > CHUNK_SIZE ||
        z < -1 || z > CHUNK_SIZE)
        return LIGHT_SKY;
    return s_sky[y][z + SB][x + SB] & LEVEL;
}

float light_sky_brightness(int level)
{
    float f;

    if (level <= 0)
        return 0.0f;
    if (level >= LIGHT_SKY)
        return 1.0f;
    f = (float)level / (float)LIGHT_SKY;
    return f * sqrtf(f);
}
