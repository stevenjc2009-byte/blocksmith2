#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "chunk.h"
#include "mesh.h"
#include "test.h"
#include "water.h"
#include "water_look.h"
#include "water_mesh.h"

/* Overnight 11-30: water. Which way a sloped top runs and how its tile is
 * turned (water_look.h), which tile each face of the water mesh shows
 * (water_mesh.h), the order the chunks' water is drawn in, and how dark it
 * gets under water (water.h). */

#define MAXV 6000
#define FLOOR 9
#define L 10
#define EPS 1e-6f

static Chunk s_c;
static MeshVertex s_v[MAXV];
static int s_n;
static World s_w;

/* Corner heights falling gx across x and gz across z. */
static void slope(float gx, float gz, float h[4])
{
    int cx, cz;

    for (cz = 0; cz < 2; cz++)
        for (cx = 0; cx < 2; cx++)
            h[cx + 2 * cz] = 0.9f - (float)cx * gx - (float)cz * gz;
}

static int dir_of(float gx, float gz)
{
    float h[4];

    slope(gx, gz, h);
    return water_top_dir(h);
}

static void test_dir(void)
{
    int d, dx, dz, bad = 0;

    CHECK_EQ_INT(dir_of(0.0f, 0.3f), 0); /* downhill +z */
    CHECK_EQ_INT(dir_of(0.3f, 0.3f), 1);
    CHECK_EQ_INT(dir_of(0.3f, 0.0f), 2); /* +x */
    CHECK_EQ_INT(dir_of(0.3f, -0.3f), 3);
    CHECK_EQ_INT(dir_of(0.0f, -0.3f), 4); /* -z */
    CHECK_EQ_INT(dir_of(-0.3f, -0.3f), 5);
    CHECK_EQ_INT(dir_of(-0.3f, 0.0f), 6); /* -x */
    CHECK_EQ_INT(dir_of(-0.3f, 0.3f), 7);
    CHECK_EQ_INT(dir_of(0.0f, 0.0f), WATER_DIR_NONE);
    CHECK_EQ_INT(dir_of(0.00001f, 0.0f), WATER_DIR_NONE); /* too little to see */
    CHECK_EQ_INT(dir_of(0.5f, 0.1f), 2);  /* mostly +x: snapped to it */
    CHECK_EQ_INT(dir_of(0.5f, 0.3f), 1);  /* past halfway to the corner */
    CHECK_EQ_INT(dir_of(-0.1f, -0.5f), 4);
    for (d = 0; d < WATER_DIRS; d++) { /* each way's step is the way back */
        water_dir_step(d, &dx, &dz);
        bad += dir_of(0.3f * (float)dx, 0.3f * (float)dz) != d;
    }
    CHECK_EQ_INT(bad, 0);
    water_dir_step(WATER_DIR_NONE, &dx, &dz);
    CHECK_EQ_INT(dx == 0 && dz == 0, 1);
    water_dir_step(WATER_DIRS, &dx, &dz);
    CHECK_EQ_INT(dx == 0 && dz == 0, 1);
}

static int inside(float u, float v, const float uv[4])
{
    return u >= uv[0] - EPS && u <= uv[2] + EPS && v >= uv[1] - EPS && v <= uv[3] + EPS;
}

