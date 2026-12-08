/* The v0.4.0 blocks (more_blk.h): ids, tiles, solidity, break times, tools,
 * drops, sounds, map colours, the creative list and the recipes. */
#include "blocktex.h"
#include "block.h"
#include "chunk_mesh.h"
#include "item.h"
#include "mapcolor.h"
#include "mine.h"
#include "more_blk.h"
#include "net_msg.h"
#include "picker.h"
#include "place.h"
#include "recipe.h"
#include "sfx.h"
#include "shape_world.h"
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
    CHECK_EQ_INT(BLOCK_COUNT, BLOCK_BUILD_END); /* BUILD-4, -5, -6: their ids after these */
    CHECK_EQ_INT(BLOCK_COUNT, 256); /* every byte is a block (WORLD-3 took the last id, the snow layer) */
    CHECK_EQ_INT(mor_is(BLOCK_STEM_LAST) || mor_is(BLOCK_MORE_LAST + 1), 0);
    CHECK_EQ_INT(mor_is(BLOCK_POLISHED_STONE) && mor_is(BLOCK_MORE_LAST), 1);
    CHECK_EQ_INT(block_id_ok(BLOCK_COUNT - 1) && !block_id_ok(BLOCK_COUNT), 1); /* the net's check */
    CHECK_EQ_INT(NET_VERSION, 10); /* DIM-5: nor the Glasswild; an older game does not know the build picks' ids, nor makes the underworld vaults (WORLD-4), nor MP-1 and UI-1 messages */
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
        same += !block_is_crop(b) && rgb[0] == other[0] && rgb[1] == other[1] && rgb[2] == other[2]; /* PLAY-7: a crop's stages share a colour */
        same += rgb[0] == 150 && rgb[1] == 150 && rgb[2] == 150; /* the map's grey for unknown */
        unlisted += in_picker(b) != !block_is_crop(b); /* PLAY-7: no crop stage is held */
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

/* A placed pillar's cell, put against face `face` of a stone block at
 * (8, 40, 8): its state, and how many of its faces show each tile. */
static void check_pillar_on(int face, int want, int ends_axis)
{
    static World w;
    static MeshVertex v[64 * MESH_FACE_VERTS];
    Player p = { 0 };
    Camera cam = { 0 };
    RayHit hit = { 0 };
    int x, y, z, f, i, n, ends = 0, run_ok = 0, sides = 0, axis;
    float end_uv[4], side_uv[4];

    test_world_cleared(&w);
    p.x = p.z = 2.5f;
    p.y = 60.0f;
    world_set(&w, 8, 40, 8, BLOCK_STONE);
    hit.x = hit.z = 8;
    hit.y = 40;
    hit.face = face;
    CHECK_EQ_INT(place_hit(&w, &p, &cam, &hit, BLOCK_PILLAR, &x, &y, &z), 1);
    CHECK_EQ_INT(world_get(&w, x, y, z), BLOCK_PILLAR);
    CHECK_EQ_INT(world_shape_state(&w, x, y, z), want);
    /* Alone, all six faces are drawn: ends on the axis, the grooves of the
     * others run along it. */
    world_set(&w, 8, 40, 8, BLOCK_AIR);
    n = chunk_mesh_build_rows(world_chunk(&w, 0, 0), NULL, 0.0f, 0.0f, v, 64 * MESH_FACE_VERTS, 0, WORLD_HEIGHT, false);
    CHECK_EQ_INT(n, 6 * MESH_FACE_VERTS);
    blocktex_tile_uv(TILE_PILLAR_END, end_uv);
    blocktex_tile_uv(TILE_PILLAR_SIDE, side_uv);
    for (f = 0; f + MESH_FACE_VERTS <= n; f += MESH_FACE_VERTS) {
        const MeshVertex *a = &v[f];
        float mid_u = 0, mid_v = 0, d[3] = { 0, 0, 0 };
        int along = -1;

        for (i = 0; i < MESH_FACE_VERTS; i++) {
            mid_u += a[i].u / MESH_FACE_VERTS;
            mid_v += a[i].v / MESH_FACE_VERTS;
        }
        if (mid_u > end_uv[0] && mid_u < end_uv[2] && mid_v > (end_uv[1] < end_uv[3] ? end_uv[1] : end_uv[3]) &&
            mid_v < (end_uv[1] > end_uv[3] ? end_uv[1] : end_uv[3])) {
            for (axis = 0; axis < 3; axis++) { /* flat across its axis */
                float lo = 1e9f, hi = -1e9f;

                for (i = 0; i < MESH_FACE_VERTS; i++) {
                    float q = axis == 0 ? a[i].x : axis == 1 ? a[i].y : a[i].z;

                    lo = q < lo ? q : lo;
                    hi = q > hi ? q : hi;
                }
                ends += hi - lo < 0.01f && axis == ends_axis;
            }
            continue;
        }
        sides++;
        for (i = 1; i < MESH_FACE_VERTS; i++) { /* two corners with one u: the way between them is the grooves' */
            float du = a[i].u - a[0].u, dv = a[i].v - a[0].v;

            if (du * du < 1e-9f && dv * dv > 1e-9f) {
                d[0] = a[i].x - a[0].x;
                d[1] = a[i].y - a[0].y;
                d[2] = a[i].z - a[0].z;
            }
        }
        for (axis = 0; axis < 3; axis++)
            if (d[axis] * d[axis] > 0.5f)
                along = axis;
        run_ok += along == ends_axis;
    }
    CHECK_EQ_INT(ends, 2);
    CHECK_EQ_INT(sides, 4);
    CHECK_EQ_INT(run_ok, 4);
}

