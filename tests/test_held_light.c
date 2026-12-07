#include <math.h>
#include <string.h>

#include "block.h"
#include "gpu_shade.h"
#include "light.h"
#include "mat4.h"
#include "mesh_pack.h"
#include "pica_sim.h"
#include "test.h"
#include "test_v040.h"

/* LIGHT-10: a torch held lights round the player: the vertex shader itself
 * (source/vshader.v.pica) run as the GPU would, with gpu_shade.c's numbers. */

#define CHECK(c) CHECK_EQ_INT((c) ? 1 : 0, 1)

static PicaProg s_sh;
/* The eye, off the grid's lines, high up and far out (the fog's eye at y 0,
 * as gpu_set_fog() puts it above water). */
static const float k_eye[3] = { 213.37f, 41.62f, -87.21f };

static void send(const ShadeUni *u)
{
    bool ok = true;
    int r;

    for (r = 0; r < 4; r++)
        ok = ok && pica_set(&s_sh, "mvp", r, u->mvp.m[r]);
    ok = ok && pica_set(&s_sh, "posoff", 0, u->posoff) && pica_set(&s_sh, "packk", 0, u->packk) &&
         pica_set(&s_sh, "lightk", 0, u->lightk) && pica_set(&s_sh, "lightd", 0, u->lightd) &&
         pica_set(&s_sh, "cavek", 0, u->cavek) && pica_set(&s_sh, "warmk", 0, u->warmk) &&
         pica_set(&s_sh, "fogk", 0, u->fogk) && pica_set(&s_sh, "heldoff", 0, u->heldoff) &&
         pica_set(&s_sh, "heldk", 0, u->heldk);
    CHECK(ok);
}

/* Night, a dark sky, fog as in the game; `glow` held at the eye. The fog's
 * eye is the camera's, here behind the player as in the third-person views,
 * so the hand's light is not where the positions are measured from. */
static void shade(Shade *s, float glow, bool under)
{
    memset(s, 0, sizeof *s);
    shade_light(s, 0.1f, 0.1f, 0.15f);
    shade_fog(s, k_eye[0] - 3.1f, under ? k_eye[1] + 1.4f : 0.0f, k_eye[2] + 2.3f, 40.0f, 64.0f, under);
    shade_held(s, glow, k_eye[0], k_eye[1], k_eye[2]);
}

/* The red brightness of a loose (MeshVertex) vertex at the eye plus (dx, dy,
 * dz), white, of torch light `torch` and no sky. */
static double plain(const Shade *s, float dx, float dy, float dz, float torch)
{
    ShadeMesh m;
    ShadeUni u;
    Mat4 mvp;
    float in[4][4] = { { k_eye[0] + dx, k_eye[1] + dy, k_eye[2] + dz, 1 }, { 0, 0, 0, 1 },
                       { 1, 1, 1, 1 }, { light_vertex_t(torch, 0.0f), 0, 0, 1 } };
    double out[3][4];

    mat4_identity(&mvp);
    shade_mesh_plain(&m);
    shade_uniforms(s, &m, &mvp, &u);
    send(&u);
    pica_run(&s_sh, false, in, out);
    return out[2][0];
}