static void test_uv(void)
{
    float uv[4], out[2], other[2];
    int d, cx, cz, dx, dz, bad = 0, down = 0, up = 0;

    blocktex_tile_uv(TILE_WATER_FLOW, uv);
    for (cz = 0; cz < 2; cz++)
        for (cx = 0; cx < 2; cx++) {
            /* Way 0 and flat: upright, as every top face (mesh.h). */
            water_top_uv(0, cx, cz, uv, out);
            CHECK_NEAR(out[0], cx ? uv[2] : uv[0], EPS);
            CHECK_NEAR(out[1], cz ? uv[1] : uv[3], EPS);
            water_top_uv(WATER_DIR_NONE, cx, cz, uv, other);
            CHECK_EQ_INT(out[0] == other[0] && out[1] == other[1], 1);
            /* A turn, not a mirror: the way back is a half turn. */
            water_top_uv(2, cx, cz, uv, out);
            water_top_uv(6, 1 - cx, 1 - cz, uv, other);
            bad += fabsf(out[0] - other[0]) > EPS || fabsf(out[1] - other[1]) > EPS;
        }
    for (d = 0; d < WATER_DIRS; d += 2) { /* the four sides */
        water_dir_step(d, &dx, &dz);
        for (cz = 0; cz < 2; cz++)
            for (cx = 0; cx < 2; cx++) {
                int ahead = (2 * cx - 1) * dx + (2 * cz - 1) * dz; /* +1 downhill, -1 up */

                water_top_uv(d, cx, cz, uv, out);
                bad += !inside(out[0], out[1], uv);
                /* The tile's bottom edge (v uv[1]) downhill, the streaks' way. */
                down += ahead > 0 && fabsf(out[1] - uv[1]) < EPS;
                up += ahead < 0 && fabsf(out[1] - uv[3]) < EPS;
            }
    }
    CHECK_EQ_INT(down, 8);
    CHECK_EQ_INT(up, 8);
    for (d = 0; d < WATER_DIRS; d++) { /* turned, never mirrored: the same hand as upright */
        float o[3][2];

        water_top_uv(d, 0, 0, uv, o[0]);
        water_top_uv(d, 1, 0, uv, o[1]);
        water_top_uv(d, 0, 1, uv, o[2]);
        bad += (o[1][0] - o[0][0]) * (o[2][1] - o[0][1]) -
                   (o[2][0] - o[0][0]) * (o[1][1] - o[0][1]) >= 0.0f; /* upright: u right, v down */
    }
    for (d = 1; d < WATER_DIRS; d += 2) { /* across a corner: inside, a square */
        float c[4][2];

        for (cz = 0; cz < 2; cz++)
            for (cx = 0; cx < 2; cx++) {
                water_top_uv(d, cx, cz, uv, c[cx + 2 * cz]);
                bad += !inside(c[cx + 2 * cz][0], c[cx + 2 * cz][1], uv);
            }
        /* The downhill corner lowest down the tile, the uphill one highest. */
        water_dir_step(d, &dx, &dz);
        {
            int lo = (dx > 0) + 2 * (dz > 0), hi = 3 - lo;

            bad += !(c[lo][1] < c[hi][1] - 0.5f * (uv[3] - uv[1]));
            bad += fabsf(c[0][0] - c[3][0]) + fabsf(c[0][1] - c[3][1]) < 1e-4f;
        }
    }
    CHECK_EQ_INT(bad, 0);
}

static void test_order(void)
{
    float x[5] = { 0.0f, 10.0f, 20.0f, 30.0f, 0.0f }, z[5] = { 0 };
    float tx[3] = { 5.0f, -5.0f, 5.0f }, tz[3] = { 0.0f, 0.0f, 0.0f };
    float mx[4] = { 1.0f, 9.0f, -9.0f, 3.0f }, mz[4] = { 0 };
    int order[5];

    water_order_far_first(x, z, 4, 0.0f, 0.0f, order);
    CHECK_EQ_INT(order[0] * 1000 + order[1] * 100 + order[2] * 10 + order[3], 3210);
    water_order_far_first(x, z, 4, 30.0f, 0.0f, order); /* from the other end */
    CHECK_EQ_INT(order[0] * 1000 + order[1] * 100 + order[2] * 10 + order[3], 123);
    water_order_far_first(tx, tz, 3, 0.0f, 0.0f, order); /* ties: as given */
    CHECK_EQ_INT(order[0] * 100 + order[1] * 10 + order[2], 12);
    water_order_far_first(mx, mz, 4, 0.0f, 0.0f, order);
    CHECK_EQ_INT(order[0] * 1000 + order[1] * 100 + order[2] * 10 + order[3], 1230);
    order[0] = 7;
    water_order_far_first(x, z, 0, 0.0f, 0.0f, order);
    CHECK_EQ_INT(order[0], 7); /* none: nothing written */
}

static void floor_chunk(void)
{
    int x, z;

    chunk_clear(&s_c);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++)
            chunk_set(&s_c, x, FLOOR, z, BLOCK_STONE);
}

static void build(void)
{
    s_n = water_mesh_build(&s_c, NULL, 0.0f, 0.0f, s_v, MAXV);
}

