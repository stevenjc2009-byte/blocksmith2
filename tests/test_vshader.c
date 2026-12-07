#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gpu_shade.h"
#include "light.h"
#include "mat4.h"
#include "mesh_pack.h"
#include "pica_sim.h"
#include "test.h"

/* OPT-9: the shorter vertex shader (source/vshader.v.pica) against the one
 * before it (tests/vshader_before.pica), both run here as the GPU would,
 * over terrain and loose vertices, eyes, lights and fogs. */

#define CHECK(c) CHECK_EQ_INT((c) ? 1 : 0, 1)

static PicaProg s_old, s_new;
/* The most apart: near 0 the two shaders, far from it ([0] old, [1] new)
 * each from exact numbers. */
static double s_far_pix[2], s_far_fog[2], s_pix, s_tex, s_col, s_fog, s_depth;
static long s_run;

typedef struct {
    float eye[3], yaw, pitch;
    float light[3];
    float fog_eye[3], start, end;
    bool under;
} Scene;

static void camera(const Scene *c, Mat4 *mvp)
{
    Mat4 a;

    mat4_persp_tilt(mvp, 1.2217f, 400.0f / 240.0f, 0.1f, 200.0f);
    mat4_rotate_x(&a, -c->pitch);
    mat4_mul(mvp, mvp, &a);
    mat4_rotate_y(&a, -c->yaw);
    mat4_mul(mvp, mvp, &a);
    mat4_translate(&a, -c->eye[0], -c->eye[1], -c->eye[2]);
    mat4_mul(mvp, mvp, &a);
}

/* Both shaders' uniforms for the scene, for a packed mesh at (ox, oz) or a
 * loose one. The old ones as gpu.c sent them. */
