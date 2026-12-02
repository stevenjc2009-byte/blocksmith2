#include <math.h>
#include <string.h>

#include "camera.h"
#include "mat4.h"
#include "test.h"
#include "view_cull.h"

/* OPT-1 (12-02): which chunks the camera can see (view_cull.h). Through
 * the game's own projection (game.c): boxes in front, behind, off to each
 * side, across a side's edge, above; looking straight up and straight down;
 * the eye inside a chunk. Then many random views and boxes: a box with any
 * point on screen is never skipped. */

#define PI_F 3.14159265f

static void view_mvp(Mat4 *mvp, float x, float y, float z, float yaw, float pitch)
{
    Mat4 proj, view;
    Camera cam;

    cam.x = x;
    cam.y = y;
    cam.z = z;
    cam.yaw = yaw;
    cam.pitch = pitch;
    mat4_persp_tilt(&proj, 60.0f * PI_F / 180.0f, 400.0f / 240.0f, 0.1f, 160.0f);
    camera_view(&view, &cam);
    mat4_mul(mvp, &proj, &view);
}

static bool box_seen(const Mat4 *mvp, float x0, float y0, float z0, float x1, float y1, float z1)
{
    const float lo[3] = { x0, y0, z0 }, hi[3] = { x1, y1, z1 };

    return view_cull_box_seen(mvp, lo, hi);
}

/* Is point p on screen through mvp (inside the clip box, a hair in)? */
static bool point_on_screen(const Mat4 *mvp, float x, float y, float z)
{
    const float p[4] = { x, y, z, 1.0f };
    float c[4], e;

    mat4_mul_vec4(mvp, p, c);
    e = c[3] * 1e-4f;
    return c[3] > 0.0f && c[0] > -c[3] + e && c[0] < c[3] - e && c[1] > -c[3] + e &&
           c[1] < c[3] - e && c[2] > -c[3] + e && c[2] < -e;
}

static uint32_t s_rng = 12345u;

static float rnd(float lo, float hi)
{
    s_rng = s_rng * 1664525u + 1013904223u;
    return lo + (hi - lo) * (float)(s_rng >> 8) / 16777216.0f;
}

/* Random views and boxes: whenever any of a box's 6x6x6 sample points is
 * on screen, the box must be seen. And the test must skip a fair share
 * (it is not "everything seen"). */
static void random_views(void)
{
    int t, a, b, c, missed = 0, culled = 0, tried = 3000;

    for (t = 0; t < tried; t++) {
        Mat4 mvp;
        float lo[3], hi[3];
        bool any = false;

        view_mvp(&mvp, rnd(-40, 40), rnd(0, 128), rnd(-40, 40), rnd(0, 2 * PI_F),
                 rnd(-CAMERA_PITCH_MAX, CAMERA_PITCH_MAX));
        for (a = 0; a < 3; a++) {
            lo[a] = rnd(-120, 120);
            hi[a] = lo[a] + rnd(0.5f, 40);
        }
        for (a = 0; a <= 5 && !any; a++)
            for (b = 0; b <= 5 && !any; b++)
                for (c = 0; c <= 5 && !any; c++)
                    any = point_on_screen(&mvp, lo[0] + (hi[0] - lo[0]) * (float)a / 5.0f,
                                          lo[1] + (hi[1] - lo[1]) * (float)b / 5.0f,
                                          lo[2] + (hi[2] - lo[2]) * (float)c / 5.0f);
        if (!view_cull_box_seen(&mvp, lo, hi)) {
            culled++;
            if (any)
                missed++;
        }
    }
    CHECK_EQ_INT(missed, 0);           /* never a box with a point on screen */
    CHECK_EQ_INT(culled > tried / 4, 1); /* and a real share skipped */
}

/* Random views and chunks near the eye: whenever a point up to 0.9 of a
 * block outside the chunk's cell (a plant leaning out of it) is on
 * screen, the chunk is seen (the margin). */
