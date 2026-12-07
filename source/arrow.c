#include "arrow.h"

#include <math.h>
#include <stddef.h>

#include "block.h"
#include "blocktex.h"
#include "item.h"
#include "snow.h"
#include "use.h"
#include "xp.h"

/* The bow's arrows in flight (arrow.h, PLAY-2). */

void arrows_init(Arrows *a)
{
    int i;

    for (i = 0; i < ARROW_MAX; i++)
        a->a[i].live = false;
    a->cool = 0.0f;
}

int arrows_live(const Arrows *a)
{
    int i, n = 0;

    for (i = 0; i < ARROW_MAX; i++)
        n += a->a[i].live;
    return n;
}

/* One off from the eye at speed, a snowball or not. */
static bool launch(Arrows *a, float ex, float ey, float ez, const float fwd[3], float speed, bool snow)
{
    int i;

    if (a->cool > 0.0f)
        return false;
    for (i = 0; i < ARROW_MAX; i++) {
        Arrow *r = &a->a[i];

        if (r->live)
            continue;
        r->live = true;
        r->x = ex + fwd[0] * 0.6f; /* clear of the player's own head */
        r->y = ey + fwd[1] * 0.6f;
        r->z = ez + fwd[2] * 0.6f;
        r->vx = fwd[0] * speed;
        r->vy = fwd[1] * speed;
        r->vz = fwd[2] * speed;
        r->age = 0.0f;
        r->snow = snow;
        a->cool = ARROW_COOLDOWN;
        return true;
    }
    return false;
}

bool arrow_fire(Arrows *a, float ex, float ey, float ez, const float fwd[3])
{
    return launch(a, ex, ey, ez, fwd, ARROW_SPEED, false);
}

bool arrow_throw(Arrows *a, float ex, float ey, float ez, const float fwd[3])
{
    return launch(a, ex, ey, ez, fwd, SNOWBALL_SPEED, true);
}

int arrow_have(const Hotbar *hb, const Bag *bag)
{
    int i, n = 0;

    for (i = 0; i < HOTBAR_SLOTS; i++)
        n += hb->block[i] == ITEM_ARROW ? hb->count[i] : 0;
    for (i = 0; i < BAG_SLOTS; i++)
        n += bag->block[i] == ITEM_ARROW ? bag->count[i] : 0;
    return n;
}

bool arrow_take(Hotbar *hb, Bag *bag)
{
    int i;

    for (i = 0; i < HOTBAR_SLOTS; i++)
        if (hb->block[i] == ITEM_ARROW && hb->count[i] > 0) {
            if (--hb->count[i] == 0)
                hb->block[i] = BLOCK_AIR;
            return true;
        }
    for (i = 0; i < BAG_SLOTS; i++)
        if (bag->block[i] == ITEM_ARROW && bag->count[i] > 0) {
            if (--bag->count[i] == 0)
                bag->block[i] = BLOCK_AIR;
            return true;
        }
    return false;
}

/* How far along the unit way (ux, uy, uz) from (x, y, z) the first block
 * that stops an arrow is, within len blocks: len if there is none. */
static float block_in_the_way(const World *w, float x, float y, float z, float ux, float uy, float uz, float len)
{
    int n = (int)ceilf(len / ARROW_STEP), k;

    for (k = 1; k <= n; k++) {
        float t = len * (float)k / (float)n;
        int b = world_get(w, (int)floorf(x + ux * t), (int)floorf(y + uy * t), (int)floorf(z + uz * t));

        if (block_solid(b))
            return t;
    }
    return len;
}

/* Arrow r flies dt seconds: true if it hit a creature. */
static bool fly(Arrow *r, const World *w, Creatures *cs, Dropped *d, const GameRules *r2, float dt, int *xp)
{
    float dx, dy, dz, len, ux, uy, uz, bd, cd = 0.0f;
    int i = -1;

    r->vy -= ARROW_GRAVITY * dt;
    dx = r->vx * dt;
    dy = r->vy * dt;
    dz = r->vz * dt;
    len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 1e-6f)
        return false;
    ux = dx / len;
    uy = dy / len;
    uz = dz / len;
    bd = block_in_the_way(w, r->x, r->y, r->z, ux, uy, uz, len);
    if (cs != NULL)
        i = creature_ray(cs, r->x, r->y, r->z, ux, uy, uz, len, &cd);
    if (i >= 0 && cd <= bd) { /* the body is nearer than the block */
        int kind = cs->c[i].kind, got = use_shot(d, cs, r2, i, r->snow ? 0 : ARROW_HALF, r->vx, r->vz);

        if (got == CREATURE_HIT_KILLED && r2->mode == GAMEMODE_SURVIVAL && xp != NULL)
            *xp += xp_for_kill(kind);
        r->live = false;
        return true;
    }
    if (bd < len || r->y < -8.0f) { /* in a block, or out of the world */
        r->live = false;
        return false;
    }
    r->x += dx;
    r->y += dy;
    r->z += dz;
    return false;
}

