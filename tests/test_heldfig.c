#include <math.h>
#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "figure.h"
#include "held.h"
#include "heldpose.h"
#include "item.h"
#include "itemmodel.h"
#include "test.h"

/* The hold- group: a tool in another player's hand, and in the third person
 * view (heldpose_on_figure), on a figure facing -z at yaw 0. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static MeshVertex s_m[HELD_VERTS_MAX], s_o[HELD_VERTS_MAX], s_p[HELD_VERTS_MAX];

static void ends(const MeshVertex *v, int n, int *hilt, int *tip)
{
    int i;

    *hilt = *tip = 0;
    for (i = 1; i < n; i++) {
        if (v[i].x + v[i].y < v[*hilt].x + v[*hilt].y)
            *hilt = i;
        if (v[i].x + v[i].y > v[*tip].x + v[*tip].y)
            *tip = i;
    }
}

static float dist(const MeshVertex *a, const float b[3])
{
    return sqrtf((a->x - b[0]) * (a->x - b[0]) + (a->y - b[1]) * (a->y - b[1]) + (a->z - b[2]) * (a->z - b[2]));
}

/* Where the fist is: the middle of a block held there. */
static void fist(const FigurePose *p, float out[3])
{
    MeshVertex b[HELD_VERTS_MAX], o[HELD_VERTS_MAX];
    int n = held_build(BLOCK_STONE, 0.5f, b), i;

    figure_held(o, b, n, p);
    out[0] = out[1] = out[2] = 0.0f;
    for (i = 0; i < n; i++) {
        out[0] += o[i].x / n;
        out[1] += o[i].y / n;
        out[2] += o[i].z / n;
    }
}

static int tool_ids(int *out, int max)
{
    int id, n = 0, k, tiles[64], seen;

    for (id = ITEM_FIRST; id < ITEM_END; id++) {
        if (!heldpose_is_tool(heldpose_kind(id)) || item_tile(id) < 0)
            continue;
        for (k = 0, seen = 0; k < n; k++)
            seen |= tiles[k] == item_tile(id);
        if (!seen && n < max) {
            tiles[n] = item_tile(id);
            out[n++] = id;
        }
    }
    return n;
}

static int same(const MeshVertex *a, const MeshVertex *b, int n)
{
    return memcmp(a, b, (size_t)n * sizeof *a) == 0;
}

