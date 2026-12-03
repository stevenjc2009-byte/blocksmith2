#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "figure.h"
#include "held.h"
#include "heldpose.h"
#include "item.h"
#include "itemmodel.h"
#include "test.h"

#define PI 3.14159265f

/* Where the hand's origin is, view space, for kind with h. */
static void origin(int kind, const Held *h, float o[3])
{
    Mat4 m;
    const float p[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    float r[4];

    heldpose_place(&m, kind, h);
    mat4_mul_vec4(&m, p, r);
    o[0] = r[0];
    o[1] = r[1];
    o[2] = r[2];
}

/* Slot changes: the hand drops out of sight, the id is swapped at the
 * bottom (never before), and it comes back up. */
static void test_slot_change(void)
{
    Held h;
    int f, early = 0, swapped_at = -1, odd = 0;
    float most = 0.0f, at_swap = 0.0f;

    held_init(&h);
    held_want(&h, ITEM_STONE_PICKAXE);
    CHECK_EQ_INT(held_shown(&h), ITEM_STONE_PICKAXE); /* the first is shown at once */
    CHECK_NEAR(held_lower(&h), 0.0, 0.0);
    held_want(&h, ITEM_STONE_PICKAXE);
    CHECK_NEAR(held_lower(&h), 0.0, 0.0); /* the same id: nothing happens */
    held_want(&h, BLOCK_STONE);
    CHECK_EQ_INT(held_shown(&h), ITEM_STONE_PICKAXE); /* not swapped yet */
    for (f = 1; f <= 12; f++) {
        float lo;

        held_step(&h, 1.0f / 30.0f);
        lo = held_lower(&h);
        most = lo > most ? lo : most;
        if (held_shown(&h) == BLOCK_STONE && swapped_at < 0) {
            swapped_at = f;
            at_swap = lo;
        }
        odd += held_shown(&h) != ITEM_STONE_PICKAXE && held_shown(&h) != BLOCK_STONE;
        early += swapped_at < 0 && f < 2 && lo > 0.99f;
    }
    CHECK_EQ_INT(odd, 0);
    CHECK_EQ_INT(most > 0.95f, 1);                 /* right down at the bottom */
    CHECK_EQ_INT(swapped_at > 1 && swapped_at < 6, 1);
    CHECK_EQ_INT(at_swap > 0.85f, 1);              /* swapped while out of sight */
    CHECK_EQ_INT(held_shown(&h), BLOCK_STONE);
    CHECK_NEAR(held_lower(&h), 0.0, 0.0001);       /* and back up */
    CHECK_EQ_INT(early, 0);

    /* A new id on the way up goes down again and ends on the newest. */
    held_want(&h, ITEM_STONE_SWORD);
    for (f = 0; f < 5; f++)
        held_step(&h, 1.0f / 30.0f);
    held_want(&h, ITEM_STONE_AXE);
    for (f = 0; f < 3; f++)
        held_step(&h, 1.0f / 30.0f);
    CHECK_EQ_INT(held_shown(&h), ITEM_STONE_SWORD); /* already swapped; the axe waits for the next drop */
    CHECK_EQ_INT(held_lower(&h) > 0.0f, 1);         /* going down again */
    for (f = 0; f < 30; f++)
        held_step(&h, 1.0f / 30.0f);
    CHECK_EQ_INT(held_shown(&h), ITEM_STONE_AXE);
    CHECK_NEAR(held_lower(&h), 0.0, 0.0001);
}

/* The drop is down (y falls, by nearly the hand's height) for a tool and a block. */
static void test_drop(void)
{
    int kinds[3] = { HOLD_BLOCK, HOLD_PICKAXE, HOLD_ITEM }, i;

    for (i = 0; i < 3; i++) {
        Held h;
        float up[3], down[3];

        held_init(&h);
        held_want(&h, ITEM_STONE_PICKAXE);
        origin(kinds[i], &h, up);
        held_want(&h, BLOCK_STONE);
        held_step(&h, HELD_SWITCH_TIME * 0.5f);
        origin(kinds[i], &h, down);
        CHECK_EQ_INT(down[1] < up[1] - 0.7f, 1);
        CHECK_NEAR(down[0], up[0], 0.001); /* straight down, not sideways */
        CHECK_NEAR(down[2], up[2], 0.001);
        held_step(&h, HELD_SWITCH_TIME);
        origin(kinds[i], &h, down);
        CHECK_NEAR(down[1], up[1], 0.001); /* back where it was */
    }
}

/* Walking: the hand sways a little, in step with the legs; standing still it is where it was. */
static void test_bob(void)
{
    int kinds[3] = { HOLD_BLOCK, HOLD_PICKAXE, HOLD_ITEM }, i, f;
    FigureWalk w;
    Held h;
    float rest[3], o[3], prev[3] = { 0, 0, 0 }, wide = 0.0f, step = 0.0f;

    for (i = 0; i < 3; i++) {
        held_init(&h);
        origin(kinds[i], &h, rest);
        held_bob(&h, 1.2f, 0.0f);
        origin(kinds[i], &h, o);
        CHECK_NEAR(o[0], rest[0], 0.0);
        CHECK_NEAR(o[1], rest[1], 0.0); /* no walk, no sway */
        held_bob(&h, PI * 0.5f, 1.0f);
        origin(kinds[i], &h, o);
        CHECK_EQ_INT(o[0] > rest[0] + 0.01f, 1); /* a quarter on: to the right ... */
        CHECK_EQ_INT(o[0] < rest[0] + 0.05f, 1);
        CHECK_NEAR(o[1], rest[1], 0.001);
        held_bob(&h, PI * 0.25f, 1.0f);
        origin(kinds[i], &h, o);
        CHECK_EQ_INT(o[1] > rest[1] + 0.015f, 1); /* ... an eighth on: up */
        CHECK_EQ_INT(o[1] < rest[1] + 0.06f, 1);
        held_bob(&h, PI * 0.25f, 0.5f);
        origin(kinds[i], &h, o);
        CHECK_EQ_INT(o[1] > rest[1] + 0.007f && o[1] < rest[1] + 0.02f, 1); /* half the walk, half the sway */
    }
    held_init(&h);
    origin(HOLD_PICKAXE, &h, rest);
    figure_walk_init(&w);
    for (f = 0; f < 150; f++) { /* 60 frames at 4 blocks a second, then stand */
        figure_walk(&w, f < 60 ? 4.0f / 30.0f : 0.0f, 1.0f / 30.0f, false);
        held_bob(&h, w.phase, w.amp);
        origin(HOLD_PICKAXE, &h, o);
        if (f > 0 && f < 60)
            step = fmaxf(step, hypotf(o[0] - prev[0], o[1] - prev[1]));
        if (f < 60) {
            wide = fmaxf(wide, hypotf(o[0] - rest[0], o[1] - rest[1]));
        }
        prev[0] = o[0];
        prev[1] = o[1];
    }
    CHECK_EQ_INT(wide > 0.02f && wide < 0.05f, 1); /* it sways, a little */
    CHECK_EQ_INT(step < 0.04f, 1);                 /* smooth at 30 fps: no jumps */
    CHECK_NEAR(o[0], rest[0], 0.0005);              /* standing, it settles */
    CHECK_NEAR(o[1], rest[1], 0.0005);
}

/* The working side of an axe and of a hoe, at rest, is on the crosshair's
 * side of the handle: the head's middle is left of the handle's line. */
static void test_blade_side(void)
{
    static const int k_ids[4] = { ITEM_WOOD_AXE, ITEM_STONE_AXE, ITEM_WOOD_HOE, ITEM_STONE_HOE };
    static uint32_t atlas[BLOCKTEX_TEXELS];
    static MeshVertex v[HELD_VERTS_MAX];
    int i, j, n, heads;

    blocktex_build(atlas);
    itemmodel_use_atlas(atlas);
    for (i = 0; i < 4; i++) {
        float side = 0.0f;
        Mat4 m;
        Held h;

        held_init(&h);
        n = held_build(k_ids[i], 0.5f, v);
        heldpose_place(&m, heldpose_kind(k_ids[i]), &h);
        for (j = 0, heads = 0; j < n; j++) {
            float mid = (v[j].x + v[j].y) * 0.5f;
            const float at[4] = { v[j].x, v[j].y, 0.0f, 1.0f }, on[4] = { mid, mid, 0.0f, 1.0f };
            float a[4], b[4];

            if (mid < 0.1f) /* the handle's half of the tile */
                continue;
            mat4_mul_vec4(&m, at, a);
            mat4_mul_vec4(&m, on, b);
            side += a[0] - b[0];
            heads++;
        }
        CHECK_EQ_INT(heads > 0, 1);
        CHECK_EQ_INT(side / (float)(heads > 0 ? heads : 1) < -0.01f, 1);
    }
    itemmodel_use_atlas(NULL);
}

/* On a figure (facing -z) the same: the blade is on the front side of the
 * handle, the head's middle forward of where the handle's line passes. */
static void test_blade_front(void)
{
    static const int k_ids[4] = { ITEM_WOOD_AXE, ITEM_STONE_AXE, ITEM_WOOD_HOE, ITEM_STONE_HOE };
    static uint32_t atlas[BLOCKTEX_TEXELS];
    static MeshVertex v[HELD_VERTS_MAX], o[HELD_VERTS_MAX], l[HELD_VERTS_MAX];
    int i, j, n, heads;

    blocktex_build(atlas);
    itemmodel_use_atlas(atlas);
    for (i = 0; i < 4; i++) {
        FigurePose p;
        float front = 0.0f;

        memset(&p, 0, sizeof p);
        n = held_build(k_ids[i], 0.5f, v);
        CHECK_EQ_INT(heldpose_on_figure(o, v, n, k_ids[i], &p), n);
        for (j = 0; j < n; j++) { /* the same points moved onto the handle's line */
            l[j] = v[j];
            l[j].x = l[j].y = (v[j].x + v[j].y) * 0.5f;
        }
        heldpose_on_figure(l, l, n, k_ids[i], &p);
        for (j = 0, heads = 0; j < n; j++)
            if (v[j].x + v[j].y >= 0.2f) {
                front += l[j].z - o[j].z;
                heads++;
            }
        CHECK_EQ_INT(heads > 0, 1);
        CHECK_EQ_INT(front / (float)(heads > 0 ? heads : 1) > 0.01f, 1);
    }
    itemmodel_use_atlas(NULL);
}

void test_heldmove(void)
{
    test_slot_change();
    test_drop();
    test_bob();
    test_blade_side();
    test_blade_front();
}
