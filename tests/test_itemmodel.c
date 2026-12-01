#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "dye.h"
#include "figure.h"
#include "held.h"
#include "item.h"
#include "itemmodel.h"
#include "test.h"

/* Row 9-05: flat item models (itemmodel.h), held in the hand and the figure's. */

#define TOL 1e-4
#define N BLOCKTEX_TILE
#define H (ITEMMODEL_THICK * 0.5f)
#define TILE 5 /* any tile: the tests draw their own atlas */

static uint32_t s_atlas[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static uint32_t s_real[BLOCKTEX_SIZE * BLOCKTEX_SIZE];
static MeshVertex s_v[ITEMMODEL_MAX_VERTS];
static MeshVertex s_w[HELD_VERTS_MAX];

static void put(int tile, int x, int y, uint32_t c)
{
    s_atlas[((tile / BLOCKTEX_PER_ROW) * N + y) * BLOCKTEX_SIZE + (tile % BLOCKTEX_PER_ROW) * N + x] = c;
}

static bool solid(int tile, int x, int y)
{
    if (x < 0 || y < 0 || x >= N || y >= N)
        return false;
    return (s_atlas[((tile / BLOCKTEX_PER_ROW) * N + y) * BLOCKTEX_SIZE + (tile % BLOCKTEX_PER_ROW) * N + x] & 0xFF) >= 0x80;
}

static void clear(void)
{
    memset(s_atlas, 0, sizeof s_atlas);
}

/* The normal of triangle k * 3 of v (not unit), by the winding. */
static void normal(const MeshVertex *v, float out[3])
{
    float a[3] = { v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z };
    float b[3] = { v[2].x - v[0].x, v[2].y - v[0].y, v[2].z - v[0].z };

    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

/* Quads (6 vertices) of v whose winding normal points along axis (0 x, 1 y,
 * 2 z) in direction sign, and the area they cover; every quad must also
 * face away from the model's middle. Returns the count, -1 if a quad faces
 * inwards or a way that is no axis. */
static int quads_facing(const MeshVertex *v, int n, int axis, float sign, double *area)
{
    int q, count = 0, i;

    *area = 0.0;
    for (q = 0; q < n; q += 6) {
        float nm[3], mid[3] = { 0, 0, 0 }, len;
        int a = 0;

        normal(&v[q], nm);
        len = sqrtf(nm[0] * nm[0] + nm[1] * nm[1] + nm[2] * nm[2]);
        for (i = 1; i < 3; i++)
            a = fabsf(nm[i]) > fabsf(nm[a]) ? i : a;
        if (len < 1e-9f || fabsf(nm[a]) < 0.999f * len)
            return -1;
        for (i = 0; i < 6; i++) {
            mid[0] += v[q + i].x / 6.0f;
            mid[1] += v[q + i].y / 6.0f;
            mid[2] += v[q + i].z / 6.0f;
        }
        if (a == 2 && nm[a] * mid[a] < 0.0f) /* a front or back wound inwards */
            return -1;
        if (a == axis && nm[a] * sign > 0.0f) {
            count++;
            *area += len; /* the first triangle's doubled area: the quad is a rectangle */
        }
    }
    return count;
}

static void test_single(void)
{
    float uv[4];
    int n, i, f;
    double area;
    float x0 = 2.0f / N - 0.5f, x1 = 3.0f / N - 0.5f, y1 = 0.5f - 3.0f / N, y0 = 0.5f - 4.0f / N;

    clear();
    put(TILE, 2, 3, 0xFF8040FFu);
    n = itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS);
    CHECK_EQ_INT(n, 36); /* front, back, four edges */
    for (i = 0; i < n; i++) { /* only where the texel is: not mirrored, not moved */
        CHECK_EQ_INT(s_v[i].x >= x0 - TOL && s_v[i].x <= x1 + TOL, 1);
        CHECK_EQ_INT(s_v[i].y >= y0 - TOL && s_v[i].y <= y1 + TOL, 1);
        CHECK_EQ_INT(fabsf(s_v[i].z) <= H + TOL, 1);
    }
    CHECK_EQ_INT(quads_facing(s_v, n, 2, 1.0f, &area), 1); /* front */
    CHECK_NEAR(area, 1.0 / (N * N), 1e-6);
    CHECK_EQ_INT(quads_facing(s_v, n, 2, -1.0f, &area), 1); /* back */
    CHECK_EQ_INT(quads_facing(s_v, n, 0, -1.0f, &area), 1); /* left edge */
    CHECK_EQ_INT(quads_facing(s_v, n, 0, 1.0f, &area), 1);  /* right edge */
    CHECK_EQ_INT(quads_facing(s_v, n, 1, 1.0f, &area), 1);  /* top edge */
    CHECK_EQ_INT(quads_facing(s_v, n, 1, -1.0f, &area), 1); /* bottom edge */
    /* The front's texture is the texel, right way round: its right edge
     * (larger x) has the larger u, its top (larger y) the larger v. */
    blocktex_sub_uv(TILE, 2, 3, 3, 4, uv);
    for (f = 0; f < 6; f++) {
        CHECK_NEAR(s_v[f].u, s_v[f].x > (x0 + x1) / 2 ? uv[2] : uv[0], TOL);
        CHECK_NEAR(s_v[f].v, s_v[f].y > (y0 + y1) / 2 ? uv[3] : uv[1], TOL);
    }
    /* The back keeps each texel where it is (the picture seen through from behind). */
    for (f = 6; f < 12; f++)
        CHECK_NEAR(s_v[f].u, s_v[f].x > (x0 + x1) / 2 ? uv[2] : uv[0], TOL);
    CHECK_NEAR(s_v[0].r, 1.0, TOL);
    CHECK_NEAR(s_v[12].r, ITEMMODEL_EDGE_SHADE, TOL);
    CHECK_NEAR(s_v[0].t, 0.0, 0.0);
}

static void test_shapes(void)
{
    int n, x, y, i, sides, expect;
    double area, edge_area = 0.0, e;

    /* Alpha 0x80 and over is opaque; under it, see-through. */
    clear();
    put(TILE, 4, 4, 0xFFFFFF7Fu);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 0);
    put(TILE, 4, 4, 0xFFFFFF80u);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 36);
    /* Two texels side by side are one run: the shared side has no strip. */
    put(TILE, 5, 4, 0xFFFFFFFFu);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 36);
    /* Two apart are two shapes. */
    clear();
    put(TILE, 1, 1, 0xFFu);
    put(TILE, 8, 9, 0xFFu);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 72);
    /* An L of three: 4 front and back quads, 4 vertical edges, 1 top span,
     * 2 bottom spans; nothing where its texels touch. */
    clear();
    put(TILE, 1, 1, 0xFFu);
    put(TILE, 2, 1, 0xFFu);
    put(TILE, 1, 2, 0xFFu);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 66);
    /* Nothing opaque: nothing; a tile that is none: nothing. */
    clear();
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 0);
    CHECK_EQ_INT(itemmodel_build(s_atlas, -1, s_v, ITEMMODEL_MAX_VERTS), 0);
    CHECK_EQ_INT(itemmodel_build(s_atlas, ITEMMODEL_TILES, s_v, ITEMMODEL_MAX_VERTS), 0);
    /* A texel on the tile's border has its edge there too (the tile's border
     * is the end of the model). */
    put(TILE, 0, 0, 0xFFu);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS), 36);
    /* A busy pattern (every other texel): front and back area is the
     * opaque texels' alone, the edges are exactly the exposed sides. */
    clear();
    for (y = 0; y < N; y++)
        for (x = 0; x < N; x++)
            if ((x * 7 + y * 13 + x * y) % 17 < 2)
                put(TILE, x, y, 0xFFu);
    n = itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS);
    CHECK_EQ_INT(n > 36 && n != 12, 1);
    i = 0;
    sides = 0;
    for (y = 0; y < N; y++)
        for (x = 0; x < N; x++)
            if (solid(TILE, x, y)) {
                i++;
                sides += !solid(TILE, x - 1, y) + !solid(TILE, x + 1, y) + !solid(TILE, x, y - 1) +
                         !solid(TILE, x, y + 1);
            }
    CHECK_EQ_INT(quads_facing(s_v, n, 2, 1.0f, &area) > 0, 1);
    CHECK_NEAR(area, (double)i / (N * N), 1e-6);
    CHECK_EQ_INT(quads_facing(s_v, n, 2, -1.0f, &area) > 0, 1);
    CHECK_NEAR(area, (double)i / (N * N), 1e-6);
    for (i = 0; i < 4; i++) {
        quads_facing(s_v, n, i / 2, i % 2 ? 1.0f : -1.0f, &e);
        edge_area += e;
    }
    expect = sides;
    CHECK_NEAR(edge_area, (double)expect * ITEMMODEL_THICK / N, 1e-6);
    /* Every vertex is on a texel's corner that touches an opaque texel. */
    for (i = 0; i < n; i++) {
        int cx = (int)lroundf((s_v[i].x + 0.5f) * N), cy = (int)lroundf((0.5f - s_v[i].y) * N);

        CHECK_EQ_INT(solid(TILE, cx - 1, cy - 1) || solid(TILE, cx, cy - 1) || solid(TILE, cx - 1, cy) ||
                         solid(TILE, cx, cy), 1);
    }
}