static void test_tool_in_hand(void)
{
    FigurePose p;
    int ids[64], cnt, i, n, hilt, tip, bad = 0, k;
    float f[3], lo, hi, m0 = 0.0f, m1 = 0.0f;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    memset(&p, 0, sizeof p);
    p.t = 0.3f;
    fist(&p, f);
    cnt = tool_ids(ids, 64);
    CHECK_EQ_INT(cnt >= 14, 1);
    for (i = 0; i < cnt; i++) {
        n = held_build(ids[i], p.t, s_m);
        CHECK_EQ_INT(heldpose_on_figure(s_o, s_m, n, ids[i], &p), n);
        ends(s_m, n, &hilt, &tip);
        bad += !(s_o[tip].z < s_o[hilt].z - 0.1f);                    /* the head is out in front ... */
        bad += !(s_o[tip].y > s_o[hilt].y + 0.1f);                    /* ... and up */
        bad += !(dist(&s_o[hilt], f) < 0.45f * dist(&s_o[tip], f));   /* the handle is in the fist */
        bad += !(fabsf(s_o[tip].y - s_o[hilt].y) > 0.3f * FIGURE_TOOL_PX * FIGURE_PX);
        bad += !(s_o[tip].z < f[2] - 0.3f);                           /* the head is ahead of the fist, not behind */
    }
    CHECK_EQ_INT(bad, 0);
    /* A sheet standing up, thin across x. */
    n = held_build(ITEM_STONE_PICKAXE, p.t, s_m);
    heldpose_on_figure(s_o, s_m, n, ITEM_STONE_PICKAXE, &p);
    lo = 1e9f;
    hi = -1e9f;
    for (k = 0; k < n; k++) {
        lo = s_o[k].x < lo ? s_o[k].x : lo;
        hi = s_o[k].x > hi ? s_o[k].x : hi;
    }
    CHECK_EQ_INT(hi - lo <= ITEMMODEL_THICK * FIGURE_TOOL_PX * FIGURE_PX + 1e-4f, 1);
    /* Not mirrored: every big face of the sheet still winds outwards (so it
     * is not culled and its picture reads the right way round). */
    bad = 0;
    for (k = 0; k + 2 < n; k += 3) {
        float ax = s_o[k + 1].x - s_o[k].x, ay = s_o[k + 1].y - s_o[k].y, az = s_o[k + 1].z - s_o[k].z;
        float bx = s_o[k + 2].x - s_o[k].x, by = s_o[k + 2].y - s_o[k].y, bz = s_o[k + 2].z - s_o[k].z;
        float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
        float cx = (s_o[k].x + s_o[k + 1].x + s_o[k + 2].x) / 3.0f - 0.5f * (lo + hi);

        if (fabsf(nx) > 3.0f * (fabsf(ny) + fabsf(nz)) && nx * cx < 0.0f)
            bad++;
    }
    CHECK_EQ_INT(bad, 0);
    /* The picture's own u, v and light ride along. */
    CHECK_NEAR(s_o[3].u, s_m[3].u, 1e-5);
    CHECK_NEAR(s_o[3].t, p.t, 1e-5);
    /* It swings with the arm: the middle comes forward. */
    heldpose_on_figure(s_p, s_m, n, ITEM_STONE_PICKAXE, &p);
    p.hit = 1.0f;
    heldpose_on_figure(s_o, s_m, n, ITEM_STONE_PICKAXE, &p);
    for (k = 0; k < n; k++) {
        m0 += s_p[k].z;
        m1 += s_o[k].z;
    }
    CHECK_EQ_INT(m1 / n < m0 / n - 0.02f, 1);
    itemmodel_use_atlas(NULL);
}

/* Each kind of thing is put on the hand its own way. */
static void test_dispatch(void)
{
    FigurePose p;
    int n;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    memset(&p, 0, sizeof p);
    p.t = 0.4f;
    n = held_build(ITEM_STONE_SWORD, p.t, s_m);
    heldpose_on_figure(s_o, s_m, n, ITEM_STONE_SWORD, &p);
    figure_held_tool(s_p, s_m, n, &p);
    CHECK_EQ_INT(same(s_o, s_p, n), 1);
    figure_held_item(s_p, s_m, n, &p);
    CHECK_EQ_INT(same(s_o, s_p, n), 0); /* a sword is not held like an apple */
    n = held_build(ITEM_FISHING_ROD, p.t, s_m);
    heldpose_on_figure(s_o, s_m, n, ITEM_FISHING_ROD, &p);
    figure_held_tool(s_p, s_m, n, &p);
    CHECK_EQ_INT(same(s_o, s_p, n), 1);
    n = held_build(ITEM_APPLE, p.t, s_m);
    heldpose_on_figure(s_o, s_m, n, ITEM_APPLE, &p);
    figure_held_item(s_p, s_m, n, &p);
    CHECK_EQ_INT(same(s_o, s_p, n), 1); /* food keeps the small centred hold */
    n = held_build(BLOCK_STONE, p.t, s_m);
    heldpose_on_figure(s_o, s_m, n, BLOCK_STONE, &p);
    figure_held(s_p, s_m, n, &p);
    CHECK_EQ_INT(same(s_o, s_p, n), 1);
    CHECK_EQ_INT(heldpose_on_figure(s_o, s_m, 0, BLOCK_STONE, &p), 0);
    itemmodel_use_atlas(NULL);
}

void test_heldfig(void)
{
    test_tool_in_hand();
    test_dispatch();
}
