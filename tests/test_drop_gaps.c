#include <math.h>
#include <string.h>

#include "bag.h"
#include "block.h"
#include "dropped.h"
#include "font.h"
#include "hotbar.h"
#include "item.h"
#include "test.h"

/* Rules of dropped.c and hotbar.c that the first tests of row 5-05 left
 * unpinned: a drop picked up whole is gone, torch lights are worked out
 * round and round and again when a drop moves, a torch drop glows in the
 * dark and a stone one does not, a block's copy turns as it ages, an
 * item's picture faces the camera from any side, and a count of 10 or more
 * draws both its digits. */

static World s_w;

static void floor_world(void)
{
    int x, z;

    test_world_cleared(&s_w);
    for (z = -3; z <= 3; z++)
        for (x = -3; x <= 3; x++)
            world_set(&s_w, x, 10, z, BLOCK_STONE);
}

static DroppedItem *still(Dropped *d, float x, float y, float z, int id, int n)
{
    dropped_init(d);
    dropped_pop(d, x, y, z, id, n);
    d->d[0].vx = d->d[0].vy = d->d[0].vz = 0.0f;
    return &d->d[0];
}

/* A drop taken whole goes. */
static void test_pickup_empties(void)
{
    Dropped d;
    Hotbar hb;
    Bag bag;

    hotbar_init(&hb);
    bag_init(&bag);
    item_lose_all(&hb, &bag);
    still(&d, 0.5f, 11.0f, 0.5f, BLOCK_DIRT, 3)->age = 1.0f;
    CHECK_EQ_INT(dropped_pickup(&d, &hb, &bag, 0.5f, 11.0f, 0.5f), 3);
    CHECK_EQ_INT(d.d[0].live, 0);
    CHECK_EQ_INT(dropped_live(&d), 0);
    CHECK_EQ_INT(dropped_pickup(&d, &hb, &bag, 0.5f, 11.0f, 0.5f), 0); /* nothing to take twice */
    CHECK_EQ_INT(hb.count[0], 3);
}

/* How many of drops first..last had their torch light worked out in the
 * last step. */
static int lit_now(const Dropped *d, int first, int last)
{
    int k, n = 0;

    for (k = first; k <= last; k++)
        n += d->d[k].live && d->d[k].lit_edits == s_w.torch_edits && d->d[k].lit_age == 0.0f;
    return n;
}

/* Every drop stale every step (a torch placed between each): the four a
 * step go round, and the next step starts after the last one lit. */
static void test_relight_goes_round(void)
{
    Dropped d;
    int k, step;

    floor_world();
    dropped_init(&d);
    for (k = 0; k < 10; k++) {
        dropped_pop(&d, (float)k * 2.0f - 9.5f, 20.0f, 0.5f, BLOCK_STONE, 1);
        d.d[k].vx = d.d[k].vy = d.d[k].vz = 0.0f;
    }
    for (step = 0; step < 3; step++) {
        s_w.torch_edits++; /* every light is out of date again */
        dropped_step(&d, &s_w, 1.0f / 30.0f);
        if (step == 0)
            CHECK_EQ_INT(lit_now(&d, 0, 3), DROPPED_LIGHTS_A_STEP);
        if (step == 1) { /* the second four, not the first four again */
            CHECK_EQ_INT(lit_now(&d, 4, 7), DROPPED_LIGHTS_A_STEP);
            CHECK_EQ_INT(lit_now(&d, 0, 3) + lit_now(&d, 8, 9), 0);
        }
        if (step == 2) { /* the last two, then round to the start */
            CHECK_EQ_INT(lit_now(&d, 8, 9), 2);
            CHECK_EQ_INT(lit_now(&d, 0, 1), 2);
            CHECK_EQ_INT(lit_now(&d, 2, 7), 0);
        }
    }
}

/* A drop that goes to another cell has its light worked out again there,
 * with nothing else (no torch put down, no time passed) to prompt it. */
static void test_relight_on_move(void)
{
    Dropped d;
    DroppedItem *p;

    floor_world();
    world_set(&s_w, -6, 20, 0, BLOCK_TORCH);
    p = still(&d, -20.5f, 20.0f, 0.5f, BLOCK_STONE, 1);
    dropped_step(&d, &s_w, 1.0f / 30.0f);
    CHECK_NEAR(p->t, 0.0f, 1e-6); /* far from the torch: dark */
    CHECK_EQ_INT(p->lit_at[0], -21);
    p->x = -5.5f; /* carried into the torch's cell */
    p->y = 20.0f;
    p->z = 0.5f;
    p->vx = p->vy = p->vz = 0.0f;
    dropped_step(&d, &s_w, 1.0f / 30.0f);
    CHECK_EQ_INT(p->lit_at[0], -6);
    CHECK_EQ_INT(p->t > 0.5f, 1); /* in the torch's own cell: bright */
}

/* A stone drop in the dark is dark; a torch drop glows as meshed. */
static void test_torch_glows(void)
{
    static MeshVertex v[DROPPED_VERTS_MAX], ref[MESH_BLOCK_VERTS];
    Camera cam;
    Dropped d;
    int k, n, off = 0;

    memset(&cam, 0, sizeof cam);
    dropped_init(&d);
    dropped_pop(&d, 0.5f, 11.0f, 0.5f, BLOCK_STONE, 1);
    dropped_pop(&d, 5.5f, 11.0f, 0.5f, BLOCK_TORCH, 1);
    CHECK_EQ_INT(d.d[0].t < 0.0f && d.d[1].t < 0.0f, 1); /* both in the dark */
    n = dropped_build(&d, &cam, v);
    CHECK_EQ_INT(n, MESH_BLOCK_VERTS + MESH_TORCH_VERTS);
    CHECK_EQ_INT(mesh_block(ref, 0.0f, 0.0f, 0.0f, BLOCK_TORCH), MESH_TORCH_VERTS);
    CHECK_EQ_INT(ref[0].t > 0.0f, 1); /* a torch's own mesh glows */
    for (k = 0; k < MESH_BLOCK_VERTS; k++)
        off += v[k].t != 0.0f; /* the stone: dark */
    CHECK_EQ_INT(off, 0);
    for (k = 0; k < MESH_TORCH_VERTS; k++)
        off += v[MESH_BLOCK_VERTS + k].t != ref[k].t; /* the torch: as meshed */
    CHECK_EQ_INT(off, 0);
}