/* A tile too busy for the cap falls back to one front and back. */
static void test_dense(void)
{
    int x, y, n;

    clear();
    for (y = 0; y < N; y++)
        for (x = 0; x < N; x++)
            if ((x + y) % 2 == 0)
                put(TILE, x, y, 0xFFu);
    n = itemmodel_build(s_atlas, TILE, s_v, ITEMMODEL_MAX_VERTS);
    CHECK_EQ_INT(n, 12);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, 36), 12);
    CHECK_EQ_INT(itemmodel_build(s_atlas, TILE, s_v, 6), 0); /* not even that fits */
}

static void test_cache(void)
{
    const MeshVertex *a, *b;
    int na, nb, builds;

    clear();
    put(TILE, 3, 3, 0xFFu);
    itemmodel_use_atlas(s_atlas);
    builds = itemmodel_builds();
    a = itemmodel_get(TILE, &na);
    CHECK_EQ_INT(a != NULL && na == 36, 1);
    CHECK_EQ_INT(itemmodel_builds(), builds + 1);
    b = itemmodel_get(TILE, &nb);
    CHECK_EQ_INT(a == b && na == nb, 1); /* the same mesh, not built again */
    CHECK_EQ_INT(itemmodel_builds(), builds + 1);
    itemmodel_get(TILE + 1, &nb); /* empty: built once, nothing */
    CHECK_EQ_INT(nb, 0);
    itemmodel_get(TILE + 1, &nb);
    CHECK_EQ_INT(itemmodel_builds(), builds + 2);
    CHECK_EQ_INT(itemmodel_get(-1, &nb) == NULL && nb == 0, 1);
    CHECK_EQ_INT(itemmodel_get(ITEMMODEL_TILES, &nb) == NULL && nb == 0, 1);
    itemmodel_flush(); /* a new texture pack: built again from the new picture */
    put(TILE, 4, 4, 0xFFu);
    a = itemmodel_get(TILE, &na);
    CHECK_EQ_INT(a != NULL && na == 72, 1);
    CHECK_EQ_INT(itemmodel_builds(), builds + 3);
    itemmodel_use_atlas(NULL);
    CHECK_EQ_INT(itemmodel_get(TILE, &na) == NULL && na == 0, 1);
}

