#include <string.h>

#include "crosshair_mesh.h"
#include "framebuffer.h"

/* OPT-6 (12-02): the GPU's crosshair (crosshair_mesh.h). */

/* Pixels x0..x1, y0..y1 (both included, y from the top, as
 * fb_crosshair_bgr8()) as a rectangle in screen pixels (y up), both ways
 * round: 12 corners into out. */
static void rect(MeshVertex *out, int x0, int y0, int x1, int y1, float bright, float u, float v)
{
    static const int k_corner[12][2] = {
        { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 }, /* one way */
        { 0, 0 }, { 1, 1 }, { 1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 }, /* the other */
    };
    const float xs[2] = { (float)x0, (float)(x1 + 1) };
    const float ys[2] = { (float)(CROSSHAIR_SCREEN_H - 1 - y1), (float)(CROSSHAIR_SCREEN_H - y0) };
    int k;

    for (k = 0; k < 12; k++) {
        MeshVertex *p = &out[k];

        memset(p, 0, sizeof *p);
        p->x = xs[k_corner[k][0]];
        p->y = ys[k_corner[k][1]];
        p->u = u;
        p->v = v;
        p->r = p->g = p->b = bright;
    }
}

void crosshair_mesh(MeshVertex out[CROSSHAIR_VERTS], float u, float v)
{
    const int cx = CROSSHAIR_SCREEN_W / 2, cy = CROSSHAIR_SCREEN_H / 2, half = FB_CROSS_LEN / 2;

    /* fb_crosshair_bgr8()'s boxes, in its order. */
    rect(out, cx - half - 1, cy - 2, cx + half, cy + 1, 0.0f, u, v);
    rect(out + 12, cx - 2, cy - half - 1, cx + 1, cy + half, 0.0f, u, v);
    rect(out + 24, cx - half, cy - 1, cx + half - 1, cy, 1.0f, u, v);
    rect(out + 36, cx - 1, cy - half, cx, cy + half - 1, 1.0f, u, v);
}

void crosshair_mvp(Mat4 *out)
{
    mat4_ortho_tilt(out, 0.0f, (float)CROSSHAIR_SCREEN_W, 0.0f, (float)CROSSHAIR_SCREEN_H, 1.0f, -1.0f);
}
