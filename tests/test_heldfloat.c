#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "held.h"
#include "heldpose.h"
#include "item.h"
#include "itemmodel.h"
#include "mat4.h"
#include "test.h"

/* The hold-5 group: a held tool's handle runs off the screen (nothing
 * floats), and its swing keeps the face readable and comes in towards the
 * crosshair. Projected through main.c's own projection. */

#define PI 3.14159265f

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static MeshVertex s_v[HELD_VERTS_MAX];

typedef struct {
    float x, y, w;
} P2;

static void proj(const Mat4 *place, float x, float y, float z, P2 *s)
{
    Mat4 pr, m;
    float p[4] = { x, y, z, 1.0f }, o[4];

    mat4_persp_tilt(&pr, 60.0f * PI / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);
    mat4_mul(&m, &pr, place);
    mat4_mul_vec4(&m, p, o);
    s->x = -o[1] / o[3];
    s->y = o[0] / o[3];
    s->w = o[3];
}

/* Every tool tile there is, one tool id for each (max of them): out[0..n). */
static int tool_ids(int *out, int max, int chop_only)
{
    int id, n = 0, k, tiles[64], seen, kd;

    for (id = ITEM_FIRST; id < ITEM_END; id++) {
        kd = heldpose_kind(id);
        if (!heldpose_is_tool(kd) || item_tile(id) < 0)
            continue;
        if (chop_only && kd != HOLD_PICKAXE && kd != HOLD_AXE && kd != HOLD_HOE)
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

/* The walk's sway at its corners: none, then each of the four. */
static void bob_at(Held *h, int b)
{
    h->bx = b == 0 ? 0.0f : (b & 1 ? HELD_BOB_X : -HELD_BOB_X);
    h->by = b == 0 ? 0.0f : (b & 2 ? HELD_BOB_Y : -HELD_BOB_Y);
}

static void held_u(Held *h, float u, int b)
{
    held_init(h);
    if (u > 0.0f)
        h->swing = HELD_SWING_TIME * (1.0f - u);
    bob_at(h, b);
}

/* The model's handle end, by the tile's diagonal. */
static int hilt_of(const MeshVertex *v, int n)
{
    int i, k = 0;

    for (i = 1; i < n; i++)
        if (v[i].x + v[i].y < v[k].x + v[k].y)
            k = i;
    return k;
}

/* Area of the projected quarter of the sprite's face that holds the head
 * (x, y both 0 .. 0.5 of the tile, on the model's middle plane). */
static float head_area(const Mat4 *pl)
{
    P2 a, b, c, d;
    float ar;

    proj(pl, 0.0f, 0.0f, 0.0f, &a);
    proj(pl, 0.5f, 0.0f, 0.0f, &b);
    proj(pl, 0.5f, 0.5f, 0.0f, &c);
    proj(pl, 0.0f, 0.5f, 0.0f, &d);
    ar = (a.x * b.y - b.x * a.y) + (b.x * c.y - c.x * b.y) + (c.x * d.y - d.x * c.y) + (d.x * a.y - a.x * d.y);
    return fabsf(ar) * 0.5f * 200.0f * 120.0f; /* pixels */
}

static int probe(void)
{
    return getenv("HELDPROBE") != NULL;
}

/* The handle's butt is never on the screen: past the bottom edge or the
 * right edge, resting, at the walk's every extreme, and at every 0.05 of
 * the swing; the whole model stays in front of the near plane, and none of
 * it comes within 20% of the screen's height of the crosshair. */
static void test_butt_off(void)
{
    int ids[64], n, i, b, f;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    n = tool_ids(ids, 64, 0);
    CHECK_EQ_INT(n >= 14, 1);
    for (i = 0; i < n; i++) {
        int m = held_build(ids[i], 0.5f, s_v), hl = hilt_of(s_v, m);
        int seen = 0, behind = 0, close = 0;
        float near = 1e9f, worst = 1e9f;

        for (b = 0; b < 5; b++)
            for (f = 0; f <= 20; f++) {
                Mat4 pl;
                Held h;
                P2 a;
                int k;
                float ex;

                held_u(&h, f / 20.0f, b);
                heldpose_place(&pl, heldpose_kind(ids[i]), &h);
                proj(&pl, s_v[hl].x, s_v[hl].y, s_v[hl].z, &a);
                seen += !(a.y < -1.0f || a.x > 1.0f);
                ex = a.y < -1.0f ? -1.0f - a.y : a.x - 1.0f;
                worst = ex < worst ? ex : worst;
                for (k = 0; k < m; k++) {
                    P2 c;
                    float dx, dy, dd;

                    proj(&pl, s_v[k].x, s_v[k].y, s_v[k].z, &c);
                    behind += !(c.w > 0.3f);
                    dx = c.x * 200.0f;
                    dy = c.y * 120.0f;
                    dd = sqrtf(dx * dx + dy * dy);
                    near = dd < near ? dd : near;
                    close += dd < 48.0f;
                }
            }
        if (probe())
            printf("PROBE kind %d: butt on screen %d times, least margin %.3f, nearest to crosshair %.1f px\n", i, seen, worst, near);
        CHECK_EQ_INT(seen, 0);
        CHECK_EQ_INT(behind, 0);
        CHECK_EQ_INT(close, 0);
    }
    itemmodel_use_atlas(NULL);
}

/* A pickaxe, axe or hoe's swing keeps its face readable (the head's face
 * never under 40% of its resting size) and strikes towards the crosshair
 * (the head nearer the screen's middle at the strike than at rest). */
static void test_swing_face(void)
{
    int ids[64], n, i, f;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    n = tool_ids(ids, 64, 1);
    CHECK_EQ_INT(n >= 6, 1);
    for (i = 0; i < n; i++) {
        int m = held_build(ids[i], 0.5f, s_v), tp = 0, k;
        Held h;
        Mat4 pl;
        P2 t0, t5;
        float a0, least = 1e9f, d0, d5;

        for (k = 1; k < m; k++)
            if (s_v[k].x + s_v[k].y > s_v[tp].x + s_v[tp].y)
                tp = k;
        held_u(&h, 0.0f, 0);
        heldpose_place(&pl, heldpose_kind(ids[i]), &h);
        a0 = head_area(&pl);
        proj(&pl, s_v[tp].x, s_v[tp].y, s_v[tp].z, &t0);
        for (f = 0; f <= 20; f++) {
            float r;

            held_u(&h, f / 20.0f, 0);
            heldpose_place(&pl, heldpose_kind(ids[i]), &h);
            r = head_area(&pl) / a0;
            least = r < least ? r : least;
        }
        held_u(&h, 0.5f, 0);
        heldpose_place(&pl, heldpose_kind(ids[i]), &h);
        proj(&pl, s_v[tp].x, s_v[tp].y, s_v[tp].z, &t5);
        d0 = hypotf(t0.x * 200.0f, t0.y * 120.0f);
        d5 = hypotf(t5.x * 200.0f, t5.y * 120.0f);
        if (probe())
            printf("PROBE swing %d: rest area %.0f px, least %.2f of it, head %.0f px from centre at rest, %.0f at strike\n", i, a0, least, d0, d5);
        CHECK_EQ_INT(least >= 0.40f, 1);
        CHECK_EQ_INT(d5 < d0 - 5.0f, 1);
    }
    itemmodel_use_atlas(NULL);
}

void test_heldfloat(void)
{
    test_butt_off();
    test_swing_face();
}