int arrows_step(Arrows *a, const World *w, Creatures *cs, Dropped *d, const GameRules *r, float dt, int *xp)
{
    int i, hits = 0;

    a->cool = a->cool > dt ? a->cool - dt : 0.0f;
    for (i = 0; i < ARROW_MAX; i++) {
        Arrow *r1 = &a->a[i];

        if (!r1->live)
            continue;
        r1->age += dt;
        if (r1->age > ARROW_LIFE) {
            r1->live = false;
            continue;
        }
        hits += fly(r1, w, d == NULL ? NULL : cs, d, r, dt, xp);
    }
    return hits;
}

/* The corner k (0 .. 3) of the quad from a (tail) to b (tip), w wide across s. */
static void corner(MeshVertex *o, const float a[3], const float b[3], const float s[3], float w, int k,
                   const float uv[4], float t)
{
    const float *p = k < 2 ? a : b;
    float side = k == 0 || k == 3 ? -0.5f * w : 0.5f * w;

    o->x = p[0] + s[0] * side;
    o->y = p[1] + s[1] * side;
    o->z = p[2] + s[2] * side;
    o->u = side < 0.0f ? uv[0] : uv[2];
    o->v = k < 2 ? uv[1] : uv[3]; /* the tail at the picture's bottom, the tip at its top */
    o->r = o->g = o->b = 1.0f;
    o->t = t;
}

int arrows_build(const Arrows *a, const Camera *cam, float t, MeshVertex out[ARROW_VERTS_MAX])
{
    static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    float fw[3], uv[4], uv_snow[4];
    int i, v, n = 0;

    camera_forward(cam, fw);
    blocktex_tile_uv(TILE_ARROW_FLIGHT, uv);
    blocktex_tile_uv(TILE_SNOWBALL, uv_snow); /* WORLD-3 */
    for (i = 0; i < ARROW_MAX; i++) {
        const Arrow *r = &a->a[i];
        float sp = sqrtf(r->vx * r->vx + r->vy * r->vy + r->vz * r->vz), u[3], s[3], p[3], q[3], l;
        float at[3], off[3], near, rl;
        int k;

        if (!r->live || sp < 1e-4f)
            continue;
        u[0] = r->vx / sp;
        u[1] = r->vy / sp;
        u[2] = r->vz / sp;
        near = r->age < ARROW_HAND_S ? 1.0f - r->age / ARROW_HAND_S : 0.0f; /* still by the hand */
        rl = sqrtf(fw[0] * fw[0] + fw[2] * fw[2]);
        off[0] = rl > 1e-4f ? -fw[2] / rl * ARROW_HAND_RIGHT * near : 0.0f;
        off[1] = -ARROW_HAND_DOWN * near;
        off[2] = rl > 1e-4f ? fw[0] / rl * ARROW_HAND_RIGHT * near : 0.0f;
        at[0] = r->x;
        at[1] = r->y;
        at[2] = r->z;
        for (k = 0; k < 3; k++) {
            p[k] = at[k] - u[k] * ARROW_SIZE * 0.5f + off[k];
            q[k] = at[k] + u[k] * ARROW_SIZE * 0.5f + off[k] * ARROW_HAND_TIP;
            u[k] = q[k] - p[k]; /* the way as drawn */
        }
        s[0] = fw[1] * u[2] - fw[2] * u[1]; /* across: fw x its way, so the picture faces the camera */
        s[1] = fw[2] * u[0] - fw[0] * u[2];
        s[2] = fw[0] * u[1] - fw[1] * u[0];
        l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
        if (l < 1e-3f)
            continue; /* coming straight at the camera: no width to draw */
        s[0] /= l;
        s[1] /= l;
        s[2] /= l;
        for (v = 0; v < MESH_FACE_VERTS; v++)
            corner(&out[n + v], p, q, s, ARROW_SIZE, k_order[v], r->snow ? uv_snow : uv, t);
        n += MESH_FACE_VERTS;
    }
    return n;
}
