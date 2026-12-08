#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "held.h"
#include "heldpose.h"
#include "item.h"
#include "itemmodel.h"
#include "mat4.h"
#include "test.h"
#include "tool.h"

/* The hold- group: how the first-person hand holds tools and items (heldpose.h). */

#define PI 3.14159265f
#define TOL 1e-4

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static MeshVertex s_v[HELD_VERTS_MAX];

/* A point of the model, put through place and main.c's projection to the
 * screen: x to the right (-1 .. 1 across), y up, w the depth in front of
 * the eye. The 3DS picture lies on its side: clip y below 0 is the right. */
typedef struct {
    float x, y, w, vz;
} Scr;

static void to_screen(const Mat4 *place, const MeshVertex *v, Scr *s)
{
    Mat4 proj, m;
    float p[4] = { v->x, v->y, v->z, 1.0f }, o[4], w[4];

    mat4_persp_tilt(&proj, 60.0f * PI / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);
    mat4_mul(&m, &proj, place);
    mat4_mul_vec4(&m, p, o);
    mat4_mul_vec4(place, p, w);
    s->x = -o[1] / o[3];
    s->y = o[0] / o[3];
    s->w = o[3];
    s->vz = w[2];
}

/* The model's two ends, by the tile's diagonal: the handle is the corner
 * nearest the bottom left, the head the one nearest the top right. */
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

/* Every tool tile there is, one tool id for each: out[0..n). */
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

static void test_kinds(void)
{
    CHECK_EQ_INT(heldpose_kind(BLOCK_STONE), HOLD_BLOCK);
    CHECK_EQ_INT(heldpose_kind(BLOCK_AIR), HOLD_BLOCK);
    CHECK_EQ_INT(heldpose_kind(BLOCK_TORCH), HOLD_BLOCK);
    CHECK_EQ_INT(heldpose_kind(ITEM_WOOD_PICKAXE), HOLD_PICKAXE);
    CHECK_EQ_INT(heldpose_kind(ITEM_IRON_PICKAXE), HOLD_PICKAXE);
    CHECK_EQ_INT(heldpose_kind(ITEM_TOOL_UP1), HOLD_PICKAXE); /* upgraded: the wood pickaxe */
    CHECK_EQ_INT(heldpose_kind(ITEM_STONE_AXE), HOLD_AXE);
    CHECK_EQ_INT(heldpose_kind(ITEM_STONE_SHOVEL), HOLD_SHOVEL);
    CHECK_EQ_INT(heldpose_kind(ITEM_WOOD_HOE), HOLD_HOE);
    CHECK_EQ_INT(heldpose_kind(ITEM_STONE_SWORD), HOLD_SWORD);
    CHECK_EQ_INT(heldpose_kind(ITEM_FISHING_ROD), HOLD_ROD);
    CHECK_EQ_INT(heldpose_kind(ITEM_APPLE), HOLD_ITEM);
    CHECK_EQ_INT(heldpose_kind(ITEM_STICK), HOLD_ITEM);
    CHECK_EQ_INT(heldpose_kind(ITEM_DYE_WHITE), HOLD_ITEM);
    CHECK_EQ_INT(heldpose_kind(ITEM_BREAD), HOLD_ITEM);
    CHECK_EQ_INT(heldpose_kind(ITEM_WATER_BUCKET), HOLD_ITEM);
}

/* The screen is 400 x 240: x from -1 to 1 is 400 pixels, y 240. Every tool
 * is held by the handle at the lower right of the top screen: its handle
 * end lower and further right than its head end, the head nearer the
 * middle and further from the eye; the head on the screen and the whole
 * model well past the near plane (the handle runs off the bottom of the
 * screen: test_heldfloat.c); its sprite turned off the camera's axis. */
