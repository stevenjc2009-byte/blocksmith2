#include <math.h>

#include "blob_shadow.h"
#include "player.h"

/* LIGHT-12 (blob_shadow.h). */

int blob_shadow_quad(const World *w, float x, float y, float z, float half, const float uv[4],
                      MeshVertex out[BLOB_SHADOW_VERTS])
{
    static const int k_order[BLOB_SHADOW_VERTS] = { 0, 1, 2, 0, 2, 3 };
    static const float sx[4] = { -1.0f, 1.0f, 1.0f, -1.0f }, sz[4] = { -1.0f, -1.0f, 1.0f, 1.0f };
    static const float su[4] = { 0.0f, 1.0f, 1.0f, 0.0f }, sv[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
    int cx = (int)floorf(x), cz = (int)floorf(z), cy = (int)floorf(y + 0.01f), i, k;
    float top = 0.0f, gap, r, scale;

    for (i = 0; i <= BLOB_SHADOW_REACH; i++)
        if (player_solid(w, cx, cy - i, cz))
            break;
    if (i > BLOB_SHADOW_REACH)
        return 0;
    top = (float)(cy - i + 1);
    gap = y - top;
    gap = gap < 0.0f ? 0.0f : gap;
    scale = 1.0f - 0.2f * gap;
    scale = scale < 0.33f ? 0.33f : scale;
    r = half * 1.5f * scale;
    for (k = 0; k < BLOB_SHADOW_VERTS; k++) {
        int q = k_order[k];
        MeshVertex *o = &out[k];

        o->x = x + sx[q] * r;
        o->y = top + BLOB_SHADOW_LIFT;
        o->z = z + sz[q] * r;
        o->u = uv[0] + su[q] * (uv[2] - uv[0]); /* the whole tile */
        o->v = uv[1] + sv[q] * (uv[3] - uv[1]);
        o->r = o->g = o->b = 1.0f;
        o->t = 0.0f;
    }
    return BLOB_SHADOW_VERTS;
}

int blob_shadow_pick(const Creatures *cs, float x, float y, float z, int out[BLOB_SHADOWS_MAX])
{
    float dist[BLOB_SHADOWS_MAX];
    float far2 = BLOB_SHADOW_RANGE * BLOB_SHADOW_RANGE;
    int i, n = 0;

    for (i = 0; i < CREATURE_MAX; i++) {
        const Creature *c = &cs->c[i];
        float dx = c->x - x, dy = c->y - y, dz = c->z - z, d = dx * dx + dy * dy + dz * dz;
        int at;

        if (!c->live || c->afloat || d > far2)
            continue;
        if (n == BLOB_SHADOWS_MAX && d >= dist[n - 1])
            continue;
        at = n < BLOB_SHADOWS_MAX ? n++ : n - 1;
        while (at > 0 && dist[at - 1] > d) {
            dist[at] = dist[at - 1];
            out[at] = out[at - 1];
            at--;
        }
        dist[at] = d;
        out[at] = i;
    }
    return n;
}
