#include <stdio.h>
#include <string.h>

#include "block.h"
#include "chunk.h"
#include "light.h"
#include "light_sky.h"
#include "test.h"

/* Sky light (light_sky.h; overnight 11-30: lighting) against a slow
 * reference written from the rule in light_sky.h, not from light_sky.c:
 * every cell of a chunk and its eight neighbours (all WORLD_HEIGHT layers)
 * first given its column's open sky, then relaxed until nothing changes,
 * each see-through cell taking at least its brightest see-through
 * neighbour's level less LIGHT_SKY_STEP. light_sky.c instead spreads
 * breadth-first inside a smaller box, so the two only agree if that box
 * really holds everything that matters. */

#define AREA (3 * CHUNK_SIZE) /* local x and z from -CHUNK_SIZE to 2 * CHUNK_SIZE - 1 */

static uint8_t s_ref[WORLD_HEIGHT][AREA][AREA];
static uint8_t s_pass[WORLD_HEIGHT][AREA][AREA];
static Chunk s_c, s_nb[NB_COUNT];
static unsigned s_rng;

static const int k_order[NB_COUNT][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
                                          { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };

static int rnd(int n)
{
    s_rng = s_rng * 1103515245u + 12345u;
    return (int)((s_rng >> 16) % (unsigned)n);
}

static const Chunk *ref_chunk(const Chunk *c, const Chunk *const nb[NB_COUNT], int dx, int dz)
{
    int i;

    if (dx == 0 && dz == 0)
        return c;
    for (i = 0; i < NB_COUNT; i++)
        if (k_order[i][0] == dx && k_order[i][1] == dz)
            return nb ? nb[i] : NULL;
    return NULL;
}

static int is_leaf(int b)
{
    return b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES;
}

void test_ref_sky(const Chunk *c, const Chunk *const nb[NB_COUNT])
{
    static const int k_step[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 },
                                      { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    int x, y, z, f, changed = 1;

    for (z = 0; z < AREA; z++)
        for (x = 0; x < AREA; x++) {
            const Chunk *o = ref_chunk(c, nb, x / CHUNK_SIZE - 1, z / CHUNK_SIZE - 1);
            int l = LIGHT_SKY;

            for (y = WORLD_HEIGHT - 1; y >= 0; y--) {
                int b = o ? chunk_get(o, x % CHUNK_SIZE, y, z % CHUNK_SIZE) : BLOCK_AIR;

                s_pass[y][z][x] = !block_opaque(b) && !is_leaf(b);
                s_ref[y][z][x] = (uint8_t)(s_pass[y][z][x] ? l : 0);
                if (is_leaf(b)) /* leaves count as opaque to block_opaque() */
                    l = l > LIGHT_SKY_LEAF ? l - LIGHT_SKY_LEAF : 0;
                else if (block_opaque(b))
                    l = 0;
            }
        }
    while (changed) {
        changed = 0;
        for (y = 0; y < WORLD_HEIGHT; y++)
            for (z = 0; z < AREA; z++)
                for (x = 0; x < AREA; x++) {
                    int best = s_ref[y][z][x];

                    if (!s_pass[y][z][x])
                        continue;
                    for (f = 0; f < 6; f++) {
                        int nx = x + k_step[f][0], ny = y + k_step[f][1], nz = z + k_step[f][2];

                        if (nx >= 0 && nx < AREA && nz >= 0 && nz < AREA && ny >= 0 &&
                            ny < WORLD_HEIGHT && s_pass[ny][nz][nx] &&
                            s_ref[ny][nz][nx] - LIGHT_SKY_STEP > best)
                            best = s_ref[ny][nz][nx] - LIGHT_SKY_STEP;
                    }
                    if (best != s_ref[y][z][x]) {
                        s_ref[y][z][x] = (uint8_t)best;
                        changed = 1;
                    }
                }
    }
}

int test_ref_sky_level(int x, int y, int z)
{
    if (y >= WORLD_HEIGHT)
        return LIGHT_SKY;
    if (y < 0 || x < -CHUNK_SIZE || x >= 2 * CHUNK_SIZE || z < -CHUNK_SIZE || z >= 2 * CHUNK_SIZE)
        return 0;
    return s_ref[y][z + CHUNK_SIZE][x + CHUNK_SIZE];
}

/* light_sky_build() of s_c for rows ylo to yhi against the reference, every
 * cell a mesh samples (local x and z -1 to CHUNK_SIZE). Returns how many
 * see-through ones are under LIGHT_SKY; *mid counts those between 0 and it. */
static int compare(const Chunk *const nb[NB_COUNT], int ylo, int yhi, int *mid)
{
    int x, y, z, bad = 0, shaded = 0, built;

    test_ref_sky(&s_c, nb);
    built = light_sky_build(&s_c, nb, ylo, yhi);
    for (y = ylo < 0 ? 0 : ylo; y <= yhi && y < WORLD_HEIGHT; y++)
        for (z = -1; z <= CHUNK_SIZE; z++)
            for (x = -1; x <= CHUNK_SIZE; x++) {
                int want = test_ref_sky_level(x, y, z), got = light_sky_level(x, y, z);

                if (!s_pass[y][z + CHUNK_SIZE][x + CHUNK_SIZE] && !built)
                    continue; /* nothing shaded: every cell reads LIGHT_SKY */
                shaded += want < LIGHT_SKY;
                if (mid)
                    *mid += want > 0 && want < LIGHT_SKY;
                if (got != want && bad++ == 0)
                    printf("sky light (%d, %d, %d): %d, reference %d\n", x, y, z, got, want);
            }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(built || shaded == 0, 1); /* not built: nothing shaded */
    return shaded;
}

static void fill(Chunk *c, int ylo, int yhi, int block)
{
    int x, y, z;

    for (y = ylo; y <= yhi; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                chunk_set(c, x, y, z, block);
}

/* Open ground has nothing to shade; a roof darkens what is under it, the
 * light coming in sideways LIGHT_SKY_STEP a step; leaves only dim it. */
static void test_shapes(void)
{
    const Chunk *nb[NB_COUNT] = { &s_nb[0], &s_nb[1], &s_nb[2], &s_nb[3],
                                  &s_nb[4], &s_nb[5], &s_nb[6], &s_nb[7] };
    int i, k, ok = 1;

    chunk_clear(&s_c);
    fill(&s_c, 0, 63, BLOCK_STONE);
    for (i = 0; i < NB_COUNT; i++) {
        chunk_clear(&s_nb[i]);
        fill(&s_nb[i], 0, 63, BLOCK_STONE);
    }
    CHECK_EQ_INT(compare(nb, 0, WORLD_HEIGHT - 1, NULL), 0);
    CHECK_EQ_INT(light_sky_build(&s_c, nb, 0, WORLD_HEIGHT - 1), 0);
    CHECK_EQ_INT(light_sky_level(8, 64, 8), LIGHT_SKY);

    /* A stone roof over the whole chunk at y 20, nothing round it. */
    chunk_clear(&s_c);
    fill(&s_c, 0, 9, BLOCK_STONE);
    fill(&s_c, 20, 20, BLOCK_STONE);
    CHECK_EQ_INT(compare(NULL, 0, WORLD_HEIGHT - 1, NULL) > 1000, 1);
    CHECK_EQ_INT(light_sky_build(&s_c, NULL, 0, WORLD_HEIGHT - 1), 1);
    for (k = 0; k <= 8; k++) { /* 13, 11, 9 .. 1, then 0 from the edge in */
        int want = LIGHT_SKY - LIGHT_SKY_STEP * (k + 1) > 0 ? LIGHT_SKY - LIGHT_SKY_STEP * (k + 1) : 0;

        ok &= light_sky_level(k, 15, 8) == want && light_sky_level(CHUNK_SIZE - 1 - k, 15, 8) == want;
        ok &= light_sky_level(8, 12, k) == want && light_sky_level(k, 19, 8) == want;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(light_sky_level(8, 15, 8), 0);          /* the middle: dark */
    CHECK_EQ_INT(light_sky_level(-1, 15, 8), LIGHT_SKY); /* outside: open */
    CHECK_EQ_INT(light_sky_level(8, 21, 8), LIGHT_SKY);  /* on the roof */
    CHECK_EQ_INT(light_sky_level(8, 20, 8), 0);          /* the roof itself */

    /* A hole in it: a shaft of full light, spilling out round it. */
    chunk_set(&s_c, 8, 20, 8, BLOCK_AIR);
    compare(NULL, 0, WORLD_HEIGHT - 1, NULL);
    CHECK_EQ_INT(light_sky_level(8, 15, 8), LIGHT_SKY);
    CHECK_EQ_INT(light_sky_level(8, 10, 8), LIGHT_SKY);
    CHECK_EQ_INT(light_sky_level(9, 15, 8), LIGHT_SKY - LIGHT_SKY_STEP);
    CHECK_EQ_INT(light_sky_level(10, 14, 8), LIGHT_SKY - 2 * LIGHT_SKY_STEP);
    CHECK_EQ_INT(light_sky_level(9, 12, 9), LIGHT_SKY - 2 * LIGHT_SKY_STEP);

    /* Glass and water let it all through; leaves take a level each. */
    fill(&s_c, 20, 20, BLOCK_GLASS);
    compare(NULL, 0, WORLD_HEIGHT - 1, NULL);
    CHECK_EQ_INT(light_sky_level(8, 15, 8), LIGHT_SKY);
    fill(&s_c, 20, 20, BLOCK_WATER);
    compare(NULL, 0, WORLD_HEIGHT - 1, NULL);
    CHECK_EQ_INT(light_sky_level(8, 15, 8), LIGHT_SKY);
    fill(&s_c, 20, 20, BLOCK_OAK_LEAVES);
    compare(NULL, 0, WORLD_HEIGHT - 1, NULL);
    CHECK_EQ_INT(light_sky_level(8, 15, 8), LIGHT_SKY - LIGHT_SKY_LEAF);
    CHECK_EQ_INT(light_sky_level(8, 20, 8), 0); /* the leaf's own cell */
    fill(&s_c, 21, 21, BLOCK_SPRUCE_LEAVES);
    compare(NULL, 0, WORLD_HEIGHT - 1, NULL);
    CHECK_EQ_INT(light_sky_level(8, 15, 8), LIGHT_SKY - 2 * LIGHT_SKY_LEAF);

    /* Overnight 11-30: down a shaft, then sideways and down a stair from
     * its foot, the light goes on below the last open row. */
    chunk_clear(&s_c);
    fill(&s_c, 0, 30, BLOCK_STONE);
    for (k = 11; k <= 30; k++)
        chunk_set(&s_c, 8, k, 8, BLOCK_AIR);
    chunk_set(&s_c, 9, 11, 8, BLOCK_AIR);
    for (k = 6; k <= 11; k++)
        chunk_set(&s_c, 10, k, 8, BLOCK_AIR);
    compare(nb, 0, WORLD_HEIGHT - 1, NULL);
    CHECK_EQ_INT(light_sky_level(10, 7, 8), LIGHT_SKY - 6 * LIGHT_SKY_STEP);
}

/* Random caves, roofs, leaves, glass and water, with and without the
 * neighbours, over the whole height and over a narrow band of rows. */
static void test_random(void)
{
    static const int k_blocks[] = { BLOCK_STONE, BLOCK_STONE, BLOCK_DIRT, BLOCK_OAK_LEAVES,
                                    BLOCK_BIRCH_LEAVES, BLOCK_GLASS, BLOCK_WATER, BLOCK_TORCH };
    const Chunk *nb[NB_COUNT] = { &s_nb[0], &s_nb[1], &s_nb[2], &s_nb[3],
                                  &s_nb[4], &s_nb[5], &s_nb[6], &s_nb[7] };
    int seed, i, shaded = 0, mid = 0;

    for (seed = 1; seed <= 6; seed++) {
        Chunk *all[NB_COUNT + 1];
        int ci;

        s_rng = (unsigned)seed * 7919u;
        all[0] = &s_c;
        for (i = 0; i < NB_COUNT; i++)
            all[i + 1] = &s_nb[i];
        for (ci = 0; ci <= NB_COUNT; ci++) {
            int x, y, z, pct = 20 + rnd(50);

            chunk_clear(all[ci]);
            fill(all[ci], 0, 40, BLOCK_STONE);
            for (y = 41; y < 90; y++)
                for (z = 0; z < CHUNK_SIZE; z++)
                    for (x = 0; x < CHUNK_SIZE; x++)
                        if (rnd(100) < pct)
                            chunk_set(all[ci], x, y, z,
                                      k_blocks[rnd((int)(sizeof k_blocks / sizeof k_blocks[0]))]);
        }
        shaded += compare(seed % 2 ? nb : NULL, 0, WORLD_HEIGHT - 1, &mid);
        shaded += compare(seed % 2 ? NULL : nb, 50 + seed, 62 + 2 * seed, &mid);
    }
    CHECK_EQ_INT(shaded > 20000, 1);
    CHECK_EQ_INT(mid > 5000, 1);
    printf("     (sky light: %d shaded cells, %d part lit)\n", shaded, mid);
}

/* A cave under one roof over all nine chunks, lit by a single shaft: more
 * dark cells than the spread's queue holds at once. */
static void test_big_cave(void)
{
    const Chunk *nb[NB_COUNT] = { &s_nb[0], &s_nb[1], &s_nb[2], &s_nb[3],
                                  &s_nb[4], &s_nb[5], &s_nb[6], &s_nb[7] };
    int i, k, ok = 1;

    chunk_clear(&s_c);
    fill(&s_c, 0, 0, BLOCK_STONE);
    fill(&s_c, 110, 110, BLOCK_STONE);
    chunk_set(&s_c, 8, 110, 8, BLOCK_AIR);
    for (i = 0; i < NB_COUNT; i++) {
        chunk_clear(&s_nb[i]);
        fill(&s_nb[i], 0, 0, BLOCK_STONE);
        fill(&s_nb[i], 110, 110, BLOCK_STONE);
    }
    compare(nb, 0, WORLD_HEIGHT - 1, NULL);
    for (k = 0; k <= 8; k++) {
        int want = LIGHT_SKY - LIGHT_SKY_STEP * k > 0 ? LIGHT_SKY - LIGHT_SKY_STEP * k : 0;

        ok &= light_sky_level(8 + k, 30, 8) == want && light_sky_level(8, 60, 8 - k) == want;
    }
    CHECK_EQ_INT(ok, 1);
    CHECK_EQ_INT(light_sky_level(-1, 30, -1), 0);
}

/* light_sky_world() reads the same levels straight from a world. */
static void test_world_cells(void)
{
    static World w;
    const Chunk *nb[NB_COUNT];
    int i, bad = 0, lit = 0, cx;

    test_world_cleared(&w);
    s_rng = 4242;
    for (i = 0; i < 9000; i++)
        world_set(&w, rnd(64) - 32, 40 + rnd(30), rnd(64) - 32,
                  rnd(100) < 85 ? BLOCK_STONE : rnd(2) ? BLOCK_OAK_LEAVES : BLOCK_GLASS);
    for (cx = -1; cx <= 0; cx++) {
        world_neighbours(&w, cx, cx, nb);
        light_sky_build(world_chunk(&w, cx, cx), nb, 0, WORLD_HEIGHT - 1);
        for (i = 0; i < 1500; i++) {
            int x = rnd(CHUNK_SIZE), y = 30 + rnd(45), z = rnd(CHUNK_SIZE), b;
            int got = light_sky_world(&w, cx * CHUNK_SIZE + x, y, cx * CHUNK_SIZE + z), want;

            b = world_get(&w, cx * CHUNK_SIZE + x, y, cx * CHUNK_SIZE + z);
            if (!block_opaque(b) && !is_leaf(b)) {
                want = light_sky_level(x, y, z);
            } else { /* the brightest see-through neighbour */
                static const int k_s[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 },
                                               { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
                int f;

                for (want = 0, f = 0; f < 6; f++) {
                    int nbk = world_get(&w, cx * CHUNK_SIZE + x + k_s[f][0], y + k_s[f][1],
                                        cx * CHUNK_SIZE + z + k_s[f][2]);
                    int l = light_sky_level(x + k_s[f][0], y + k_s[f][1], z + k_s[f][2]);

                    if (!block_opaque(nbk) && !is_leaf(nbk) && l > want)
                        want = l;
                }
            }
            lit += want > 0 && want < LIGHT_SKY;
            if (got != want && bad++ == 0)
                printf("world sky (%d, %d, %d): %d, want %d\n", x, y, z, got, want);
        }
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(lit > 200, 1);
    CHECK_EQ_INT(light_sky_world(&w, 0, WORLD_HEIGHT, 0), LIGHT_SKY);
    CHECK_EQ_INT(light_sky_world(&w, 0, -1, 0), 0);
}

/* light_sky_touched_box(): every edit that changes any chunk's sky light
 * says so, with a box holding every such chunk; one deep in rock does not. */
static void test_touched(void)
{
    static World w;
    static uint8_t before[4][WORLD_HEIGHT][CHUNK_SIZE + 2][CHUNK_SIZE + 2];
    int e, missed = 0, touched = 0, quiet = 0, box[4];

    test_world_cleared(&w);
    s_rng = 99;
    for (e = 0; e < 64 * 64 * 41; e++) /* solid rock up to y 40 */
        world_set(&w, e % 64 - 32, e / (64 * 64), e / 64 % 64 - 32, BLOCK_STONE);
    for (e = 0; e < 3000; e++)
        world_set(&w, rnd(64) - 32, 50 + rnd(25), rnd(64) - 32, rnd(3) ? BLOCK_STONE : BLOCK_OAK_LEAVES);
    for (e = 0; e < 120; e++) {
        int x = rnd(32) - 16, y = e < 10 ? 5 + rnd(20) : 45 + rnd(30), z = rnd(32) - 16, k, pass;

        for (pass = 0; pass < 2; pass++) {
            for (k = 0; k < 4; k++) {
                const Chunk *nb[NB_COUNT];
                int cx = k % 2 - 1, cz = k / 2 - 1, lx, ly, lz, diff = 0;

                world_neighbours(&w, cx, cz, nb);
                light_sky_build(world_chunk(&w, cx, cz), nb, 0, WORLD_HEIGHT - 1);
                for (ly = 0; ly < WORLD_HEIGHT; ly++)
                    for (lz = -1; lz <= CHUNK_SIZE; lz++)
                        for (lx = -1; lx <= CHUNK_SIZE; lx++) {
                            uint8_t l = (uint8_t)light_sky_level(lx, ly, lz);

                            if (pass == 0)
                                before[k][ly][lz + 1][lx + 1] = l;
                            else
                                diff |= before[k][ly][lz + 1][lx + 1] != l;
                        }
                if (diff && !(touched && cx >= box[0] && cz >= box[1] && cx <= box[2] && cz <= box[3]))
                    missed++;
            }
            if (pass == 0) {
                touched = light_sky_touched_box(&w, x, y, z, box);
                world_set(&w, x, y, z, world_get(&w, x, y, z) == BLOCK_AIR ? BLOCK_STONE : BLOCK_AIR);
                quiet += !touched;
            }
        }
    }
    CHECK_EQ_INT(missed, 0);
    CHECK_EQ_INT(quiet >= 10, 1); /* the deep ones */
    CHECK_EQ_INT(light_sky_touched_box(&w, 3, 70 + 40, 3, box), 1);
    CHECK_EQ_INT(box[0] == block_to_chunk(3 - 8) && box[2] == block_to_chunk(3 + 8), 1);
    /* Overnight 11-30: light that comes round a ledge, from a shaft beside. */
    test_world_cleared(&w);
    for (e = 0; e < 64 * 64 * 31; e++) /* rock up to y 30 */
        world_set(&w, e % 64 - 32, e / (64 * 64), e / 64 % 64 - 32, BLOCK_STONE);
    for (e = 0; e < 24; e++) /* a shaft at x 10, along y 13 to x 7, down to y 10 */
        world_set(&w, e < 18 ? 10 : e < 21 ? 27 - e : 7, e < 18 ? 13 + e : e < 21 ? 13 : 33 - e, 8, BLOCK_AIR);
    CHECK_EQ_INT(light_sky_touched_box(&w, 7, 10, 8, box), 1);
}

void test_light_sky(void)
{
    test_shapes();
    test_random();
    test_big_cave();
    test_world_cells();
    test_touched();
}