/* The same through a chunk's packed mesh whose corner is the eye's chunk's. */
static double packed(const Shade *s, float dx, float dy, float dz)
{
    float ox = floorf(k_eye[0] / 16.0f) * 16.0f, oz = floorf(k_eye[2] / 16.0f) * 16.0f;
    ShadeMesh m;
    ShadeUni u;
    Mat4 mvp;
    float in[4][4] = { { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, { 255, 255, 255, 1 }, { 0, 0, 0, 1 } };
    double out[3][4];

    in[0][0] = floorf((k_eye[0] + dx - ox) * MESH_PACK_POS + 0.5f);
    in[0][1] = floorf((k_eye[1] + dy) * MESH_PACK_POS + 0.5f);
    in[0][2] = floorf((k_eye[2] + dz - oz) * MESH_PACK_POS + 0.5f);
    in[2][0] = in[2][1] = in[2][2] = (float)MESH_PACK_RGB;
    in[3][0] = floorf(light_vertex_t(0.0f, 0.0f) * MESH_PACK_T + 0.5f);
    mat4_identity(&mvp);
    shade_mesh_packed(&m, ox, 0.0f, oz, 1.0f / MESH_PACK_POS);
    shade_uniforms(s, &m, &mvp, &u);
    send(&u);
    pica_run(&s_sh, false, in, out);
    return out[2][0];
}

/* A turned model's corner (cx, cz) in its own steps, the model at the eye
 * plus (ax, az) turned by yaw: the red, and where in the world it is. */
static double turned(const Shade *s, float ax, float az, float yaw, float cx, float cz, float *wx, float *wz)
{
    ShadeTurned t = { 1.0f / 16.0f, { k_eye[0] + ax, k_eye[1], k_eye[2] + az }, cosf(yaw), sinf(yaw),
                      0.0f, { 1.0f, 1.0f, 1.0f } };
    ShadeUni u;
    Mat4 mvp;
    float in[4][4] = { { cx, 0, cz, 1 }, { 0, 0, 0, 1 }, { 0, 0, 0, 1 }, { 1, 0, 0, 1 } };
    double out[3][4];

    t.t = light_vertex_t(0.0f, 0.0f);
    in[2][0] = in[2][1] = in[2][2] = (float)MESH_PACK_RGB;
    *wx = t.at[0] + t.step * (cx * t.cs - cz * t.sn);
    *wz = t.at[2] + t.step * (cx * t.sn + cz * t.cs);
    mat4_identity(&mvp);
    shade_turned(s, &t, &mvp, &u);
    send(&u);
    pica_run(&s_sh, false, in, out);
    return out[2][0];
}

void test_held_light(void)
{
    Shade none, lit, half, under;
    double dark, near, mid, far, past, want, wx_red;
    float wx, wz;
    int k;

    CHECK(pica_load(&s_sh, "source/vshader.v.pica"));
    shade(&none, 0.0f, false);
    shade(&lit, 1.0f, false);
    shade(&half, 0.5f, false);
    shade(&under, 1.0f, true);
    dark = plain(&none, 1.0f, 0.0f, 0.0f, 0.0f);
    near = plain(&lit, 1.0f, -0.5f, 0.0f, 0.0f);
    mid = plain(&lit, 3.0f, 0.0f, -2.0f, 0.0f);
    far = plain(&lit, 0.0f, -6.0f, 4.0f, 0.0f);
    past = plain(&lit, 0.0f, 3.0f, SHADE_HELD_REACH + 0.5f, 0.0f);
    /* Brighter near the hand, less further off, none past the reach. */
    CHECK(near > dark + 0.4);
    CHECK(near > mid + 0.05 && mid > far + 0.05 && far > dark);
    CHECK(fabs(past - dark) < 1.0 / 255.0);
    /* As much as the sum says: peak * (1 - (d / reach) squared), warm red 1. */
    want = SHADE_HELD_PEAK * (1.0 - (9.0 + 4.0) / (SHADE_HELD_REACH * SHADE_HELD_REACH));
    CHECK(fabs(mid - want) < 2.0 / 255.0);
    /* Up and down count, above water too (the fog's eye is at y 0 there). */
    CHECK(plain(&lit, 0.0f, -1.0f, 0.0f, 0.0f) > plain(&lit, 0.0f, -5.0f, 0.0f, 0.0f) + 0.1);
    CHECK(fabs(plain(&lit, 0.0f, 2.0f, 0.0f, 0.0f) - plain(&under, 0.0f, 2.0f, 0.0f, 0.0f)) < 1.0 / 255.0);
    /* Half the glow, less light. */
    CHECK(plain(&half, 1.0f, -0.5f, 0.0f, 0.0f) < near - 0.2);
    /* Nothing held: the old look, near or far. */
    for (k = 0; k < 8; k++)
        CHECK(fabs(plain(&none, (float)k, 0.0f, 0.5f, 0.0f) - plain(&none, (float)k + 40.0f, 0.0f, 0.5f, 0.0f)) <
              1.0 / 255.0);
    /* A placed torch brighter than the hand's still wins, and is not raised. */
    CHECK(fabs(plain(&lit, 4.0f, 0.0f, 0.0f, 1.0f) - plain(&none, 4.0f, 0.0f, 0.0f, 1.0f)) < 1.0 / 255.0);
    /* A chunk's packed mesh: the same light as a loose vertex there. */
    CHECK(fabs(packed(&lit, 3.0f, 0.0f, -2.0f) - mid) < 2.0 / 255.0);
    CHECK(fabs(packed(&none, 3.0f, 0.0f, -2.0f) - dark) < 1.0 / 255.0);
    /* A turned model (an animal): lit by where its corner is in the world. */
    wx_red = turned(&lit, 2.0f, -1.0f, 0.9f, 24.0f, 8.0f, &wx, &wz);
    CHECK(fabs(wx_red - plain(&lit, wx - k_eye[0], 0.0f, wz - k_eye[2], 0.0f)) < 2.0 / 255.0);
    wx_red = turned(&lit, -3.0f, 1.5f, 2.6f, -20.0f, 30.0f, &wx, &wz);
    CHECK(fabs(wx_red - plain(&lit, wx - k_eye[0], 0.0f, wz - k_eye[2], 0.0f)) < 2.0 / 255.0);
    CHECK(wx_red > dark + 0.05);
    /* What gives light held. */
    CHECK(shade_held_glow(BLOCK_TORCH) == 1.0f);
    CHECK(shade_held_glow(BLOCK_LANTERN) == 1.0f);
    CHECK(shade_held_glow(BLOCK_GLOW_CRYSTAL) == 1.0f);
    CHECK(shade_held_glow(BLOCK_STONE) == 0.0f);
    CHECK(shade_held_glow(BLOCK_LAVA) == 0.0f);
    CHECK(shade_held_glow(BLOCK_RIFT) == 0.0f);
}
