#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "furnace.h"
#include "item.h"
#include "light.h"
#include "mesh.h"
#include "mine.h"
#include "more_blk.h"
#include "picker.h"
#include "shape.h"
#include "test.h"
#include "tool.h"
#include "world.h"

/* Row 5-10: glass. Solid but see-through: it hides only glass faces,
 * shades no corners, lets torch light through; sand cooks into it, it
 * breaks to nothing. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static Chunk s_c;
static World s_w;
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };

static uint32_t texel(int tile, int x, int y)
{
    int col = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(row + y) * BLOCKTEX_SIZE + col + x];
}

static int red(uint32_t c) { return (int)(c >> 24); }
static int alpha(uint32_t c) { return (int)(c & 0xFF); }

static void glass_block(void)
{
    int b, f, i, odd = 0, found = 0;

    CHECK_EQ_INT(BLOCK_GLASS, BLOCK_FURNACE_NORTH + 1); /* saved ids: only ever at the end */
    CHECK_EQ_INT(block_solid(BLOCK_GLASS), 1);
    CHECK_EQ_INT(block_opaque(BLOCK_GLASS), 0);
    for (b = -2; b < BLOCK_COUNT + 3; b++) /* every other block: opaque exactly when solid */
        if (b != BLOCK_GLASS && b != BLOCK_ICE && !mor_clear(b)) /* ice, BLK-13's framed glass: see-through too */
            odd += block_opaque(b) != (block_solid(b) && shape_kind(b) == SHAPE_NONE); /* shp-: shaped never */
    CHECK_EQ_INT(odd, 0);
    CHECK_EQ_INT(block_opaque(BLOCK_STONE) + block_opaque(BLOCK_FURNACE_NORTH), 2);
    for (f = 0; f < FACE_COUNT; f++)
        CHECK_EQ_INT(block_face_tile(BLOCK_GLASS, f), TILE_GLASS);
    CHECK_EQ_INT(block_turned(BLOCK_GLASS, 1.0f), BLOCK_GLASS);
    CHECK_EQ_INT(block_unturned(BLOCK_GLASS), BLOCK_GLASS);
    CHECK_EQ_INT(block_holds(BLOCK_GLASS), 0);

    /* Minecraft's hardness 0.3, no tool quicker, and it breaks to nothing. */
    CHECK_NEAR(mine_time(BLOCK_GLASS), 0.45f, 1e-6f);
    CHECK_NEAR(mine_time_with(BLOCK_GLASS, ITEM_STONE_PICKAXE), 0.45f, 1e-6f);
    CHECK_EQ_INT(tool_wants(BLOCK_GLASS), TOOL_NONE);
    CHECK_EQ_INT(tool_harvests(BLOCK_GLASS, BLOCK_AIR), 1);
    CHECK_EQ_INT(item_drop_of(BLOCK_GLASS), BLOCK_AIR);

    /* Sand of either colour cooks into it; it neither cooks nor burns. */
    CHECK_EQ_INT(furnace_result(BLOCK_SAND), BLOCK_GLASS);
    CHECK_EQ_INT(furnace_result(BLOCK_RED_SAND), BLOCK_GLASS);
    CHECK_EQ_INT(furnace_result(BLOCK_GLASS), BLOCK_AIR);
    CHECK_EQ_INT(furnace_result(BLOCK_SANDSTONE), BLOCK_AIR);
    CHECK_EQ_INT(furnace_fuel_ms(BLOCK_GLASS) + furnace_fuel_ms(BLOCK_SAND), 0);

    for (i = 0; i < picker_count(); i++) /* creative's picker has it, once */
        found += picker_block(i) == BLOCK_GLASS;
    CHECK_EQ_INT(found, 1);
}