static void uniforms(const Scene *c, const Mat4 *mvp, bool packed, float ox, float oz)
{
    float slope = c->end > c->start ? 1.0f / (c->end - c->start) : 0.0f;
    float light[4] = { c->light[0], c->light[1], c->light[2], 1.0f };
    float eye[4] = { c->fog_eye[0], c->fog_eye[1], c->fog_eye[2], 0.0f };
    float fog[4] = { c->start, slope, 0.0f, 0.0f };
    float axes[4] = { 1.0f, c->under ? 1.0f : 0.0f, 1.0f, 0.0f };
    float packk[4] = { 1.0f, 1.0f, 1.0f, 1.0f }, packoff[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    Shade sh = { .dip = 0.0f }; /* zeroed */
    ShadeMesh m;
    ShadeUni u;
    bool ok = true;
    int r;

    if (packed) {
        packk[0] = 1.0f / MESH_PACK_POS;
        packk[1] = 1.0f / MESH_PACK_UV;
        packk[2] = 1.0f / MESH_PACK_RGB;
        packk[3] = 1.0f / MESH_PACK_T;
        packoff[0] = ox;
        packoff[2] = oz;
    }
    for (r = 0; r < 4; r++)
        ok = ok && pica_set(&s_old, "mvp", r, mvp->m[r]);
    ok = ok && pica_set(&s_old, "light", 0, light) && pica_set(&s_old, "eye", 0, eye) &&
         pica_set(&s_old, "fog", 0, fog) && pica_set(&s_old, "fogaxes", 0, axes) &&
         pica_set(&s_old, "packk", 0, packk) && pica_set(&s_old, "packoff", 0, packoff);

    shade_light(&sh, c->light[0], c->light[1], c->light[2]);
    shade_fog(&sh, c->fog_eye[0], c->fog_eye[1], c->fog_eye[2], c->start, c->end, c->under);
    if (packed)
        shade_mesh_packed(&m, ox, 0.0f, oz, 1.0f / MESH_PACK_POS);
    else
        shade_mesh_plain(&m);
    memset(&u, 0x7F, sizeof u);
    if (packed) { /* the last chunk's, then only the corner, as gpu_draw_packed() */
        ShadeMesh last;

        shade_mesh_packed(&last, ox - 48.0f, 0.0f, oz + 16.0f, 1.0f / MESH_PACK_POS);
        shade_uniforms(&sh, &last, mvp, &u);
        shade_place(&sh, &m, &u);
    } else {
        shade_uniforms(&sh, &m, mvp, &u);
    }
    for (r = 0; r < 4; r++)
        ok = ok && pica_set(&s_new, "mvp", r, u.mvp.m[r]);
    ok = ok && pica_set(&s_new, "posoff", 0, u.posoff) && pica_set(&s_new, "packk", 0, u.packk) &&
         pica_set(&s_new, "lightk", 0, u.lightk) && pica_set(&s_new, "lightd", 0, u.lightd) &&
         pica_set(&s_new, "cavek", 0, u.cavek) && pica_set(&s_new, "warmk", 0, u.warmk) &&
         pica_set(&s_new, "fogk", 0, u.fogk) && pica_set(&s_new, "heldoff", 0, u.heldoff) &&
         pica_set(&s_new, "heldk", 0, u.heldk);
    CHECK(ok);
}

static void most(double *m, double v)
{
    if (!(v <= *m)) /* a nan counts */
        *m = v;
}

static double clamp01(double v)
{
    return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
}

/* A vertex through both, and through the old one in exact numbers. far: so
 * far from 0 that the GPU's numbers no longer hold the old one's places. */
static void vertex(const float in[4][4], bool far)
{
    double o[3][4], n[3][4], e[3][4];
    int k;

    pica_run(&s_old, false, in, o);
    pica_run(&s_new, false, in, n);
    pica_run(&s_old, true, in, e);
    s_run++;
    for (k = 0; k < 2; k++)
        most(&s_tex, fabs(o[1][k] - n[1][k]) * 1024.0);
    for (k = 0; k < 3; k++)
        most(&s_col, fabs(clamp01(o[2][k]) - clamp01(n[2][k])) * 255.0);
    if (!far) {
        most(&s_fog, fabs(clamp01(o[2][3]) - clamp01(n[2][3])) * 255.0);
    } else {
        most(&s_far_fog[0], fabs(clamp01(e[2][3]) - clamp01(o[2][3])) * 255.0);
        most(&s_far_fog[1], fabs(clamp01(e[2][3]) - clamp01(n[2][3])) * 255.0);
    }
    if (e[0][3] < 0.5 || fabs(e[0][0]) > e[0][3] || fabs(e[0][1]) > e[0][3])
        return; /* not on the screen */
    for (k = 0; k < 2; k++) {
        double half = k ? 200.0 : 120.0, en = n[0][k] / n[0][3], eo = o[0][k] / o[0][3],
               ee = e[0][k] / e[0][3];

        if (!far) {
            most(&s_pix, fabs(en - eo) * half);
        } else {
            most(&s_far_pix[0], fabs(eo - ee) * half);
            most(&s_far_pix[1], fabs(en - ee) * half);
        }
    }
    if (!far)
        most(&s_depth, fabs(n[0][2] / n[0][3] - o[0][2] / o[0][3]));
}

/* One of a spread of places, shades, skies and torches. */
static void pick(const Scene *c, int i, bool packed, float in[4][4])
{
    float x = (float)(i * 37 % 17), y = (float)(i * 23 % 65), z = (float)(i * 29 % 17);
    float t = (float)(i * 7 % 10) / 10.0f + 2.0f * (float)(i * 11 % 65);
    float u = (float)(i % 5) * 0.0625f, v = (float)(i % 9) * 0.0625f;

    memset(in, 0, 16 * sizeof(float));
    in[0][3] = in[1][3] = in[2][3] = in[3][3] = 1.0f;
    if (packed) {
        in[0][0] = x * MESH_PACK_POS;
        in[0][1] = floorf(y * 0.875f * MESH_PACK_POS);
        in[0][2] = z * MESH_PACK_POS;
        in[1][0] = u * MESH_PACK_UV;
        in[1][1] = v * MESH_PACK_UV;
        in[2][0] = (float)(255 - i * 6);
        in[2][1] = (float)(i * 6);
        in[2][2] = 127.0f;
        in[3][0] = floorf(t * MESH_PACK_T + 0.5f);
    } else {
        /* Far out, whole: places the GPU's numbers hold. */
        in[0][0] = floorf(c->eye[0]) + x - 8.0f + (fabsf(c->eye[0]) > 300.0f ? 0.0f : 0.3f);
        in[0][1] = y * 0.9f;
        in[0][2] = floorf(c->eye[2]) + z - 8.0f;
        in[1][0] = u;
        in[1][1] = v;
        in[2][0] = 1.0f - (float)i / 60.0f;
        in[2][1] = (float)i / 40.0f;
        in[2][2] = 0.5f;
        in[3][0] = t;
    }
}

static void scene(const Scene *c, bool far)
{
    Mat4 mvp;
    float in[4][4];
    int mesh, i;

    camera(c, &mvp);
    for (mesh = 0; mesh < 10; mesh++) {
        bool packed = mesh < 9;
        float ox = floorf(c->eye[0] / 16.0f + (float)(mesh % 3 - 1) * 2.0f) * 16.0f;
        float oz = floorf(c->eye[2] / 16.0f + (float)(mesh / 3 - 1) * 2.0f) * 16.0f;

        uniforms(c, &mvp, packed, ox, oz);
        for (i = 0; i < 40; i++) {
            pick(c, i, packed, in);
            vertex(in, far);
        }
    }
}

/* Chunks side by side: the corners they share land on the very same place,
 * or lines of sky would show between them. */
static long seam(const Scene *c)
{
    Mat4 mvp;
    float a[4][4] = { { 16.0f * MESH_PACK_POS, 0, 0, 1 }, { 0, 0, 0, 1 }, { 0, 0, 0, 1 },
                      { 0, 0, 0, 1 } };
    float b[4][4] = { { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, { 0, 0, 0, 1 } };
    double oa[60][3][4], ob[3][4];
    float ox = floorf(c->eye[0] / 16.0f) * 16.0f, oz = floorf(c->eye[2] / 16.0f) * 16.0f;
    long bad = 0;
    int i, side;

    camera(c, &mvp);
    for (side = 0; side < 2; side++) {
        uniforms(c, &mvp, true, ox + (float)side * 16.0f, oz);
        for (i = 0; i < 60; i++) {
            a[0][1] = b[0][1] = (float)(i * 70);
            a[0][2] = b[0][2] = (float)(i % 17) * MESH_PACK_POS;
            if (side == 0)
                pica_run(&s_new, false, a, oa[i]);
            else
                pica_run(&s_new, false, b, ob);
            if (side == 1)
                bad += memcmp(oa[i][0], ob[0], sizeof ob[0]) != 0;
        }
    }
    return bad;
}

void test_vshader(void)
{
    static const float at[6] = { 3.3f, -80.71f, 211.463f, 700.117f, -2900.37f, 5000.62f };
    static const float lights[4][3] = {
        { 1.0f, 1.0f, 1.0f }, { 0.22f, 0.26f, 0.4f }, { 0.0f, 0.0f, 0.0f }, { 0.4f, 0.7f, 0.9f }
    };
    /* The shortest and longest views', under water and the underworld's;
     * the last: none, as for the sky and the held block (always near 0). */
    static const float start[6] = { 19.2f, 57.6f, 0.0f, 1.0f, 8.0f, 0.0f };
    static const float end[6] = { 32.0f, 96.0f, 14.0f, 14.0f, 32.0f, 0.0f };
    long seams = 0;
    int a, l, f;

    CHECK(pica_load(&s_old, "tests/vshader_before.pica"));
    CHECK(pica_load(&s_new, "source/vshader.v.pica"));
    CHECK(s_old.ops == 34);
    CHECK(s_new.ops == 27); /* LIGHT-10: 22 and the held light's 5 */
    s_pix = s_tex = s_col = s_fog = s_depth = 0.0;
    s_far_pix[0] = s_far_pix[1] = s_far_fog[0] = s_far_fog[1] = 0.0;
    s_run = 0;
    for (a = 0; a < 6; a++) {
        for (l = 0; l < 4; l++) {
            for (f = 0; f < 6; f++) {
                Scene c = { { at[a], 33.62f, -at[a] * 0.7f + 1.13f }, (float)(a + f) * 1.1f,
                            (float)(f - 2) * 0.25f, { 0, 0, 0 }, { 0, 0, 0 }, 0, 0, false };

                memcpy(c.light, lights[l], sizeof c.light);
                c.start = start[f];
                c.end = end[f];
                c.under = f == 2 || f == 3;
                if (f < 5) {
                    memcpy(c.fog_eye, c.eye, sizeof c.eye);
                    if (!c.under)
                        c.fog_eye[1] = 0.0f;
                    seams += seam(&c);
                }
                if (f < 5 || fabsf(at[a]) < 300.0f)
                    scene(&c, fabsf(at[a]) > 300.0f);
            }
        }
    }
    printf("  vshader: %d to %d instructions; %ld vertices, the most apart near 0: %.4f of a "
           "pixel, depth %.7f, texture %.4f of a texel, colour %.4f and fog %.4f of 255ths; far "
           "from 0, off by: %.2f pixels and fog %.2f before, %.2f and %.2f now\n",
           s_old.ops, s_new.ops, s_run, s_pix, s_depth, s_tex, s_col, s_fog, s_far_pix[0],
           s_far_fog[0], s_far_pix[1], s_far_fog[1]);
    CHECK(s_run == (6L * 5 + 3) * 4 * 400);
    CHECK(seams == 0);
    CHECK(s_pix < 0.25);
    CHECK(s_depth < 0.0001);
    CHECK(s_tex < 0.05);
    CHECK(s_col < 0.1);
    CHECK(s_fog < 0.5);
    CHECK(s_far_pix[1] < s_far_pix[0] && s_far_pix[1] < 0.25);
    CHECK(s_far_fog[1] < s_far_fog[0] + 0.5 && s_far_fog[1] < 1.0);
}