static void random_chunks(void)
{
    int t, a, b, c, missed = 0, tried = 4000;

    for (t = 0; t < tried; t++) {
        Mat4 mvp;
        int cx = (int)rnd(-6, 6), cz = (int)rnd(-6, 6);
        float lo[3], hi[3];
        bool any = false;

        view_mvp(&mvp, rnd(-60, 60), rnd(0, 128), rnd(-60, 60), rnd(0, 2 * PI_F),
                 rnd(-CAMERA_PITCH_MAX, CAMERA_PITCH_MAX));
        lo[0] = (float)(cx * CHUNK_SIZE) - 0.9f;
        lo[1] = -0.9f;
        lo[2] = (float)(cz * CHUNK_SIZE) - 0.9f;
        hi[0] = lo[0] + (float)CHUNK_SIZE + 1.8f;
        hi[1] = (float)WORLD_HEIGHT + 0.9f;
        hi[2] = lo[2] + (float)CHUNK_SIZE + 1.8f;
        for (a = 0; a <= 7 && !any; a++)
            for (b = 0; b <= 7 && !any; b++)
                for (c = 0; c <= 7 && !any; c++)
                    any = point_on_screen(&mvp, lo[0] + (hi[0] - lo[0]) * (float)a / 7.0f,
                                          lo[1] + (hi[1] - lo[1]) * (float)b / 7.0f,
                                          lo[2] + (hi[2] - lo[2]) * (float)c / 7.0f);
        if (any && !view_cull_chunk_seen(&mvp, cx, cz))
            missed++;
    }
    CHECK_EQ_INT(missed, 0);
}

/* OPT-20: the order. Every world slot (19 x 19, more than water's old
 * 256) under a flat view that shows them all, then the game's view from
 * above: nearest first never steps farther-then-nearer, ties keep the
 * list's order, farthest first is the other way, and both hold exactly the
 * chunks the one-chunk test sees. */
static float chunk_d2(const int at[2], float ex, float ez)
{
    float dx = ((float)at[0] + 0.5f) * (float)CHUNK_SIZE - ex;
    float dz = ((float)at[1] + 0.5f) * (float)CHUNK_SIZE - ez;

    return dx * dx + dz * dz;
}

static void check_order(const Mat4 *mvp, const int at[][2], int n, float ex, float ez)
{
    static int near[VIEW_CULL_MAX], far[VIEW_CULL_MAX];
    int k, m, seen = 0, bad_near = 0, bad_far = 0, bad_tie = 0, bad_seen = 0;

    for (k = 0; k < n; k++)
        seen += view_cull_chunk_seen(mvp, at[k][0], at[k][1]);
    m = view_cull_order(mvp, at, n, ex, ez, false, near);
    CHECK_EQ_INT(m, seen);
    CHECK_EQ_INT(view_cull_order(mvp, at, n, ex, ez, true, far), seen);
    for (k = 0; k < m; k++) {
        bad_seen += !view_cull_chunk_seen(mvp, at[near[k]][0], at[near[k]][1]);
        bad_seen += !view_cull_chunk_seen(mvp, at[far[k]][0], at[far[k]][1]);
        if (k == 0)
            continue;
        bad_near += chunk_d2(at[near[k - 1]], ex, ez) > chunk_d2(at[near[k]], ex, ez);
        bad_far += chunk_d2(at[far[k - 1]], ex, ez) < chunk_d2(at[far[k]], ex, ez);
        bad_tie += chunk_d2(at[near[k - 1]], ex, ez) == chunk_d2(at[near[k]], ex, ez) &&
                   near[k - 1] > near[k];
        bad_tie += chunk_d2(at[far[k - 1]], ex, ez) == chunk_d2(at[far[k]], ex, ez) &&
                   far[k - 1] > far[k];
    }
    CHECK_EQ_INT(bad_seen, 0);
    CHECK_EQ_INT(bad_near, 0);
    CHECK_EQ_INT(bad_far, 0);
    CHECK_EQ_INT(bad_tie, 0);
}

static void view_order(void)
{
    static int at[VIEW_CULL_MAX][2], s_order[VIEW_CULL_MAX];
    Mat4 flat;
    int i, j, n = 0;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            at[n][0] = i - WORLD_SLOTS / 2;
            at[n][1] = j - WORLD_SLOTS / 2;
            n++;
        }
    /* Flat: x and z over 400 blocks either way, depth a constant half. */
    memset(&flat, 0, sizeof flat);
    flat.m[0][0] = 1.0f / 400.0f;
    flat.m[1][2] = 1.0f / 400.0f;
    flat.m[2][3] = -0.5f;
    flat.m[3][3] = 1.0f;
    CHECK_EQ_INT(view_cull_order(&flat, (const int (*)[2])at, n, 3.0f, 5.0f, false, s_order), n);
    check_order(&flat, (const int (*)[2])at, n, 3.0f, 5.0f);
    check_order(&flat, (const int (*)[2])at, n, 8.0f, 8.0f); /* a chunk's centre: many ties */
    view_mvp(&flat, 8.0f, 120.0f, 8.0f, 0.7f, -0.6f);
    check_order(&flat, (const int (*)[2])at, n, 8.0f, 8.0f);
}