static void glass_tile(void)
{
    int i, x, y, clear = 0;

    blocktex_build(s_atlas);
    for (i = 0; i < BLOCKTEX_TILE; i++) { /* the frame: every edge texel solid */
        CHECK_EQ_INT(alpha(texel(TILE_GLASS, i, 0)), 0xFF);
        CHECK_EQ_INT(alpha(texel(TILE_GLASS, 0, i)), 0xFF);
        CHECK_EQ_INT(alpha(texel(TILE_GLASS, i, 15)), 0xFF);
        CHECK_EQ_INT(alpha(texel(TILE_GLASS, 15, i)), 0xFF);
    }
    /* Lit along the top and left, darker along the bottom and right. */
    CHECK_EQ_INT(red(texel(TILE_GLASS, 8, 0)) > red(texel(TILE_GLASS, 8, 15)) + 30, 1);
    CHECK_EQ_INT(red(texel(TILE_GLASS, 0, 8)) > red(texel(TILE_GLASS, 15, 8)) + 30, 1);
    for (y = 1; y < 15; y++) /* inside: clear but for 10 glint texels */
        for (x = 1; x < 15; x++)
            clear += texel(TILE_GLASS, x, y) == 0;
    CHECK_EQ_INT(clear, 14 * 14 - 10);
    CHECK_EQ_INT(texel(TILE_GLASS, 8, 8), 0);
    CHECK_EQ_INT(alpha(texel(TILE_GLASS, 3, 3)) + alpha(texel(TILE_GLASS, 5, 4)) +
                 alpha(texel(TILE_GLASS, 11, 11)), 3 * 0xFF);
    CHECK_EQ_INT(red(texel(TILE_GLASS, 3, 3)) > 200, 1);
}

/* An independent count of the faces a chunk of air, stone, planks and glass
 * shows: a face is hidden by stone or planks beside it, or by glass when it
 * is glass's own; under the world hides, over it and past the sides do not. */
static int ref_faces(const Chunk *c)
{
    static const int k_step[FACE_COUNT][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 },
                                               { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    int x, y, z, f, n = 0;

    for (y = 0; y < WORLD_HEIGHT; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++) {
                int b = chunk_get(c, x, y, z);

                if (b == BLOCK_AIR)
                    continue;
                for (f = 0; f < FACE_COUNT; f++) {
                    int nx = x + k_step[f][0], ny = y + k_step[f][1], nz = z + k_step[f][2], o;

                    if (ny < 0)
                        continue;
                    o = (ny >= WORLD_HEIGHT || nx < 0 || nz < 0 || nx >= CHUNK_SIZE || nz >= CHUNK_SIZE)
                            ? BLOCK_AIR : chunk_get(c, nx, ny, nz);
                    n += !(o == BLOCK_STONE || o == BLOCK_PLANKS || (o == BLOCK_GLASS && b == BLOCK_GLASS));
                }
            }
    return n;
}

static int count_built(void)
{
    int faces = chunk_mesh_count(&s_c, k_none), n;
    MeshVertex *v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *v);

    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS);
    free(v);
    CHECK_EQ_INT(n, faces * MESH_FACE_VERTS);
    return faces;
}

static void glass_faces(void)
{
    static const int k_kinds[4] = { BLOCK_AIR, BLOCK_STONE, BLOCK_PLANKS, BLOCK_GLASS };
    unsigned rng = 510;
    int f, i, x, y, z, bad = 0;

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 10, 5, BLOCK_GLASS);
    CHECK_EQ_INT(count_built(), 6);
    for (f = 0; f < FACE_COUNT; f++)
        CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, f), 1);
    chunk_set(&s_c, 6, 10, 5, BLOCK_GLASS); /* glass beside glass: the faces between go */
    CHECK_EQ_INT(count_built(), 10);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_X), 0);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 6, 10, 5, FACE_NEG_X), 0);
    chunk_set(&s_c, 6, 10, 5, BLOCK_STONE); /* stone shows through glass; glass hides by stone */
    CHECK_EQ_INT(count_built(), 11);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 6, 10, 5, FACE_NEG_X), 1);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_X), 0);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 4, 10, 5, FACE_POS_X), 1); /* air beside glass */
    chunk_set(&s_c, 5, 0, 5, BLOCK_GLASS); /* the world's floor hides its bottom */
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 0, 5, FACE_NEG_Y), 0);
    CHECK_EQ_INT(count_built(), 16);

    for (i = 0; i < 6; i++) { /* random heaps against the reference */
        chunk_clear(&s_c);
        for (y = 0; y < 12; y++)
            for (z = 0; z < CHUNK_SIZE; z++)
                for (x = 0; x < CHUNK_SIZE; x++) {
                    rng = rng * 1103515245u + 12345u;
                    chunk_set(&s_c, x, y, z, k_kinds[(rng >> 16) % (i < 3 ? 4u : 2u) + (i < 3 ? 0u : 2u)]);
                }
        bad += count_built() != ref_faces(&s_c);
    }
    CHECK_EQ_INT(bad, 0);
}