static void test_tool_rest(void)
{
    int ids[64], n, i, k, m;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    n = tool_ids(ids, 64);
    CHECK_EQ_INT(n >= 14, 1);
    for (i = 0; i < n; i++) {
        Mat4 pl;
        Held h;
        Scr a, b, c;
        int hilt, tip, off = 0;
        float nz;

        held_init(&h);
        m = held_build(ids[i], 0.5f, s_v);
        CHECK_EQ_INT(m > 12, 1);
        heldpose_place(&pl, heldpose_kind(ids[i]), &h);
        ends(s_v, m, &hilt, &tip);
        to_screen(&pl, &s_v[hilt], &a);
        to_screen(&pl, &s_v[tip], &b);
        CHECK_EQ_INT(a.x > b.x + 0.05f, 1);      /* handle end further right */
        CHECK_EQ_INT(a.y < b.y - 0.5f, 1);      /* and lower */
        CHECK_EQ_INT(fabsf(b.x) < fabsf(a.x), 1); /* the head nearer the middle */
        CHECK_EQ_INT(a.x > 0.25f && a.x < 0.9f, 1); /* the fist is at the right */
        CHECK_EQ_INT(a.y < -0.5f, 1);           /* and the lower part */
        CHECK_EQ_INT(b.vz < a.vz - 0.1f, 1);    /* head further from the eye (-z) */
        for (k = 0; k < m; k++) {
            to_screen(&pl, &s_v[k], &c);
            off += !(c.w > 0.3f);
        }
        CHECK_EQ_INT(off, 0);
        CHECK_EQ_INT(fabsf(b.x) < 0.98f && fabsf(b.y) < 0.98f, 1); /* the head is in view */
        { /* all of the head: nothing above the fist runs off the right edge */
            float far = -9.0f;

            for (k = 0; k < m; k++) {
                to_screen(&pl, &s_v[k], &c);
                if (c.y > -0.5f && c.x > far)
                    far = c.x;
            }
            CHECK_EQ_INT(far < 0.98f, 1);
            if (far >= 0.98f)
                printf("tool %d kind %d reaches x %.3f\n", ids[i], heldpose_kind(ids[i]), far);
        }
        /* The sprite's front normal, turned by the place, against the view axis. */
        nz = pl.m[2][2] / sqrtf(pl.m[0][2] * pl.m[0][2] + pl.m[1][2] * pl.m[1][2] + pl.m[2][2] * pl.m[2][2]);
        CHECK_EQ_INT(fabsf(nz) > 0.3f && fabsf(nz) < 0.93f, 1); /* slanted, not flat on */
        k = heldpose_kind(ids[i]); /* the back faces the eye; an axe's and a hoe's front (test_heldmove.c) */
        CHECK_EQ_INT(nz < 0.0f, k != HOLD_AXE && k != HOLD_HOE);
    }
    itemmodel_use_atlas(NULL);
}

/* Food and the like: smaller than a tool and in view; blocks unchanged. */
static void test_item_and_block(void)
{
    Mat4 pl, bl;
    Held h;
    Scr a;
    int m, k, off = 0, kind;
    float lo = 9, hi = -9, tlo = 9, thi = -9;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    held_init(&h);
    m = held_build(ITEM_APPLE, 0.5f, s_v);
    kind = heldpose_kind(ITEM_APPLE);
    heldpose_place(&pl, kind, &h);
    for (k = 0; k < m; k++) {
        to_screen(&pl, &s_v[k], &a);
        off += !(a.w > 0.3f && fabsf(a.x) < 0.98f && fabsf(a.y) < 0.98f);
        lo = a.y < lo ? a.y : lo;
        hi = a.y > hi ? a.y : hi;
        CHECK_EQ_INT(a.x > 0.0f, 1); /* at the right */
    }
    CHECK_EQ_INT(off, 0);
    m = held_build(ITEM_STONE_PICKAXE, 0.5f, s_v);
    heldpose_place(&pl, HOLD_PICKAXE, &h);
    for (k = 0; k < m; k++) {
        to_screen(&pl, &s_v[k], &a);
        tlo = a.y < tlo ? a.y : tlo;
        thi = a.y > thi ? a.y : thi;
    }
    CHECK_EQ_INT(hi - lo < 0.7f * (thi - tlo), 1); /* an item is smaller than a tool */
    held_place(&bl, &h);
    heldpose_place(&pl, HOLD_BLOCK, &h);
    CHECK_EQ_INT(memcmp(&pl, &bl, sizeof pl), 0);
    itemmodel_use_atlas(NULL);
}

