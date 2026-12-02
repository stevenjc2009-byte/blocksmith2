#include <math.h>
#include <string.h>

#include "crosshair_mesh.h"
#include "framebuffer.h"
#include "test.h"

/* OPT-6 (12-02): the GPU's crosshair (crosshair_mesh.h) covers the very
 * pixels the CPU's did (fb_crosshair_bgr8()), in the same black and white.
 * Its corners go through its mvp to clip space and the top screen's
 * viewport (gpu_state.c: 240 across clip x, 400 along clip y), and each
 * of the render buffer's pixels whose centre a triangle covers takes its
 * colour, in drawing order; mat4.h says how the buffer stands on the
 * screen (screen y up is buffer x, screen x left to right is buffer y
 * 400 down to 0). */

#define SW CROSSHAIR_SCREEN_W
#define SH CROSSHAIR_SCREEN_H

static unsigned char s_cpu[SW * SH * 3], s_gpu[SW * SH * 3];

static float side(const float a[2], const float b[2], float px, float py)
{
    return (b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0]);
}

/* Triangle t's covered pixel centres into s_gpu. */
static void fill(const float p[][2], const MeshVertex *v, int t)
{
    const float *a = p[3 * t], *b = p[3 * t + 1], *c = p[3 * t + 2];
    unsigned char g = (unsigned char)(v[3 * t].r * 255.0f + 0.5f);
    int i, j;

    for (i = 0; i < 240; i++)
        for (j = 0; j < 400; j++) {
            float x = (float)i + 0.5f, y = (float)j + 0.5f;
            float s0 = side(a, b, x, y), s1 = side(b, c, x, y), s2 = side(c, a, x, y);

            if ((s0 > 0 && s1 > 0 && s2 > 0) || (s0 < 0 && s1 < 0 && s2 < 0))
                fb_put_bgr8(s_gpu, SW, SH, SW - 1 - j, SH - 1 - i, g, g, g);
        }
}

void test_crosshair_mesh(void)
{
    static float p[CROSSHAIR_VERTS][2];
    MeshVertex v[CROSSHAIR_VERTS];
    Mat4 m;
    int k, depth_ok = 0, flat = 0, white = 0, black = 0;

    crosshair_mesh(v, 0.25f, 0.75f);
    crosshair_mvp(&m);
    for (k = 0; k < CROSSHAIR_VERTS; k++) {
        const float q[4] = { v[k].x, v[k].y, v[k].z, 1.0f };
        float c[4];

        mat4_mul_vec4(&m, q, c);
        depth_ok += c[3] == 1.0f && c[2] >= -1.0f && c[2] <= 0.0f;
        flat += v[k].u == 0.25f && v[k].v == 0.75f && v[k].t == 0.0f && v[k].r == v[k].g &&
                v[k].g == v[k].b;
        white += v[k].r == 1.0f;
        black += v[k].r == 0.0f;
        p[k][0] = (c[0] / c[3] + 1.0f) * 120.0f; /* the viewport (gpu_state_viewport()) */
        p[k][1] = (c[1] / c[3] + 1.0f) * 200.0f;
    }
    CHECK_EQ_INT(depth_ok, CROSSHAIR_VERTS);
    CHECK_EQ_INT(flat, CROSSHAIR_VERTS);
    CHECK_EQ_INT(white, CROSSHAIR_VERTS / 2);
    CHECK_EQ_INT(black, CROSSHAIR_VERTS / 2);
    /* Each rectangle both ways round, so face culling keeps one of them
     * whichever way the GPU counts front: in each rectangle's 4 triangles,
     * 2 turn each way. */
    for (k = 0; k < CROSSHAIR_RECTS; k++) {
        int t, cw = 0, ccw = 0;

        for (t = 4 * k; t < 4 * k + 4; t++) {
            float a = side(p[3 * t], p[3 * t + 1], p[3 * t + 2][0], p[3 * t + 2][1]);

            cw += a < 0.0f;
            ccw += a > 0.0f;
        }
        CHECK_EQ_INT(cw, 2);
        CHECK_EQ_INT(ccw, 2);
    }

    memset(s_cpu, 7, sizeof s_cpu);
    memset(s_gpu, 7, sizeof s_gpu);
    fb_crosshair_bgr8(s_cpu, SW, SH);
    for (k = 0; k < CROSSHAIR_VERTS / 3; k++)
        fill((const float (*)[2])p, v, k);
    CHECK_EQ_INT(memcmp(s_cpu, s_gpu, sizeof s_cpu), 0); /* pixel for pixel */
    /* And it is a crosshair (the comparison is not of two blanks): white
     * at the middle, black on its edge, the rest untouched. */
    k = ((SW / 2) * SH + (SH - 1 - SH / 2)) * 3;
    CHECK_EQ_INT(s_gpu[k], 255);
    k = ((SW / 2 - FB_CROSS_LEN / 2 - 1) * SH + (SH - 1 - SH / 2)) * 3;
    CHECK_EQ_INT(s_gpu[k], 0);
    CHECK_EQ_INT(s_gpu[0], 7);
}
