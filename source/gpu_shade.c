#include <math.h>

#include "block.h"
#include "block_ore.h"
#include "gpu_shade.h"
#include "light.h"
#include "mesh_pack.h"
#include "potion.h"

/* OPT-9 (12-02): the vertex shader's uniforms (gpu_shade.h). */

/* A torch's warm tint. */
static const float k_warm[3] = { 1.0f, 0.85f, 0.6f };

void shade_light(Shade *s, float r, float g, float b)
{
    s->light[0] = r;
    s->light[1] = g;
    s->light[2] = b;
}

float shade_flicker(float seconds)
{
    float v = 0.5f + 0.2f * sinf(seconds * 7.3f) + 0.17f * sinf(seconds * 12.9f + 1.3f) + 0.13f * sinf(seconds * 21.1f + 4.1f);

    v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    return SHADE_FLICKER_MAX * v;
}

float shade_deep(float eye_y)
{
    float d = (32.0f - eye_y) / 24.0f;

    return d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
}

void shade_look(Shade *s, float dip, float deep)
{
    s->dip = dip;
    s->deep = deep;
}

void shade_night(Shade *s, float night)
{
    s->night = night < 0.0f ? 0.0f : night > 1.0f ? 1.0f : night;
}

void shade_held(Shade *s, float glow, float x, float y, float z)
{
    s->held = glow < 0.0f ? 0.0f : glow > 1.0f ? 1.0f : glow;
    s->held_at[0] = x;
    s->held_at[1] = y;
    s->held_at[2] = z;
}

float shade_held_glow(int block)
{
    return block_emits_light(block) && !block_is_lava(block) && block != BLOCK_RIFT ? 1.0f : 0.0f;
}

/* LIGHT-10: heldoff from (dx, dy, dz) (the eye less the hand's light, in
 * the mesh's steps, already turned) and heldk; all 0 with nothing held. */
static void held_uni(const Shade *s, float step, float dx, float dy, float dz, ShadeUni *out)
{
    float peak = SHADE_HELD_PEAK * s->held, k = s->held > 0.0f ? sqrtf(peak) * step / SHADE_HELD_REACH : 0.0f;

    out->heldoff[0] = s->held > 0.0f ? dx : 0.0f;
    out->heldoff[1] = s->held > 0.0f ? dy : 0.0f;
    out->heldoff[2] = s->held > 0.0f ? dz : 0.0f;
    out->heldoff[3] = 0.0f;
    out->heldk[0] = out->heldk[1] = out->heldk[2] = k;
    out->heldk[3] = peak;
}

/* v on the nearest 128th, or the finest step (128th, 64th, ...) whose count
 * is under 2 to the 17th. */
static float snap(float v)
{
    float step = 1.0f / MESH_PACK_POS;

    while (fabsf(v) >= step * 131071.0f && step < 65536.0f)
        step *= 2.0f;
    return floorf(v / step + 0.5f) * step;
}

void shade_fog(Shade *s, float ex, float ey, float ez, float start, float end, bool all_ways)
{
    s->eye[0] = snap(ex);
    s->eye[1] = snap(ey);
    s->eye[2] = snap(ez);
    s->start = start;
    s->slope = end > start ? 1.0f / (end - start) : 0.0f;
    s->axes[0] = s->axes[2] = 1.0f;
    s->axes[1] = all_ways ? 1.0f : 0.0f;
}

void shade_mesh_plain(ShadeMesh *m)
{
    m->step = m->uv = m->rgb = m->t = 1.0f;
    m->at[0] = m->at[1] = m->at[2] = 0.0f;
}

void shade_mesh_packed(ShadeMesh *m, float x, float y, float z, float step)
{
    m->step = step;
    m->uv = 1.0f / MESH_PACK_UV;
    m->rgb = 1.0f / MESH_PACK_RGB;
    m->t = 1.0f / MESH_PACK_T;
    m->at[0] = x;
    m->at[1] = y;
    m->at[2] = z;
}

