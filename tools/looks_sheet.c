/* Contact sheets of the block atlas for checking tiles by eye (v0.4.0
 * looks job). Host tool, not part of the game; build it with the core
 * sources:
 *
 *   looks_sheet all   <out.png>   every tile of both pages at 8x, with a
 *                                  1-pixel grey gap, 16 tiles a row
 *   looks_sheet tiled <out.png>   the tiles in TILED_LIST (more: the v0.4.0 blocks' tiles), each repeated
 *                                  4 x 4 (as a wall of them shows) at 4x
 * Texels with alpha under 128 are drawn on a magenta-grey check. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "blocktex.h"
#include "pngout.h"

static const int k_tiled[] = {
    TILE_GRASS_TOP, TILE_GRASS_SIDE, TILE_DIRT, TILE_STONE, TILE_COBBLE, TILE_MOSSY_COBBLE,
    TILE_SAND, TILE_GRAVEL, TILE_PLANKS, TILE_LOG_SIDE, TILE_LOG_TOP, TILE_LEAVES,
    TILE_SNOW, TILE_SANDSTONE_SIDE, TILE_RED_SAND, TILE_COAL_ORE,
    TILE_IRON_ORE, TILE_GOLD_ORE, TILE_DIAMOND_ORE, TILE_BRICKS, TILE_WOOL_WHITE, TILE_BOOKSHELF, TILE_OBSIDIAN,
};

static void put(unsigned char *rgb, int w, int x, int y, uint32_t c, int bx, int by)
{
    unsigned char *p = rgb + ((size_t)y * (size_t)w + (size_t)x) * 3;
    int a = (int)(c & 0xFF), r = (int)(c >> 24), g = (int)((c >> 16) & 0xFF), b = (int)((c >> 8) & 0xFF);

    if (a < 128) {
        r = g = b = ((bx + by) & 1) ? 90 : 60;
        r += 40;
    }
    p[0] = (unsigned char)r;
    p[1] = (unsigned char)g;
    p[2] = (unsigned char)b;
}

int main(int argc, char **argv)
{
    static uint32_t atlas[BLOCKTEX_TEXELS];
    unsigned char *rgb;
    int w, h, i, x, y;

    if (argc < 3) {
        fprintf(stderr, "usage: looks_sheet all|tiled|more <out.png>\n");
        return 2;
    }
    blocktex_build(atlas);
    if (strcmp(argv[1], "all") == 0) {
        const int s = 8, cell = BLOCKTEX_TILE * s + 1;

        w = BLOCKTEX_PER_ROW * cell;
        h = BLOCKTEX_ROWS * cell;
        rgb = malloc((size_t)w * (size_t)h * 3);
        memset(rgb, 30, (size_t)w * (size_t)h * 3);
        for (i = 0; i < BLOCKTEX_TILES; i++)
            for (y = 0; y < BLOCKTEX_TILE * s; y++)
                for (x = 0; x < BLOCKTEX_TILE * s; x++) {
                    int tx = (i % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + x / s;
                    int ty = (i / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + y / s;

                    put(rgb, w, (i % BLOCKTEX_PER_ROW) * cell + x, (i / BLOCKTEX_PER_ROW) * cell + y,
                        atlas[ty * BLOCKTEX_SIZE + tx], x / s, y / s);
                }
    } else {
        const int more = strcmp(argv[1], "more") == 0;
        const int s = 4, n = more ? TILE_MORE_END - TILE_MORE_FIRST : (int)(sizeof k_tiled / sizeof k_tiled[0]), per = 5;
        const int cell = BLOCKTEX_TILE * 4 * s + 8;

        w = per * cell;
        h = ((n + per - 1) / per) * cell;
        rgb = malloc((size_t)w * (size_t)h * 3);
        memset(rgb, 30, (size_t)w * (size_t)h * 3);
        for (i = 0; i < n; i++)
            for (y = 0; y < BLOCKTEX_TILE * 4 * s; y++)
                for (x = 0; x < BLOCKTEX_TILE * 4 * s; x++) {
                    int tile = more ? TILE_MORE_FIRST + i : k_tiled[i];
                    int tx = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + (x / s) % BLOCKTEX_TILE;
                    int ty = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE + (y / s) % BLOCKTEX_TILE;

                    put(rgb, w, (i % per) * cell + x, (i / per) * cell + y,
                        atlas[ty * BLOCKTEX_SIZE + tx], x / s, y / s);
                }
    }
    return write_png(argv[2], rgb, w, h) ? 0 : 1;
}
