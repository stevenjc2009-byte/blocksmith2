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
}

void held_swing(Held *h)
{
    h->swing = HELD_SWING_TIME;
}

void held_step(Held *h, float dt)
{
    h->swing -= dt;
    if (h->swing < 0.0f)
        h->swing = 0.0f;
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
    mat4_rotate_x(&r, -HELD_SWING_TIP * d);
    mat4_mul(out, out, &r);
    mat4_rotate_y(&r, HELD_TURN);
    mat4_mul(out, out, &r);
    mat4_identity(&m);
    m.m[0][0] = m.m[1][1] = m.m[2][2] = HELD_SIZE;
    mat4_mul(out, out, &m);
}

void held_place_flat(Mat4 *out, const Held *h)
{
    float d = held_dip(h);
    Mat4 m, r;

    mat4_translate(out, HELD_FLAT_X - 0.5f * HELD_SWING_DIP * d, HELD_FLAT_Y - HELD_SWING_DIP * d,
                   HELD_Z - 0.5f * HELD_SWING_DIP * d);
    mat4_rotate_x(&r, -HELD_SWING_TIP * d);
    mat4_mul(out, out, &r);
    mat4_rotate_y(&r, HELD_FLAT_TURN);
    mat4_mul(out, out, &r);
    mat4_identity(&r); /* blade up: the sprite's diagonal turned towards the vertical */
    r.m[0][0] = r.m[1][1] = cosf(HELD_FLAT_TILT);
    r.m[0][1] = -sinf(HELD_FLAT_TILT);
    r.m[1][0] = sinf(HELD_FLAT_TILT);
    mat4_mul(out, out, &r);
    mat4_identity(&m);
    m.m[0][0] = m.m[1][1] = m.m[2][2] = HELD_FLAT_SIZE;
    mat4_mul(out, out, &m);
}
