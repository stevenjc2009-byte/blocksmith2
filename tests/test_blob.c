#include <math.h>
#include <string.h>

#include "alpha_test.h"
#include "blob_shadow.h"
#include "block.h"
#include "blocktex.h"
#include "blocktex_internal.h"
#include "test.h"

/* LIGHT-12 (opt/looks): blob shadows under the player and animals. */

static World s_w;
static Creatures s_cs;
static const float k_uv[4] = { 0.25f, 0.5f, 0.375f, 0.625f };

/* A flat floor of stone, its top at height 11 (the blocks at y 10). */
static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = SMALL_MIN * CHUNK_SIZE; z < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; z++)
        for (x = SMALL_MIN * CHUNK_SIZE; x < (SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE; x++)
            world_set(&s_w, x, 10, z, BLOCK_STONE);
}

static void tile(void)
{
    int x, y, in = 0, rim = 0, none = 0, bad = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            uint32_t t = blocktex_spare_texel(TILE_BLOB_SHADOW, x, y), a = t & 0xFFu;

            in += a == BLOB_SHADOW_ALPHA_IN;
            rim += a == BLOB_SHADOW_ALPHA_OUT;
            none += a == 0u;
            bad += (t >> 8) != 0u || (a != 0u && a < ALPHA_TEST_REF); /* black; and not thrown by the alpha test */
            bad += t != blocktex_spare_texel(TILE_BLOB_SHADOW, BLOCKTEX_TILE - 1 - x, y); /* even left and right */
            bad += t != blocktex_spare_texel(TILE_BLOB_SHADOW, x, BLOCKTEX_TILE - 1 - y);
        }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(in >= 20 && in <= 80, 1);
    CHECK_EQ_INT(rim >= 40 && rim <= 140, 1);
    CHECK_EQ_INT(none >= 30, 1); /* the corners are clear */
    CHECK_EQ_INT(in + rim + none, BLOCKTEX_TILE * BLOCKTEX_TILE);
}

static void quad(void)
{
    MeshVertex q[BLOB_SHADOW_VERTS], hi[BLOB_SHADOW_VERTS];
    float w0, w1, nx, ny, nz;
    int i, bad = 0;

    floor_world();
    CHECK_EQ_INT(blob_shadow_quad(&s_w, 5.5f, 11.0f, 5.5f, 0.3f, k_uv, q), 6); /* standing on it */
    for (i = 0; i < 6; i++) {
        bad += fabsf(q[i].y - 11.05f) > 1e-4f;
        bad += q[i].u < 0.25f - 1e-6f || q[i].u > 0.375f + 1e-6f || q[i].v < 0.5f - 1e-6f || q[i].v > 0.625f + 1e-6f;
    }
    CHECK_EQ_INT(bad, 0); /* flat, just over the floor, on the picture's tile */
    w0 = fmaxf(fmaxf(q[0].x, q[1].x), fmaxf(q[2].x, q[5].x)) - fminf(fminf(q[0].x, q[1].x), fminf(q[2].x, q[5].x));
    CHECK_NEAR(w0, 0.66f, 1e-3); /* 1.1 times the body's half, both ways */
    CHECK_NEAR((q[0].x + q[2].x) * 0.5f, 5.5f, 1e-4);
    CHECK_NEAR((q[0].z + q[2].z) * 0.5f, 5.5f, 1e-4);
    /* facing up: (b - a) x (c - a) points up, as a face seen from above runs */
    nx = (q[1].y - q[0].y) * (q[2].z - q[0].z) - (q[1].z - q[0].z) * (q[2].y - q[0].y);
    ny = (q[1].z - q[0].z) * (q[2].x - q[0].x) - (q[1].x - q[0].x) * (q[2].z - q[0].z);
    nz = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x);
    CHECK_EQ_INT(fabsf(nx) < 1e-6f && fabsf(nz) < 1e-6f && fabsf(ny) > 0.0f, 1);
    /* a body 2 blocks up: smaller, and the floor still the one under it */
    CHECK_EQ_INT(blob_shadow_quad(&s_w, 5.5f, 13.0f, 5.5f, 0.3f, k_uv, hi), 6);
    w1 = fmaxf(fmaxf(hi[0].x, hi[1].x), fmaxf(hi[2].x, hi[5].x)) - fminf(fminf(hi[0].x, hi[1].x), fminf(hi[2].x, hi[5].x));
    CHECK_EQ_INT(w1 < w0 * 0.75f && w1 > 0.0f, 1);
    CHECK_NEAR(hi[0].y, 11.05f, 1e-4);
    /* too high for ground, or over a hole: none */
    CHECK_EQ_INT(blob_shadow_quad(&s_w, 5.5f, 20.0f, 5.5f, 0.3f, k_uv, q), 0);
    world_set(&s_w, 5, 10, 5, BLOCK_AIR);
    CHECK_EQ_INT(blob_shadow_quad(&s_w, 5.5f, 11.0f, 5.5f, 0.3f, k_uv, q), 0);
    printf("looks: blob shadow %d vertices a body, %d for 12 animals and the player\n", BLOB_SHADOW_VERTS,
           13 * BLOB_SHADOW_VERTS);
    (void)ny;
}

static void pick(void)
{
    int out[BLOB_SHADOWS_MAX], n, i;

    creatures_init(&s_cs);
    for (i = 0; i < 20; i++) {
        s_cs.c[i].live = true;
        s_cs.c[i].kind = CREATURE_PIG;
        s_cs.c[i].x = (float)(19 - i); /* 19 .. 0, so index 19 is nearest to x = 0 */
        s_cs.c[i].y = 11.0f;
        s_cs.c[i].z = 0.0f;
    }
    n = blob_shadow_pick(&s_cs, 0.0f, 11.0f, 0.0f, out);
    CHECK_EQ_INT(n, BLOB_SHADOWS_MAX);
    CHECK_EQ_INT(out[0], 19); /* nearest first */
    CHECK_EQ_INT(out[1], 18);
    CHECK_EQ_INT(out[11], 8);
    s_cs.c[19].afloat = true; /* a squid swimming: no shadow */
    s_cs.c[18].live = false;
    n = blob_shadow_pick(&s_cs, 0.0f, 11.0f, 0.0f, out);
    CHECK_EQ_INT(n, BLOB_SHADOWS_MAX);
    CHECK_EQ_INT(out[0], 17);
    s_cs.c[17].x = 15.0f; /* out of range */
    s_cs.c[16].x = 40.0f;
    n = blob_shadow_pick(&s_cs, 0.0f, 11.0f, 0.0f, out);
    for (i = 0; i < n; i++)
        CHECK_EQ_INT(out[i] != 17 && out[i] != 16 && out[i] != 19 && out[i] != 18, 1);
    creatures_init(&s_cs);
    CHECK_EQ_INT(blob_shadow_pick(&s_cs, 0.0f, 0.0f, 0.0f, out), 0);
}

void test_blobshadow(void)
{
    tile();
    quad();
    pick();
}