/* BLK-8: chiseled stone and the pillar. */
static void check_chiseled(void)
{
    int n;

    cube(BLOCK_CHISELED_STONE, 2.25, TOOL_PICKAXE, 1, SFX_STONE, BLOCK_CHISELED_STONE);
    cube(BLOCK_PILLAR, 1.2, TOOL_PICKAXE, 1, SFX_STONE, BLOCK_PILLAR);
    CHECK_EQ_INT(made_all(1, 2, BLOCK_STONE_SLAB, &n) == BLOCK_CHISELED_STONE && n == 1, 1);
    CHECK_EQ_INT(made_all(1, 2, BLOCK_STONE_BRICKS, &n) == BLOCK_PILLAR && n == 2, 1);
    CHECK_EQ_INT(block_face_tile(BLOCK_PILLAR, FACE_POS_Y), TILE_PILLAR_END);
    CHECK_EQ_INT(block_face_tile(BLOCK_PILLAR, FACE_POS_X), TILE_PILLAR_SIDE);
    check_pillar_on(FACE_POS_Y, MOR_UPRIGHT, 1);
    check_pillar_on(FACE_POS_X, MOR_ALONG_X, 0);
    check_pillar_on(FACE_NEG_Z, MOR_ALONG_Z, 2);
}

/* Nine of `item` make `block`, and it makes them again. */
static void nine(int item, int block)
{
    int n;

    CHECK_EQ_INT(made_all(3, 3, item, &n) == block && n == 1, 1);
    CHECK_EQ_INT(made_all(1, 1, block, &n) == item && n == 9, 1);
}

/* BLK-16: the metal and gem blocks: which tier of pickaxe gets each. */
static void check_metal(void)
{
    static const struct {
        int block, item, tier;
        double secs;
    } k[] = {
        { BLOCK_IRON_BLOCK, ITEM_IRON_INGOT, 2, 7.5 },     { BLOCK_GOLD_BLOCK, ITEM_GOLD_INGOT, 3, 4.5 },
        { BLOCK_DIAMOND_BLOCK, ITEM_DIAMOND, 3, 7.5 },     { BLOCK_LAPIS_BLOCK, ITEM_LAPIS_LAZULI, 2, 4.5 },
        { BLOCK_EMERALD_BLOCK, ITEM_EMERALD, 3, 7.5 },
    };
    int i;

    for (i = 0; i < (int)(sizeof k / sizeof k[0]); i++) {
        cube(k[i].block, k[i].secs, TOOL_PICKAXE, 1, SFX_STONE, k[i].block);
        CHECK_EQ_INT(tool_harvests(k[i].block, ITEM_WOOD_PICKAXE), 0);
        CHECK_EQ_INT(tool_harvests(k[i].block, ITEM_STONE_PICKAXE), k[i].tier == 2);
        CHECK_EQ_INT(tool_harvests(k[i].block, ITEM_IRON_PICKAXE), 1);
        CHECK_EQ_INT(block_face_tile(k[i].block, FACE_NEG_X), TILE_IRON_BLOCK + i);
        nine(k[i].item, k[i].block);
    }
}

/* test_more_blk2.c's way in to the helpers above. */
int mb_made(int w, int h, const int *cells, int *n) { return made(w, h, cells, n); }
int mb_made_all(int w, int h, int cell, int *n) { return made_all(w, h, cell, n); }
int mb_in_picker(int id) { return in_picker(id); }
void mb_cube(int block, double secs, int tool, int needs, int sfx, int drop) { cube(block, secs, tool, needs, sfx, drop); }
void mb_nine(int item, int block) { nine(item, block); }

void test_more_blk(void)
{
    check_ids();
    check_looks();
    check_rocks();
    check_chiseled();
    check_metal();
    test_more_blk2();
}