/* How many faces of cell (x, y, z) of kind `kind` (1 top, 2 bottom, 0 a
 * side) there are (*all) and how many of those have every corner in tile
 * `tile`'s part of the texture (returned). A face is the cell's when its
 * middle is in or on the edge of the cell's square: no face lies between
 * two water cells, so a side on the edge is the water cell's. */
static int faces(int x, int y, int z, int kind, int tile, int *all)
{
    float uv[4];
    int f, i, n = 0, in = 0;

    blocktex_tile_uv(tile, uv);
    for (f = 0; f + MESH_FACE_VERTS <= s_n; f += MESH_FACE_VERTS) {
        float lo = 1e9f, hi = -1e9f, mx = 0.0f, mz = 0.0f;
        int k, ok = 1;

        for (i = 0; i < MESH_FACE_VERTS; i++) {
            const MeshVertex *v = &s_v[f + i];

            lo = fminf(lo, v->y);
            hi = fmaxf(hi, v->y);
            mx += v->x / MESH_FACE_VERTS;
            mz += v->z / MESH_FACE_VERTS;
            ok &= inside(v->u, v->v, uv);
        }
        if (lo > (float)y + EPS && lo <= (float)y + 1 + EPS)
            k = 1; /* every corner up the cell: a top, flat or sloped */
        else if (fabsf(lo - (float)y) <= EPS)
            k = hi <= (float)y + EPS ? 2 : 0;
        else
            continue; /* another layer's */
        if (k != kind || mx < (float)x - EPS || mx > (float)x + 1 + EPS ||
            mz < (float)z - EPS || mz > (float)z + 1 + EPS)
            continue;
        n++;
        in += ok;
    }
    *all = n;
    return in;
}

/* The top of cell (x, z) on L: the v of its vertices at x + 1 and at x. */
static void top_v(int x, int z, float *v_far, float *v_near)
{
    int i;

    *v_far = *v_near = -1.0f;
    for (i = 0; i < s_n; i++) {
        const MeshVertex *v = &s_v[i];
        int f = i - i % MESH_FACE_VERTS, k, top = 1;

        for (k = 0; k < MESH_FACE_VERTS; k++)
            top &= s_v[f + k].y > (float)L + EPS && s_v[f + k].x >= (float)x - EPS &&
                   s_v[f + k].x <= (float)x + 1 + EPS && s_v[f + k].z >= (float)z - EPS &&
                   s_v[f + k].z <= (float)z + 1 + EPS;
        if (!top)
            continue;
        if (v->x == (float)(x + 1))
            *v_far = v->v;
        else
            *v_near = v->v;
    }
}