void test_view_cull(void)
{
    static const int at[5][2] = { { 0, -3 }, { 0, 3 }, { -6, -1 }, { 5, -1 }, { -2, -2 } };
    Mat4 mvp;
    int seen[5], n, k;
    float yaw;

    /* Standing in chunk (0, 0) at y 70, facing north (-z), level. */
    view_mvp(&mvp, 8.0f, 70.0f, 8.0f, 0.0f, 0.0f);
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, -3), 1);  /* in front */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 3), 0);   /* behind */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 1), 0);   /* just behind */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, -6, -1), 0); /* far left */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 5, -1), 0);  /* far right */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, -2, -2), 1); /* across the left edge */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 2, -2), 1);  /* across the right edge */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, -12), 0); /* past the far end (160) */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 0), 1);   /* the eye's own */
    /* Nearer than the near plane (0.1): the GPU would clip it, skipped;
     * just past it, seen. */
    CHECK_EQ_INT(box_seen(&mvp, 7.99f, 69.99f, 7.95f, 8.01f, 70.01f, 7.98f), 0);
    CHECK_EQ_INT(box_seen(&mvp, 7.99f, 69.99f, 7.7f, 8.01f, 70.01f, 7.8f), 1);
    /* The left edge itself: a thin box just inside it is seen, just
     * outside not (the edge runs at 43.9 degrees off north). */
    CHECK_EQ_INT(box_seen(&mvp, 8.0f - 38.0f, 69.0f, -32.0f, 8.0f - 37.0f, 71.0f, -31.0f), 1);
    CHECK_EQ_INT(box_seen(&mvp, 8.0f - 50.0f, 69.0f, -32.0f, 8.0f - 49.0f, 71.0f, -31.0f), 0);
    /* High over the view, looking level: not seen; looking straight up: seen. */
    CHECK_EQ_INT(box_seen(&mvp, 0.0f, 200.0f, -10.0f, 16.0f, 210.0f, 6.0f), 0);
    view_mvp(&mvp, 8.0f, 70.0f, 8.0f, 0.0f, CAMERA_PITCH_MAX);
    CHECK_EQ_INT(box_seen(&mvp, 0.0f, 200.0f, -10.0f, 16.0f, 210.0f, 6.0f), 1);
    CHECK_EQ_INT(box_seen(&mvp, 0.0f, 20.0f, -10.0f, 16.0f, 30.0f, 6.0f), 0); /* below */
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 0), 1);
    /* Straight down: the ground under the eye, not a box far off level. */
    view_mvp(&mvp, 8.0f, 70.0f, 8.0f, 1.0f, -CAMERA_PITCH_MAX);
    CHECK_EQ_INT(box_seen(&mvp, 0.0f, 10.0f, 0.0f, 16.0f, 20.0f, 16.0f), 1);
    CHECK_EQ_INT(box_seen(&mvp, 100.0f, 60.0f, 0.0f, 110.0f, 80.0f, 10.0f), 0);
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 0), 1);
    CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 6, 0), 0);
    /* Inside a chunk: seen whichever way the eye looks. */
    for (yaw = 0.0f; yaw < 2 * PI_F; yaw += 0.5f) {
        view_mvp(&mvp, 3.0f, 40.0f, 13.0f, yaw, 0.0f);
        CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 0), 1);
        view_mvp(&mvp, 3.0f, 40.0f, 13.0f, yaw, -CAMERA_PITCH_MAX);
        CHECK_EQ_INT(view_cull_chunk_seen(&mvp, 0, 0), 1);
    }
    /* A list: the seen ones, nearest first (OPT-20). */
    view_mvp(&mvp, 8.0f, 70.0f, 8.0f, 0.0f, 0.0f);
    n = view_cull_order(&mvp, at, 5, 8.0f, 8.0f, false, seen);
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(seen[0], 4); /* (-2, -2): 45 off, before (0, -3): 48 */
    CHECK_EQ_INT(seen[1], 0);
    for (k = 0; k < n; k++) /* each matches the one-chunk test */
        CHECK_EQ_INT(view_cull_chunk_seen(&mvp, at[seen[k]][0], at[seen[k]][1]), 1);
    n = view_cull_order(&mvp, at, 5, 8.0f, 8.0f, true, seen); /* water: farthest first */
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(seen[0], 0);
    CHECK_EQ_INT(seen[1], 4);
    view_order();
    random_views();
    random_chunks();
}