/* A Held u (0 .. 1) of the way through its swing. */
static void held_at(Held *h, float u)
{
    held_init(h);
    if (u > 0.0f)
        h->swing = HELD_SWING_TIME * (1.0f - u);
}

/* Tool id's head end at phase u: screen x, y and view depth. */
static void tip_at(int id, float u, Scr *out)
{
    Mat4 pl;
    Held h;
    int hilt, tip, m = held_build(id, 0.5f, s_v);

    held_at(&h, u);
    heldpose_place(&pl, heldpose_kind(id), &h);
    ends(s_v, m, &hilt, &tip);
    to_screen(&pl, &s_v[tip], out);
}

/* Every swing of every tool keeps the head on the screen and the whole
 * model in front of the near plane, and starts and ends at rest. */
static void test_swing_inside(void)
{
    int ids[64], n, i, k, f, m;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    n = tool_ids(ids, 64);
    for (i = 0; i < n; i++) {
        int off = 0, loop = 0, hl, tp;
        Mat4 still, end;
        Held h;

        m = held_build(ids[i], 0.5f, s_v);
        ends(s_v, m, &hl, &tp);
        for (f = 0; f <= 32; f++) {
            Mat4 pl;

            held_at(&h, f / 32.0f);
            heldpose_place(&pl, heldpose_kind(ids[i]), &h);
            for (k = 0; k < m; k++) {
                Scr c;

                to_screen(&pl, &s_v[k], &c);
                off += !(c.w > 0.3f);
                if (k == tp)
                    off += !(fabsf(c.x) < 0.98f && fabsf(c.y) < 0.98f);
            }
        }
        CHECK_EQ_INT(off, 0);
        held_at(&h, 0.0f);
        heldpose_place(&still, heldpose_kind(ids[i]), &h);
        held_at(&h, 0.99999f);
        heldpose_place(&end, heldpose_kind(ids[i]), &h);
        for (k = 0; k < 16; k++)
            loop += fabsf(still.m[k / 4][k % 4] - end.m[k / 4][k % 4]) > 0.002f;
        CHECK_EQ_INT(loop, 0); /* the end of a swing is its start: no jump at the loop */
    }
    itemmodel_use_atlas(NULL);
}

/* Each kind swings its own way. */
static void test_swing_ways(void)
{
    static const int k_pick[3] = { ITEM_STONE_PICKAXE, ITEM_STONE_AXE, ITEM_STONE_HOE };
    Scr r, a, b, c;
    float x0, x1, z0, z1, u;
    int i, back;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    for (i = 0; i < 3; i++) { /* a chop: out to the right first, then down, in and forward */
        tip_at(k_pick[i], 0.0f, &r);
        for (u = 0.05f, back = 0; u < 0.4f; u += 0.05f) {
            tip_at(k_pick[i], u, &a);
            back |= a.x > r.x + 0.04f;
        }
        CHECK_EQ_INT(back, 1);
        tip_at(k_pick[i], 0.55f, &b);
        CHECK_EQ_INT(b.x < r.x - 0.15f, 1);
        CHECK_EQ_INT(b.y < r.y - 0.05f, 1);
        CHECK_EQ_INT(b.vz < r.vz - 0.12f, 1);
    }
    /* A sword slashes across: a little right, then to the left. */
    tip_at(ITEM_STONE_SWORD, 0.0f, &r);
    x0 = x1 = r.x;
    for (u = 0.05f; u <= 1.0f; u += 0.05f) {
        tip_at(ITEM_STONE_SWORD, u, &a);
        x0 = a.x < x0 ? a.x : x0;
        x1 = a.x > x1 ? a.x : x1;
    }
    CHECK_EQ_INT(x1 > r.x + 0.04f, 1);
    CHECK_EQ_INT(x0 < r.x - 0.07f, 1);
    CHECK_EQ_INT(x1 - x0 > 0.12f, 1);
    /* A shovel scoops: forward, then drawn back past where it began. */
    tip_at(ITEM_STONE_SHOVEL, 0.0f, &r);
    tip_at(ITEM_STONE_SHOVEL, 0.25f, &a);
    tip_at(ITEM_STONE_SHOVEL, 0.75f, &b);
    CHECK_EQ_INT(a.vz < r.vz - 0.2f, 1);
    CHECK_EQ_INT(b.vz > r.vz + 0.2f, 1);
    /* A rod flicks: back a little, then forward. */
    tip_at(ITEM_FISHING_ROD, 0.0f, &r);
    tip_at(ITEM_FISHING_ROD, 0.15f, &a);
    tip_at(ITEM_FISHING_ROD, 0.55f, &b);
    CHECK_EQ_INT(a.vz > r.vz + 0.05f, 1);
    CHECK_EQ_INT(b.vz < r.vz - 0.15f, 1);
    /* No two kinds swing alike: where the head is halfway through. */
    tip_at(ITEM_STONE_PICKAXE, 0.5f, &a);
    tip_at(ITEM_STONE_SWORD, 0.5f, &b);
    tip_at(ITEM_STONE_SHOVEL, 0.5f, &c);
    z0 = fabsf(a.x - b.x) + fabsf(a.y - b.y) + fabsf(a.vz - b.vz);
    z1 = fabsf(a.x - c.x) + fabsf(a.y - c.y) + fabsf(a.vz - c.vz);
    CHECK_EQ_INT(z0 > 0.2f && z1 > 0.2f, 1);
    itemmodel_use_atlas(NULL);
}

