/* The v0.4.0 blocks (more_blk.h): ids, tiles, solidity, break times, tools,
 * drops, sounds, map colours, the creative list and the recipes. */
#include "blocktex.h"
#include "block.h"
#include "item.h"
#include "mapcolor.h"
#include "mine.h"
#include "more_blk.h"
#include "net_msg.h"
#include "picker.h"
#include "recipe.h"
#include "sfx.h"
#include "test.h"
#include "test_v040.h"
#include "tool.h"

static uint32_t s_atlas[BLOCKTEX_TEXELS];

/* What a w by h shape of cells, top-left in the grid, makes, and how many. */
static int made(int w, int h, const int *cells, int *n)
{
    int g[CRAFT_CELLS] = { 0 }, i;
    const Recipe *r;

    for (i = 0; i < w * h; i++)
        g[(i / w) * CRAFT_SIDE + i % w] = cells[i];
    r = recipe_match(g);
    *n = r != NULL ? r->n : 0;
    return r != NULL ? r->out : BLOCK_AIR;
}

static int made_all(int w, int h, int cell, int *n)
{
    int c[CRAFT_CELLS], i;

    for (i = 0; i < CRAFT_CELLS; i++)
        c[i] = cell;
    return made(w, h, c, n);
}

static int in_picker(int id)
{
    int i, n = 0;

    for (i = 0; i < picker_count(); i++)
        n += picker_block(i) == id;
    return n;
}

static uint32_t texel(int tile, int x, int y)
{
    return s_atlas[(tile / BLOCKTEX_PER_ROW * BLOCKTEX_TILE + y) * BLOCKTEX_SIZE +
                   tile % BLOCKTEX_PER_ROW * BLOCKTEX_TILE + x];
}

static void check_ids(void)
{
    /* Saved worlds keep working: the old ids are where they were. */
    CHECK_EQ_INT(BLOCK_STEM_LAST, 209);
    CHECK_EQ_INT(BLOCK_POLISHED_STONE, 210);
    CHECK_EQ_INT(BLOCK_DARK_ROCK, 213);
    CHECK_EQ_INT(BLOCK_COUNT, BLOCK_MORE_LAST + 1);
    CHECK_EQ_INT(BLOCK_COUNT <= 240, 1); /* 16 ids stay free */
    CHECK_EQ_INT(mor_is(BLOCK_STEM_LAST) || mor_is(BLOCK_COUNT), 0);
    CHECK_EQ_INT(mor_is(BLOCK_POLISHED_STONE) && mor_is(BLOCK_MORE_LAST), 1);
    CHECK_EQ_INT(block_id_ok(BLOCK_MORE_LAST) && !block_id_ok(BLOCK_MORE_LAST + 1), 1); /* the net's check */
    CHECK_EQ_INT(NET_VERSION, 6); /* an older game does not know these ids */
}

/* Each block has tiles of its own that are drawn, a colour on the map that
 * is no other block's beside it, and a place in the creative list. */
static void check_looks(void)
{
    int b, f, x, y, bad_tile = 0, spare = 0, same = 0, unlisted = 0, opaque = 0;

    blocktex_build(s_atlas);
    for (b = BLOCK_POLISHED_STONE; b <= BLOCK_MORE_LAST; b++) {
        int rgb[3], other[3];

        for (f = 0; f < FACE_COUNT; f++)
            bad_tile += block_face_tile(b, f) < 0 || block_face_tile(b, f) >= BLOCKTEX_TILES;
        bad_tile += block_face_tile(b, FACE_COUNT) != -1;
        map_block_rgb(b, rgb);
        map_block_rgb(b == BLOCK_POLISHED_STONE ? BLOCK_MORE_LAST : b - 1, other);
        same += rgb[0] == other[0] && rgb[1] == other[1] && rgb[2] == other[2];
        same += rgb[0] == 150 && rgb[1] == 150 && rgb[2] == 150; /* the map's grey for unknown */
        unlisted += in_picker(b) != 1;
        opaque += block_opaque(b) && !block_solid(b);
    }
    CHECK_EQ_INT(bad_tile, 0);
    CHECK_EQ_INT(same, 0);
    CHECK_EQ_INT(unlisted, 0);
    CHECK_EQ_INT(opaque, 0);
    for (b = TILE_MORE_FIRST; b < TILE_MORE_END; b++) { /* none is the slate spare square or the magenta of no tile */
        int bad = 0, differ = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++) {
                bad += texel(b, x, y) == 0xFF00FFFFu;
                differ += texel(b, x, y) != texel(b, 0, 0);
            }
        spare += bad > 0 || differ < 16 || texel(b, 3, 8) == 0x46566EFFu;
    }
    CHECK_EQ_INT(spare, 0);
    CHECK_EQ_INT(TILE_MORE_END <= TILE_SPARE_FIRST + 80, 1); /* the pets' tiles come next */
}

/* A solid cube that wants a tool: seconds by hand, its tool, whether the
 * hand gets nothing, its sound; it drops `drop`. */
static void cube(int block, double secs, int tool, int needs, int sfx, int drop)
{
    CHECK_EQ_INT(block_solid(block) && block_opaque(block) && !block_is_plant(block), 1);
    CHECK_NEAR(mine_time(block), secs, 1e-6);
    CHECK_EQ_INT(tool_wants(block), tool);
    CHECK_EQ_INT(tool_harvests(block, BLOCK_AIR), !needs);
    CHECK_EQ_INT(sfx_material(block), sfx);
    CHECK_EQ_INT(item_drop_of(block), drop);
}

/* BLK-6: polished stone and the three rocks. */
static void check_rocks(void)
{
    int n, b;

    for (b = BLOCK_POLISHED_STONE; b <= BLOCK_DARK_ROCK; b++) {
        cube(b, 2.25, TOOL_PICKAXE, 1, SFX_STONE, b);
        CHECK_EQ_INT(tool_harvests(b, ITEM_WOOD_PICKAXE), 1);
        CHECK_EQ_INT(block_face_tile(b, FACE_POS_Y), TILE_POLISHED_STONE + (b - BLOCK_POLISHED_STONE));
    }
    CHECK_EQ_INT(made_all(2, 2, BLOCK_SMOOTH_STONE, &n) == BLOCK_POLISHED_STONE && n == 4, 1);
    CHECK_EQ_INT(made_all(2, 2, BLOCK_STONE, &n), BLOCK_STONE_BRICKS); /* as before */
}

void test_more_blk(void)
{
    check_ids();
    check_looks();
    check_rocks();
}
