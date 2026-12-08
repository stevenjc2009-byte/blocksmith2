#include <math.h>

#include "block.h"
#include "dye.h"
#include "held.h"
#include "item.h"
#include "itemmodel.h"
#include "light.h"

#define PI 3.14159265f

void held_init(Held *h)
{
    h->swing = 0.0f;
    h->over = 0.0f;
    h->again = 0;
    h->shown = h->want = HELD_UNSET;
    h->switching = 0;
    h->sw = 0.0f;
    h->bx = h->by = 0.0f;
}

void held_swing(Held *h)
{
    h->swing = HELD_SWING_TIME;
    h->over = 0.0f;
    h->again = 0;
}

void held_dig(Held *h)
{
    if (h->swing > 0.0f) {
        h->again = 1;
        return;
    }
    h->swing = HELD_SWING_TIME - (h->over < 0.5f * HELD_SWING_TIME ? h->over : 0.5f * HELD_SWING_TIME);
    h->over = 0.0f;
}

void held_want(Held *h, int id)
{
    h->want = id;
    if (h->shown == HELD_UNSET)
        h->shown = id;
    else if (id != h->shown && !h->switching) {
        h->switching = 1;
        h->sw = 0.0f;
    }
}

int held_shown(const Held *h)
{
    return h->shown == HELD_UNSET ? 0 : h->shown;
}

float held_lower(const Held *h)
{
    return h->switching ? sinf(PI * h->sw) : 0.0f;
}

void held_bob(Held *h, float phase, float amp)
{
    h->bx = HELD_BOB_X * amp * sinf(phase);
    h->by = HELD_BOB_Y * amp * sinf(2.0f * phase);
}

static void switch_step(Held *h, float dt)
{
    float was = h->sw;

    h->sw += dt / HELD_SWITCH_TIME;
    if (was < 0.5f && h->sw >= 0.5f)
        h->shown = h->want;
    if (h->sw >= 1.0f) {
        h->sw = 0.0f;
        h->switching = h->want != h->shown; /* changed again on the way up: down once more */
    }
}

void held_step(Held *h, float dt)
{
    if (h->switching)
        switch_step(h, dt);
    if (h->swing <= 0.0f)
        return;
    h->swing -= dt;
    if (h->swing <= 0.0f) {
        h->over = -h->swing;
        h->swing = 0.0f;
        if (h->again) { /* R still held: no frame at rest between swings */
            h->again = 0;
            held_dig(h);
            h->again = 0;
        }
    }
}

float held_phase(const Held *h)
{
    return h->swing > 0.0f ? 1.0f - h->swing / HELD_SWING_TIME : 0.0f;
}

float held_dip(const Held *h)
{
    if (h->swing <= 0.0f)
        return 0.0f;
    return sinf(PI * (1.0f - h->swing / HELD_SWING_TIME));
}

bool held_flat(int block)
{
    return item_is(block) && item_tile(block) >= 0;
}

/* Row 9-05: an item's cached model (itemmodel.h), lit t, tinted if a dye. */
static int build_flat(int item, float t, MeshVertex *out)
{
    const MeshVertex *m;
    float rgb[3];
    int n, k;

    m = itemmodel_get(item_tile(item), &n);
    if (!m)
        return 0;
    dye_tint(item, rgb);
    for (k = 0; k < n; k++) {
        out[k] = m[k];
        out[k].r *= rgb[0];
        out[k].g *= rgb[1];
        out[k].b *= rgb[2];
        out[k].t = t;
    }
    return n;
}

int held_build(int block, float t, MeshVertex *out)
{
    int n, k;

    if (held_flat(block))
        return build_flat(block, t, out);
    n = block > BLOCK_AIR && block < BLOCK_COUNT ? mesh_block(out, -0.5f, -0.5f, -0.5f, block) : 0;
    for (k = 0; k < n; k++) { /* overnight 11-30: t carries sky light too (light.h) */
        float torch = light_t_torch(out[k].t), at = light_t_torch(t);

        out[k].t = light_vertex_t(torch > at ? torch : at, light_t_sky(t));
    }
    return n;
}

void held_place(Mat4 *out, const Held *h)
{
    float d = held_dip(h);
    Mat4 m, r;

    mat4_translate(out, HELD_X - 0.5f * HELD_SWING_DIP * d, HELD_Y - HELD_SWING_DIP * d,
                   HELD_Z - 0.5f * HELD_SWING_DIP * d);
    mat4_rotate_x(&r, HELD_TILT - HELD_SWING_TIP * d);
    mat4_mul(out, out, &r);
    mat4_rotate_y(&r, HELD_TURN);
    mat4_mul(out, out, &r);
    mat4_identity(&m);
    m.m[0][0] = m.m[1][1] = m.m[2][2] = HELD_SIZE;
    mat4_mul(out, out, &m);
}
