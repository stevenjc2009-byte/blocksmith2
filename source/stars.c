#include <math.h>

#include "blocktex_internal.h"
#include "sky.h"
#include "stars.h"

/* One star's place on the sphere (a unit vector, y up as the sun's path
 * is) and how bright it is, 0 .. 1; set by hashes, so the sky is always
 * the same one. Made on first use. */
typedef struct {
    float d[3];
    float bright;
} Star;

static Star s_star[STARS_N];
static int s_made;

static float unit(uint32_t h)
{
    return (float)(h & 0xFFFFu) / 65535.0f;
}

static void make(void)
{
    int i;

    for (i = 0; i < STARS_N; i++) {
        uint32_t h = hash3((uint32_t)i, 7u, 140u);
        float y = 2.0f * unit(h >> 3) - 1.0f, phi = 6.2831853f * unit(hash3((uint32_t)i, 8u, 140u));
        float rho = sqrtf(1.0f - y * y);

        s_star[i].d[0] = rho * cosf(phi);
        s_star[i].d[1] = y;
        s_star[i].d[2] = rho * sinf(phi);
        s_star[i].bright = unit(hash3((uint32_t)i, 9u, 140u));
    }
    s_made = 1;
}

float stars_fade(float sun_y, float rain)
{
    float s = (-0.02f - sun_y) / 0.18f, k = 1.0f - 2.0f * rain;

    s = s < 0.0f ? 0.0f : s > 1.0f ? 1.0f : s;
    k = k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
    return s * s * (3.0f - 2.0f * s) * k;
}

int stars_build(float angle, float fade, uint32_t clear, const float uv[4], MeshVertex out[STARS_VERTS_MAX])
{
    static const int k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    static const float su[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, sv[4] = { -1.0f, -1.0f, 1.0f, 1.0f };
    const float ca = cosf(angle), sa = sinf(angle);
    const float base[3] = { (float)((clear >> 24) & 0xFF) / 255.0f, (float)((clear >> 16) & 0xFF) / 255.0f,
                            (float)((clear >> 8) & 0xFF) / 255.0f };
    float um = 0.5f * (uv[0] + uv[2]), vm = 0.5f * (uv[1] + uv[3]);
    int i, n = 0;

    if (!s_made)
        make();
    if (!(fade >= 0.02f))
        return 0;
    for (i = 0; i < STARS_N; i++) {
        float d[3] = { s_star[i].d[0] * ca - s_star[i].d[1] * sa, s_star[i].d[0] * sa + s_star[i].d[1] * ca,
                       s_star[i].d[2] };
        float half = SKY_DIST * (0.0035f + 0.002f * s_star[i].bright);
        float lit = fade * (0.5f + 0.5f * s_star[i].bright), rgb[3];
        float ref[3] = { 0.0f, 0.0f, 1.0f }, u[3], v[3], len;
        int k, c;

        if (d[1] <= -0.03f)
            continue; /* below the horizon */
        if (fabsf(d[2]) > 0.95f) {
            ref[0] = 1.0f;
            ref[2] = 0.0f;
        }
        /* u across, v = u x d: u x v = -d, so the square faces the eye like the sun's */
        u[0] = ref[1] * d[2] - ref[2] * d[1];
        u[1] = ref[2] * d[0] - ref[0] * d[2];
        u[2] = ref[0] * d[1] - ref[1] * d[0];
        len = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        u[0] /= len;
        u[1] /= len;
        u[2] /= len;
        v[0] = u[1] * d[2] - u[2] * d[1];
        v[1] = u[2] * d[0] - u[0] * d[2];
        v[2] = u[0] * d[1] - u[1] * d[0];
        for (c = 0; c < 3; c++)
            rgb[c] = base[c] + (1.0f - base[c]) * lit;
        for (k = 0; k < MESH_FACE_VERTS; k++) {
            MeshVertex *o = &out[n++];
            int q = k_order[k];

            o->x = d[0] * SKY_DIST + half * (su[q] * u[0] + sv[q] * v[0]);
            o->y = d[1] * SKY_DIST + half * (su[q] * u[1] + sv[q] * v[1]);
            o->z = d[2] * SKY_DIST + half * (su[q] * u[2] + sv[q] * v[2]);
            o->u = um;
            o->v = vm;
            o->r = rgb[0];
            o->g = rgb[1];
            o->b = rgb[2];
            o->t = 0.0f;
        }
    }
    return n;
}