void shade_place(const Shade *s, const ShadeMesh *m, ShadeUni *out)
{
    int k;

    for (k = 0; k < 3; k++)
        out->posoff[k] = (m->at[k] - s->eye[k]) / m->step;
    out->posoff[3] = 0.0f;
}

void shade_uniforms(const Shade *s, const ShadeMesh *m, const Mat4 *mvp, ShadeUni *out)
{
    int r, k;
    float cave = LIGHT_CAVE * (1.0f - 0.5f * s->deep);

    cave += (POTION_NIGHT_FLOOR - cave) * s->night; /* PLAY-8: night sight */
    /* Positions are from the eye, in the mesh's steps (posoff): the matrix
     * scales by the step and moves back by the eye, then mvp. */
    for (r = 0; r < 4; r++) {
        const float *a = mvp->m[r];

        for (k = 0; k < 3; k++)
            out->mvp.m[r][k] = a[k] * m->step;
        out->mvp.m[r][3] = a[0] * s->eye[0] + a[1] * s->eye[1] + a[2] * s->eye[2] + a[3];
    }
    for (k = 0; k < 3; k++) {
        out->lightk[k] = s->light[k] * m->rgb;
        out->lightd[k] = out->lightk[k] * -(1.0f / 64.0f);
        out->cavek[k] = cave * m->rgb;
        out->warmk[k] = k_warm[k] * (1.0f - s->dip) * m->rgb;
        out->fogk[k] = s->axes[k] * m->step * s->slope;
    }
    shade_place(s, m, out);
    out->packk[0] = m->uv;
    out->packk[1] = m->t;
    out->packk[2] = m->t * 0.5f;
    out->packk[3] = 0.0f;
    /* The colour kept is lightk.w less the distance in the fog's widths;
     * with no fog that distance is 0, and 2 stays over 1. */
    out->lightk[3] = s->slope > 0.0f ? 1.0f + s->start * s->slope : 2.0f;
    out->lightd[3] = -1.0f;
    out->cavek[3] = out->warmk[3] = out->fogk[3] = 0.0f;
    held_uni(s, m->step, (s->eye[0] - s->held_at[0]) / m->step, (s->eye[1] - s->held_at[1]) / m->step,
             (s->eye[2] - s->held_at[2]) / m->step, out);
}

void shade_turned(const Shade *s, const ShadeTurned *m, const Mat4 *mvp, ShadeUni *out)
{
    float dx = m->at[0] - s->eye[0], dz = m->at[2] - s->eye[2], hx, hz;
    ShadeMesh flat;
    int r, k;

    /* The model unturned, at the eye; then its turn goes into the matrix
     * and its place is put in its own frame. How far a corner is across
     * the ground is the same turned or not (the fog). */
    shade_mesh_packed(&flat, s->eye[0], s->eye[1], s->eye[2], m->step);
    shade_uniforms(s, &flat, mvp, out);
    for (r = 0; r < 4; r++) {
        float ax = out->mvp.m[r][0], az = out->mvp.m[r][2];

        out->mvp.m[r][0] = ax * m->cs + az * m->sn;
        out->mvp.m[r][2] = az * m->cs - ax * m->sn;
    }
    out->posoff[0] = (dx * m->cs + dz * m->sn) / m->step;
    out->posoff[1] = (m->at[1] - s->eye[1]) / m->step;
    out->posoff[2] = (dz * m->cs - dx * m->sn) / m->step;
    /* LIGHT-10: from the eye to the hand's light, turned the same */
    hx = s->eye[0] - s->held_at[0];
    hz = s->eye[2] - s->held_at[2];
    held_uni(s, m->step, (hx * m->cs + hz * m->sn) / m->step, (s->eye[1] - s->held_at[1]) / m->step,
             (hz * m->cs - hx * m->sn) / m->step, out);
    out->packk[1] = m->t;
    out->packk[2] = m->t * 0.5f;
    for (k = 0; k < 3; k++) {
        out->lightk[k] *= m->tint[k];
        out->lightd[k] *= m->tint[k];
        out->cavek[k] *= m->tint[k];
        out->warmk[k] *= m->tint[k];
    }
}