/* Digging: R held, swings run on and on at 30 frames a second; the head's
 * step from one frame to the next never spikes (no jump at the loop point),
 * and the time a step ran past a swing's end carries into the next. */
static void test_dig_loop(void)
{
    const int ids[3] = { ITEM_STONE_PICKAXE, ITEM_STONE_SWORD, ITEM_STONE_SHOVEL };
    float d[121];
    int j, f, spike, rest;
    Held h;

    blocktex_build(s_atlas);
    itemmodel_use_atlas(s_atlas);
    for (j = 0; j < 3; j++) {
        Scr prev, now;
        int hilt, tip, m = held_build(ids[j], 0.5f, s_v);
        float most = 0.0f;

        held_init(&h);
        ends(s_v, m, &hilt, &tip);
        spike = rest = 0;
        for (f = 0; f <= 120; f++) {
            Mat4 pl;

            held_dig(&h);
            held_step(&h, 1.0f / 30.0f);
            rest += held_phase(&h) == 0.0f; /* never a frame at rest while R is held */
            heldpose_place(&pl, heldpose_kind(ids[j]), &h);
            to_screen(&pl, &s_v[tip], &now);
            d[f] = f ? hypotf(hypotf(now.x - prev.x, now.y - prev.y), now.vz - prev.vz) : 0.0f;
            most = d[f] > most ? d[f] : most;
            prev = now;
        }
        for (f = 2; f < 120; f++) {
            float nb = d[f - 1] > d[f + 1] ? d[f - 1] : d[f + 1];

            spike += d[f] > 1.8f * nb + 0.2f; /* a chop's strike is quick: only a jump beyond it counts */
        }
        CHECK_EQ_INT(spike, 0);
        CHECK_EQ_INT(rest, 0);
        CHECK_EQ_INT(most > 0.05f && most < 0.8f, 1); /* it does move, and smoothly */
    }
    /* The overshoot is carried: stop 0.01 s past the end, the next swing begins 0.01 s in. */
    held_init(&h);
    held_swing(&h);
    held_step(&h, HELD_SWING_TIME + 0.01f);
    CHECK_NEAR(h.swing, 0.0, 0.0);
    held_dig(&h);
    CHECK_NEAR(h.swing, HELD_SWING_TIME - 0.01f, TOL);
    held_step(&h, 0.05f); /* a swing going is left alone */
    held_dig(&h);
    CHECK_NEAR(h.swing, HELD_SWING_TIME - 0.06f, TOL);
    held_init(&h); /* nothing to carry from a rest */
    held_dig(&h);
    CHECK_NEAR(h.swing, HELD_SWING_TIME, TOL);
    itemmodel_use_atlas(NULL);
}

void test_heldpose(void)
{
    test_kinds();
    test_tool_rest();
    test_item_and_block();
    test_swing_inside();
    test_swing_ways();
    test_dig_loop();
}