/* A block's copy at age a is the block turned a * DROPPED_SPIN about the
 * middle of its foot. */
static void test_copy_spins(void)
{
    static MeshVertex v[DROPPED_VERTS_MAX], ref[MESH_BLOCK_VERTS];
    Camera cam;
    Dropped d;
    DroppedItem *p;
    float a, c, s;
    int k, n, off = 0;

    memset(&cam, 0, sizeof cam);
    p = still(&d, 2.0f, 11.0f, 3.0f, BLOCK_DIRT, 1);
    p->age = 0.8f;
    a = 0.8f * DROPPED_SPIN; /* the first drop: phase 0 */
    c = cosf(a);
    s = sinf(a);
    n = dropped_build(&d, &cam, v);
    CHECK_EQ_INT(n, MESH_BLOCK_VERTS);
    mesh_block(ref, 0.0f, 0.0f, 0.0f, BLOCK_DIRT);
    for (k = 0; k < n; k++) {
        float lx = (ref[k].x - 0.5f) * DROPPED_SIZE, lz = (ref[k].z - 0.5f) * DROPPED_SIZE;

        off += fabsf(v[k].x - (2.0f + lx * c - lz * s)) > 1e-4f;
        off += fabsf(v[k].z - (3.0f + lx * s + lz * c)) > 1e-4f;
    }
    CHECK_EQ_INT(off, 0);
    CHECK_EQ_INT(fabsf(a) > 1.0f, 1); /* a real turn, not nearly none */
}

/* An item's picture is flat across the way the camera looks, whichever way
 * that is: no vertex is nearer or farther along it than the middle. */
static void test_item_faces_camera(void)
{
    static MeshVertex v[DROPPED_VERTS_MAX];
    static const float k_yaw[3] = { 1.0f, 2.2f, 4.0f };
    Camera cam;
    Dropped d;
    float f[3];
    int i, k, n, off = 0;

    for (i = 0; i < 3; i++) {
        memset(&cam, 0, sizeof cam);
        cam.yaw = k_yaw[i];
        cam.pitch = 0.0f; /* level: the picture stands upright */
        camera_forward(&cam, f);
        still(&d, 0.5f, 11.0f, 0.5f, ITEM_APPLE, 1);
        n = dropped_build(&d, &cam, v);
        CHECK_EQ_INT(n, MESH_FACE_VERTS);
        for (k = 0; k < n; k++) {
            float dx = v[k].x - 0.5f, dz = v[k].z - 0.5f;

            off += fabsf(dx * f[0] + dz * f[2]) > 1e-4f; /* flat across it */
            off += fabsf(sqrtf(dx * dx + dz * dz) - DROPPED_ITEM_SIZE * 0.5f) > 1e-4f; /* full width */
        }
    }
    CHECK_EQ_INT(off, 0);
}

#define BW 320
#define BH 240
static unsigned char s_got[BW * BH * 3], s_want[BW * BH * 3], s_blank[BW * BH * 3];

/* A count as hotbar.h says it draws it: white digits, scale 1, dark one
 * pixel to each side, up, down, and down and right, ending 3 pixels in from the slot's
 * right, a font's height up from 3 pixels over its bottom. */
static void test_count_both_digits(void)
{
    static const int k_count[] = { 10, 12, 37, 64 };
    static const char *const k_text[] = { "10", "12", "37", "64" };
    const int x0 = 100, y0 = 100;
    int i;

    memset(s_blank, 77, sizeof s_blank);
    for (i = 0; i < 4; i++) {
        int x = x0 + HOTBAR_PITCH - 3 - font_text_width(k_text[i], 1);
        int y = y0 + HOTBAR_PITCH - 3 - FONT_H;

        memset(s_got, 77, sizeof s_got);
        memset(s_want, 77, sizeof s_want);
        hotbar_count_draw_bgr8(s_got, BW, BH, x0, y0, k_count[i]);
        font_draw_bgr8(s_want, BW, BH, x - 1, y, k_text[i], 1, 0, 0, 0);
        font_draw_bgr8(s_want, BW, BH, x + 1, y, k_text[i], 1, 0, 0, 0);
        font_draw_bgr8(s_want, BW, BH, x, y - 1, k_text[i], 1, 0, 0, 0);
        font_draw_bgr8(s_want, BW, BH, x, y + 1, k_text[i], 1, 0, 0, 0);
        font_draw_bgr8(s_want, BW, BH, x + 1, y + 1, k_text[i], 1, 0, 0, 0);
        font_draw_bgr8(s_want, BW, BH, x, y, k_text[i], 1, 255, 255, 255);
        CHECK_EQ_INT(memcmp(s_got, s_want, sizeof s_got), 0);
        CHECK_EQ_INT(memcmp(s_got, s_blank, sizeof s_got) != 0, 1);
    }
}

void test_drop_gaps(void)
{
    test_pickup_empties();
    test_relight_goes_round();
    test_relight_on_move();
    test_torch_glows();
    test_copy_spins();
    test_item_faces_camera();
    test_count_both_digits();
}
