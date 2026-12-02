#include <stdint.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "chunk_layers.h"
#include "chunk_mesh.h"
#include "test.h"
#include "water_mesh.h"

/* Ice is see-through like glass: solid, but it hides only the faces of ice
 * (or glass) beside it, never a stone's; light and sight go through it;
 * the water beside it draws no face where the ice's own is; its tile has
 * solid streaks and cracks with clear texels between, and no frame. */

static Chunk s_c;
static uint32_t s_atlas[BLOCKTEX_TEXELS];
static const Chunk *const k_none[NB_COUNT] = { NULL, NULL, NULL, NULL };

static void ice_rules(void)
{
    CHECK_EQ_INT(block_solid(BLOCK_ICE), 1);
    CHECK_EQ_INT(block_opaque(BLOCK_ICE), 0);
    CHECK_EQ_INT(block_opaque(BLOCK_PACKED_ICE), 1); /* packed ice stays a plain block */
}

static void ice_faces(void)
{
    chunk_clear(&s_c);
    chunk_set(&s_c, 5, 10, 5, BLOCK_ICE);
    CHECK_EQ_INT(chunk_mesh_count(&s_c, k_none), 6);
    chunk_set(&s_c, 6, 10, 5, BLOCK_ICE); /* ice beside ice: the faces between go */
    CHECK_EQ_INT(chunk_mesh_count(&s_c, k_none), 10);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_X), 0);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 6, 10, 5, FACE_NEG_X), 0);
    chunk_set(&s_c, 6, 10, 5, BLOCK_STONE); /* stone beside ice shows its face; the ice's is hidden */
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 6, 10, 5, FACE_NEG_X), 1);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_X), 0);
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 4, 10, 5, FACE_POS_X), 1); /* air beside ice */
    chunk_set(&s_c, 6, 10, 5, BLOCK_WATER); /* water beside ice: the ice's face is drawn... */
    CHECK_EQ_INT(chunk_face_visible(&s_c, k_none, 5, 10, 5, FACE_POS_X), 1);
    chunk_clear(&s_c); /* ...and the water's is not (no two faces on one plane) */
    chunk_set(&s_c, 6, 10, 5, BLOCK_WATER);
    CHECK_EQ_INT(water_mesh_count(&s_c, k_none), 6);
    chunk_set(&s_c, 5, 10, 5, BLOCK_ICE);
    CHECK_EQ_INT(water_mesh_count(&s_c, k_none), 5);
    chunk_set(&s_c, 6, 11, 5, BLOCK_ICE); /* a sheet over the water: its top stays (the surface is lower than the ice) */
    CHECK_EQ_INT(water_mesh_count(&s_c, k_none), 5);
}

/* A layer holding ice is not buried: chunk_face_layers() must reach it. */
static void ice_layers(void)
{
    const Chunk *const self[NB_COUNT] = { &s_c, &s_c, &s_c, &s_c };
    int lo, hi, x, y, z;

    chunk_clear(&s_c);
    for (y = 0; y < 64; y++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                chunk_set(&s_c, x, y, z, BLOCK_STONE);
    chunk_face_layers(&s_c, self, &lo, &hi);
    CHECK_EQ_INT(lo, 63);
    chunk_set(&s_c, 5, 40, 5, BLOCK_ICE);
    chunk_face_layers(&s_c, self, &lo, &hi);
    CHECK_EQ_INT(lo <= 39, 1);
    CHECK_EQ_INT(chunk_face_visible(&s_c, self, 5, 41, 5, FACE_NEG_Y), 1); /* the stone over it shows */
}

static void ice_tile(void)
{
    int x, y, solid = 0, clear = 0, edge_solid = 0;

    blocktex_build(s_atlas);
    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            int col = (TILE_ICE % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (TILE_ICE / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
            uint32_t t = s_atlas[(row + y) * BLOCKTEX_SIZE + col + x];

            solid += (t & 0xFF) == 0xFF;
            clear += (t & 0xFF) == 0;
            edge_solid += (x == 0 || y == 0 || x == 15 || y == 15) && (t & 0xFF) == 0xFF;
        }
    CHECK_EQ_INT(solid + clear, BLOCKTEX_TILE * BLOCKTEX_TILE); /* cut out, never half */
    CHECK_EQ_INT(edge_solid <= 24, 1);                          /* of 60: no frame, so no lines between blocks */
    for (x = 0; x < BLOCKTEX_TILE; x++) { /* no diagonal solid all along: no line across a frozen sea */
        int col = (TILE_ICE % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (TILE_ICE / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, n = 0;

        for (y = 0; y < BLOCKTEX_TILE; y++)
            n += (s_atlas[(row + y) * BLOCKTEX_SIZE + col + ((x - y) & 15)] & 0xFF) == 0xFF;
        CHECK_EQ_INT(n <= 10, 1);
    }
    for (y = 0; y < BLOCKTEX_TILE; y += 4) { /* no clear band: it would show a row per block */
        int col = (TILE_ICE % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, row = (TILE_ICE / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;
        int i, across = 0, down = 0;

        for (i = 0; i < 4 * BLOCKTEX_TILE; i++) {
            across += (s_atlas[(row + y + i / 16) * BLOCKTEX_SIZE + col + i % 16] & 0xFF) == 0xFF;
            down += (s_atlas[(row + i % 16) * BLOCKTEX_SIZE + col + y + i / 16] & 0xFF) == 0xFF;
        }
        CHECK_EQ_INT(across >= 9 && down >= 9, 1);
    }
    CHECK_EQ_INT(clear >= 100 && solid >= 50, 1);               /* mostly clear, but there */
}

void test_ice_see(void)
{
    ice_rules();
    ice_faces();
    ice_layers();
    ice_tile();
}