static void test_mesh_tiles(void)
{
    float flow[4], still[4], far, near;
    int n, in;

    blocktex_tile_uv(TILE_WATER_FLOW, flow);
    blocktex_tile_uv(TILE_WATER, still);

    /* A lone source: flat top, still water's tile upright, sides the same. */
    floor_chunk();
    chunk_set(&s_c, 5, L, 5, BLOCK_WATER);
    build();
    CHECK_EQ_INT(s_n, 5 * MESH_FACE_VERTS); /* no bottom on the floor */
    in = faces(5, L, 5, 1, TILE_WATER, &n);
    CHECK_EQ_INT(n * 10 + in, 11);
    in = faces(5, L, 5, 0, TILE_WATER, &n);
    CHECK_EQ_INT(n * 10 + in, 44);

    /* Against stone and against water: no face. */
    chunk_set(&s_c, 6, L, 5, BLOCK_STONE);
    chunk_set(&s_c, 5, L, 6, BLOCK_WATER);
    build();
    CHECK_EQ_INT(s_n, (2 + 5) * MESH_FACE_VERTS); /* two tops, sides 2 + 3 */

    /* Water running off a source down +x: the flowing cells' tops show the
     * flowing tile turned downhill, their sides the flowing tile too. */
    floor_chunk();
    chunk_set(&s_c, 5, L, 5, BLOCK_WATER);
    chunk_set(&s_c, 6, L, 5, BLOCK_FLOW_1);
    chunk_set(&s_c, 7, L, 5, BLOCK_FLOW_2);
    chunk_set(&s_c, 8, L, 5, BLOCK_FLOW_3);
    build();
    in = faces(7, L, 5, 1, TILE_WATER_FLOW, &n);
    CHECK_EQ_INT(n * 10 + in, 11);
    top_v(7, 5, &far, &near);
    CHECK_NEAR(far, flow[1], EPS);  /* downhill: the tile's bottom */
    CHECK_NEAR(near, flow[3], EPS); /* uphill: its top */
    in = faces(7, L, 5, 0, TILE_WATER_FLOW, &n);
    CHECK_EQ_INT(n * 10 + in, 22); /* the +z and -z sides, low rows of the flowing tile */
    in = faces(5, L, 5, 0, TILE_WATER, &n);
    CHECK_EQ_INT(n * 10 + in, 33); /* the source's sides stay still water */

    /* A fall: full height, its sides the flowing tile, its top (water above
     * it is none here) still. */
    floor_chunk();
    chunk_set(&s_c, 5, L, 5, BLOCK_FALL);
    chunk_set(&s_c, 5, L + 1, 5, BLOCK_FALL);
    build();
    in = faces(5, L, 5, 0, TILE_WATER_FLOW, &n);
    CHECK_EQ_INT(n * 10 + in, 44);
    in = faces(5, L + 1, 5, 0, TILE_WATER_FLOW, &n);
    CHECK_EQ_INT(n * 10 + in, 44);
    in = faces(5, L + 1, 5, 1, TILE_WATER, &n);
    CHECK_EQ_INT(n * 10 + in, 11);
    (void)still;
}

/* Stone to 50, water 51 to 62 over x and z -8 to 7 (as test_water.c). */
static void sea(void)
{
    int x, y, z;

    test_world_cleared(&s_w);
    for (x = -8; x < 8; x++)
        for (z = -8; z < 8; z++)
            for (y = 0; y <= 62; y++)
                world_set(&s_w, x, y, z, y <= 50 ? BLOCK_STONE : BLOCK_WATER);
}

static void test_under(void)
{
    float d, last = 2.0f;
    int i, bad = 0;

    sea();
    CHECK_NEAR(water_eye_depth(&s_w, 0.5f, 56.3f, 0.5f), 62.0 + WATER_TOP - 56.3, 1e-4);
    CHECK_NEAR(water_eye_depth(&s_w, 0.5f, 62.85f, 0.5f), 0.025, 1e-4);
    CHECK_NEAR(water_eye_depth(&s_w, 0.5f, 63.2f, 0.5f), 0.0, 0.0); /* in air */
    CHECK_NEAR(water_eye_depth(&s_w, 20.5f, 56.0f, 0.5f), 0.0, 0.0);
    for (i = 0; i < 40; i++) /* the whole column: deeper is darker */
        world_set(&s_w, 3, i + 1, 3, BLOCK_WATER);
    d = water_eye_depth(&s_w, 3.5f, 10.5f, 3.5f);
    CHECK_EQ_INT(d >= (float)WATER_DEPTH_MAX && d < 60.0f, 1);

    CHECK_NEAR(water_under_dim(0.0f), 1.0, 0.0);
    CHECK_NEAR(water_under_dim(-3.0f), 1.0, 0.0);
    CHECK_NEAR(water_under_dim(10.0f), 1.0 - 10.0 * WATER_DIM_PER_BLOCK, 1e-6);
    CHECK_NEAR(water_under_dim(d), WATER_DIM_MIN, 0.0);
    for (i = 0; i <= 60; i++) {
        float dim = water_under_dim((float)i * 0.5f);

        bad += dim > last || dim < WATER_DIM_MIN;
        last = dim;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(water_under_dim(2.0f) < 1.0f, 1);
    CHECK_EQ_INT(WATER_TINT_R < WATER_TINT_G && WATER_TINT_G <= WATER_TINT_B, 1); /* blue-green */
    CHECK_EQ_INT(WATER_TINT_B <= 1.0f && WATER_DIM_MIN > 0.2f, 1);
}

void test_water_look(void)
{
    test_dir();
    test_uv();
    test_order();
    test_mesh_tiles();
    test_under();
}
