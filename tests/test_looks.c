#include <stdint.h>
#include <stdlib.h>

#include "blocktex.h"
#include "blocktex_internal.h"
#include "test.h"

/* v0.4.0 looks job (opt/looks): the tiles and sky items. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];

static int texel_green(int tile, int x, int y)
{
    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x, ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y;

    return (int)((s_atlas[ty * BLOCKTEX_SIZE + tx] >> 16) & 0xFF);
}

/* Largest gap between the mean green of the tile's sixteen 4 x 4 blocks. */
static int block_spread(int tile)
{
    int bx, by, x, y, lo = 1 << 20, hi = -1;

    for (by = 0; by < 4; by++)
        for (bx = 0; bx < 4; bx++) {
            int sum = 0;

            for (y = 0; y < 4; y++)
                for (x = 0; x < 4; x++)
                    sum += texel_green(tile, bx * 4 + x, by * 4 + y);
            lo = sum < lo ? sum : lo;
            hi = sum > hi ? sum : hi;
        }
    return (hi - lo) / 16;
}

/* Texels more than 40 under the tile's mean: the grout between pebbles. */
static int dark_texels(int tile)
{
    int x, y, sum = 0, n = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            sum += texel_green(tile, x, y);
    sum /= BLOCKTEX_TILE * BLOCKTEX_TILE;
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            n += texel_green(tile, x, y) < sum - 40;
    return n;
}

/* Soft patches break up the grass top; gravel is pebbles with grout. */
static void looks_tiles(void)
{
    int x, y, lo = 99, hi = -99, grass, grout;

    blocktex_build(s_atlas);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            int p = blocktex_grass_patch(x, y);

            lo = p < lo ? p : lo;
            hi = p > hi ? p : hi;
        }
    CHECK_EQ_INT(lo >= -9 && lo <= -3, 1); /* the patches go both ways, never past 9 */
    CHECK_EQ_INT(hi <= 9 && hi >= 3, 1);
    grass = block_spread(TILE_GRASS_TOP);
    printf("looks: grass spread %d\n", grass);
    CHECK_EQ_INT(grass >= 5, 1); /* the blocks' means differ: not flat noise */
    CHECK_EQ_INT(grass <= 24, 1); /* and it stays grass */
    grout = dark_texels(TILE_GRAVEL);
    printf("looks: gravel grout %d\n", grout);
    CHECK_EQ_INT(grout >= 3 && grout <= 60, 1);
    /* The pebbles wrap round the tile: its right edge runs on into its left as smoothly as inside. */
    {
        int seam = 0, inside = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++) {
            seam += abs(texel_green(TILE_GRAVEL, 15, y) - texel_green(TILE_GRAVEL, 0, y));
            inside += abs(texel_green(TILE_GRAVEL, 7, y) - texel_green(TILE_GRAVEL, 8, y));
        }
        CHECK_EQ_INT(seam <= inside * 2 + 40, 1);
    }
}

/* Does the tile join itself, right edge into left and bottom into top,
 * about as smoothly as it runs inside (7 into 8)? */
static int joins(int tile)
{
    int i, h_seam = 0, h_in = 0, v_seam = 0, v_in = 0;

    for (i = 0; i < BLOCKTEX_TILE; i++) {
        h_seam += abs(texel_green(tile, 15, i) - texel_green(tile, 0, i));
        h_in += abs(texel_green(tile, 7, i) - texel_green(tile, 8, i));
        v_seam += abs(texel_green(tile, i, 15) - texel_green(tile, i, 0));
        v_in += abs(texel_green(tile, i, 7) - texel_green(tile, i, 8));
    }
    return h_seam <= h_in * 2 + 80 && v_seam <= v_in * 2 + 80;
}

/* How many of the tile's rows (or columns) have an ore texel in them. */
static int ore_lines(uint32_t seed, int n, int cols, int *texels)
{
    int a, b, lines = 0;

    *texels = 0;
    for (a = 0; a < BLOCKTEX_TILE; a++) {
        int any = 0;

        for (b = 0; b < BLOCKTEX_TILE; b++) {
            int hit = blocktex_ore_cluster(cols ? a : b, cols ? b : a, seed, n) != 0;

            any |= hit;
            *texels += hit;
        }
        lines += any;
    }
    return lines;
}

/* Stone, cobble, ores and the rest join up when tiled, and an ore's
 * clusters are spread over the whole tile, not lined up. */
static void looks_wall(void)
{
    static const int k_tiles[] = { TILE_STONE, TILE_COBBLE, TILE_MOSSY_COBBLE, TILE_GRAVEL, TILE_GRASS_TOP,
                                   TILE_LEAVES };
    static const uint32_t k_seed[4] = { 81, 82, 83, 84 };
    static const int k_n[4] = { 4, 5, 3, 3 };
    size_t i;
    int o;

    blocktex_build(s_atlas);
    for (i = 0; i < sizeof k_tiles / sizeof k_tiles[0]; i++) {
        if (!joins(k_tiles[i]))
            printf("     (tile %d does not join itself)\n", k_tiles[i]);
        CHECK_EQ_INT(joins(k_tiles[i]), 1);
    }
    for (o = 0; o < 4; o++) {
        int t1, t2, rows = ore_lines(k_seed[o], k_n[o], 0, &t1), cols = ore_lines(k_seed[o], k_n[o], 1, &t2);

        int x2, y2, wraps = 1;

        for (y2 = 0; y2 < BLOCKTEX_TILE; y2++)
            for (x2 = 0; x2 < BLOCKTEX_TILE; x2++)
                wraps &= blocktex_ore_cluster(x2, y2, k_seed[o], k_n[o]) ==
                         blocktex_ore_cluster(x2 + BLOCKTEX_TILE, y2 + 3 * BLOCKTEX_TILE, k_seed[o], k_n[o]);
        CHECK_EQ_INT(wraps, 1); /* the clusters run on round the tile's edge */
        printf("looks: ore %d rows %d cols %d texels %d\n", o, rows, cols, t1);
        CHECK_EQ_INT(rows >= 8, 1); /* spread over most of the tile both ways */
        CHECK_EQ_INT(cols >= 8, 1);
        CHECK_EQ_INT(t1 >= 15 && t1 <= 60, 1); /* readable, but still mostly stone */
    }
}

void test_texsky(void)
{
    looks_tiles();
    looks_wall();
}