/* How much the corners of stone (5, 10, 5)'s top face differ in brightness,
 * with `beside` at (6, 11, 5) over its +x edge. */
static float top_spread(int beside)
{
    int faces, n, k, i;
    MeshVertex *v;
    float spread = -1.0f;

    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 10, 5, BLOCK_STONE);
    chunk_set(&s_c, 6, 11, 5, beside);
    faces = chunk_mesh_count(&s_c, k_none);
    v = malloc((size_t)(faces + 1) * MESH_FACE_VERTS * sizeof *v);
    n = chunk_mesh_build(&s_c, k_none, 0.0f, 0.0f, v, faces * MESH_FACE_VERTS);
    for (k = 0; k + MESH_FACE_VERTS <= n; k += MESH_FACE_VERTS) {
        float lo = 9.0f, hi = -9.0f, minx = 99.0f;
        int top = 1;

        for (i = 0; i < MESH_FACE_VERTS; i++) {
            top &= v[k + i].y == 11.0f;
            minx = fminf(minx, v[k + i].x);
            lo = fminf(lo, v[k + i].r);
            hi = fmaxf(hi, v[k + i].r);
        }
        if (top && minx == 5.0f)
            spread = hi - lo;
    }
    free(v);
    return spread;
}

static void glass_shade(void)
{
    CHECK_NEAR(top_spread(BLOCK_GLASS), 0.0f, 1e-6f); /* glass shades no corner */
    CHECK_EQ_INT(top_spread(BLOCK_STONE) > 0.05f, 1);
    CHECK_NEAR(top_spread(BLOCK_AIR), 0.0f, 1e-6f);
}

/* A torch at (5, y, 5) shut in stone but for its +x side, which is `side`. */
static void boxed_torch(int y, int side)
{
    int f;
    static const int k_step[FACE_COUNT][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 },
                                               { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

    chunk_clear(&s_c);
    test_world_cleared(&s_w);
    for (f = 0; f < FACE_COUNT; f++) {
        int b = f == FACE_POS_X ? side : BLOCK_STONE;

        chunk_set(&s_c, 5 + k_step[f][0], y + k_step[f][1], 5 + k_step[f][2], b);
        world_set(&s_w, 5 + k_step[f][0], y + k_step[f][1], 5 + k_step[f][2], b);
    }
    chunk_set(&s_c, 5, y, 5, BLOCK_TORCH);
    world_set(&s_w, 5, y, 5, BLOCK_TORCH);
}

static void glass_light(void)
{
    boxed_torch(60, BLOCK_GLASS); /* light goes through the glass and on */
    CHECK_EQ_INT(light_build(&s_c, k_none, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(6, 60, 5), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_level(7, 60, 5), LIGHT_TORCH - 2);
    CHECK_EQ_INT(light_level(4, 60, 5), 0); /* stone stops it */
    CHECK_EQ_INT(light_world_level(&s_w, 6, 60, 5), LIGHT_TORCH - 1);
    CHECK_EQ_INT(light_world_level(&s_w, 7, 60, 5), LIGHT_TORCH - 2);
    CHECK_EQ_INT(light_world_level(&s_w, 5, 60, 7), LIGHT_TORCH - 4); /* round the box */

    boxed_torch(60, BLOCK_STONE); /* shut in: nothing gets out */
    CHECK_EQ_INT(light_build(&s_c, k_none, 0, WORLD_HEIGHT - 1), 1);
    CHECK_EQ_INT(light_level(7, 60, 5), 0);
    CHECK_EQ_INT(light_world_level(&s_w, 7, 60, 5), 0);
    CHECK_EQ_INT(light_world_level(&s_w, 6, 60, 5), 0);
}

void test_glass(void)
{
    glass_block();
    glass_tile();
    glass_faces();
    glass_shade();
    glass_light();
}