static void extent_z(const MeshVertex *v, int n, float *lo, float *hi)
{
    int i;

    *lo = 1e9f;
    *hi = -1e9f;
    for (i = 0; i < n; i++) {
        *lo = v[i].z < *lo ? v[i].z : *lo;
        *hi = v[i].z > *hi ? v[i].z : *hi;
    }
}

/* Held: blocks stay cubes, every item with a tile is a thin model. */
static void test_item_held(void)
{
    float lo, hi, rgb[3];
    int id, n, m, items = 0, b;

    blocktex_build(s_real);
    itemmodel_use_atlas(s_real);
    CHECK_EQ_INT(held_flat(BLOCK_STONE) || held_flat(BLOCK_AIR) || held_flat(BLOCK_TORCH), 0);
    for (b = 0; b < BLOCK_COUNT; b++)
        if (held_flat(b))
            CHECK_EQ_INT(b, -1);
    n = held_build(BLOCK_STONE, 0.25f, s_w);
    CHECK_EQ_INT(n, MESH_BLOCK_VERTS); /* the cube path */
    extent_z(s_w, n, &lo, &hi);
    CHECK_NEAR(hi - lo, 1.0, TOL);
    for (id = ITEM_FIRST; id < ITEM_END; id++) {
        if (item_tile(id) < 0) {
            CHECK_EQ_INT(held_flat(id), 0);
            continue;
        }
        items++;
        CHECK_EQ_INT(held_flat(id), 1);
        n = held_build(id, 0.5f, s_w);
        CHECK_EQ_INT(n >= 12 && n <= HELD_VERTS_MAX, 1);
        extent_z(s_w, n, &lo, &hi);
        CHECK_EQ_INT(hi - lo <= ITEMMODEL_THICK + TOL, 1); /* flat, not a cube */
        CHECK_NEAR(s_w[n - 1].t, 0.5, TOL);
        dye_tint(id, rgb);
        CHECK_NEAR(s_w[0].r, rgb[0], TOL);
        CHECK_NEAR(s_w[0].b, rgb[2], TOL);
    }
    CHECK_EQ_INT(items > 100, 1);
    n = held_build(ITEM_WOOD_PICKAXE, 0.0f, s_w);
    CHECK_EQ_INT(n > MESH_BLOCK_VERTS, 1); /* a tool's outline is more than a cube's faces */
    CHECK_EQ_INT(held_build(ITEM_WOOD_PICKAXE, 0.0f, s_v) == n && memcmp(s_v, s_w, n * sizeof *s_w) == 0, 1);
    /* The same model for the same tile: an upgraded tool is its plain look. */
    m = held_build(ITEM_TOOL_UP1, 0.0f, s_v);
    CHECK_EQ_INT(m, n);
    /* A grey dye is tinted; the white one is not. */
    held_build(ITEM_DYE_WHITE, 0.0f, s_w);
    CHECK_NEAR(s_w[0].r, 1.0, 0.05);
    held_build(ITEM_DYE_WHITE + 1, 0.0f, s_w);
    dye_tint(ITEM_DYE_WHITE + 1, rgb);
    CHECK_NEAR(s_w[0].g, rgb[1], TOL);
    itemmodel_use_atlas(NULL);
    CHECK_EQ_INT(held_build(ITEM_WOOD_PICKAXE, 0.0f, s_w), 0); /* no atlas: nothing, not a crash */
}

static void tip_and_hilt(const MeshVertex *v, int n, int *tip, int *hilt)
{
    int i;

    *tip = *hilt = 0;
    for (i = 1; i < n; i++) {
        if (v[i].x + v[i].y > v[*tip].x + v[*tip].y)
            *tip = i;
        if (v[i].x + v[i].y < v[*hilt].x + v[*hilt].y)
            *hilt = i;
    }
}

static void test_figure_item(void)
{
    FigurePose p;
    MeshVertex out[HELD_VERTS_MAX], out2[HELD_VERTS_MAX];
    int n, tip, hilt, i;
    float mid0 = 0.0f, mid1 = 0.0f;

    blocktex_build(s_real);
    itemmodel_use_atlas(s_real);
    memset(&p, 0, sizeof p);
    p.t = 0.3f;
    n = held_build(ITEM_STONE_PICKAXE, p.t, s_w);
    CHECK_EQ_INT(figure_held_item(out, s_w, n, &p), n);
    tip_and_hilt(s_w, n, &tip, &hilt);
    /* Its tip is out in front (the figure faces -z at yaw 0) and up. */
    CHECK_EQ_INT(out[tip].z < out[hilt].z - 0.05f, 1);
    CHECK_EQ_INT(out[tip].y > out[hilt].y + 0.05f, 1);
    CHECK_NEAR(out[tip].t, p.t, TOL);
    CHECK_NEAR(out[tip].u, s_w[tip].u, TOL);
    /* Its size is FIGURE_ITEM_PX skin pixels across. */
    CHECK_EQ_INT(fabsf(out[tip].y - out[hilt].y) > 0.3f * FIGURE_ITEM_PX * FIGURE_PX, 1);
    /* It is a flat sheet standing up: thin across x. */
    {
        float lo = 1e9f, hi = -1e9f;

        for (i = 0; i < n; i++) {
            lo = out[i].x < lo ? out[i].x : lo;
            hi = out[i].x > hi ? out[i].x : hi;
        }
        CHECK_EQ_INT(hi - lo <= ITEMMODEL_THICK * FIGURE_ITEM_PX * FIGURE_PX + TOL, 1);
    }
    /* It swings with the arm. */
    p.hit = 1.0f;
    figure_held_item(out2, s_w, n, &p);
    for (i = 0; i < n; i++) {
        mid0 += out[i].z;
        mid1 += out2[i].z;
    }
    CHECK_EQ_INT(mid1 / n < mid0 / n - 0.1f, 1);
    CHECK_EQ_INT(figure_held_item(out, s_w, 0, &p), 0);
    itemmodel_use_atlas(NULL);
}

static void test_item_place(void)
{
    Held h;
    Mat4 a, b;
    float o[4], mid[4] = { 0, 0, 0, 1 };

    held_init(&h);
    held_place_flat(&a, &h);
    mat4_mul_vec4(&a, mid, o);
    CHECK_NEAR(o[0], HELD_FLAT_X, TOL);
    CHECK_NEAR(o[1], HELD_FLAT_Y, TOL);
    CHECK_NEAR(o[2], HELD_Z, TOL);
    held_place(&b, &h);
    CHECK_EQ_INT(memcmp(&a, &b, sizeof a) != 0, 1);
    /* The tip (up and right of the middle) ends up higher than the middle, and
     * nearer the middle's height than a far corner: blade up. */
    {
        float tipv[4] = { 0.4f, 0.4f, 0, 1 }, ho[4];

        mat4_mul_vec4(&a, tipv, ho);
        CHECK_EQ_INT(ho[1] > o[1] + 0.1f, 1);
        CHECK_EQ_INT(ho[1] - o[1] > ho[0] - o[0], 1); /* more up than across: tilted towards upright */
    }
    held_swing(&h);
    held_step(&h, HELD_SWING_TIME / 2.0f);
    held_place_flat(&b, &h);
    mat4_mul_vec4(&b, mid, o);
    CHECK_EQ_INT(o[1] < HELD_FLAT_Y - 0.05f, 1); /* it dips like the block */
}

void test_itemmodel(void)
{
    test_single();
    test_shapes();
    test_dense();
    test_cache();
    test_item_held();
    test_figure_item();
    test_item_place();
}
