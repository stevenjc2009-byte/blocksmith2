#include <math.h>
#include <string.h>

#include "blk.h"
#include "block.h"
#include "blocktex.h"
#include "body.h"
#include "dye.h"
#include "dropped.h"
#include "item.h"
#include "light.h"
#include "player.h"
#include "tool.h"
#include "world_coords.h"

#define RNG_START 0x6C1D4E27u
#define STEP_MAX 0.2f   /* blocks a drop may move in one go, so none passes through a block */
#define EPS 0.001f
#define FLOOR_Y -64.0f  /* fallen out of the world below this: gone */

/* The next number of the random sequence, 0 to just under 1 (xorshift32). */
static float rnd(Dropped *d)
{
    uint32_t r = d->rng;

    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    d->rng = r;
    return (float)(r >> 8) / 16777216.0f;
}

void dropped_init(Dropped *d)
{
    memset(d, 0, sizeof *d);
    d->rng = RNG_START;
}

/* An empty place for a new drop, or else the oldest's. */
static DroppedItem *free_place(Dropped *d)
{
    DroppedItem *old = &d->d[0];
    int k;

    for (k = 0; k < DROPPED_MAX; k++) {
        if (!d->d[k].live)
            return &d->d[k];
        if (d->d[k].age > old->age)
            old = &d->d[k];
    }
    return old;
}

void dropped_pop(Dropped *d, float x, float y, float z, int id, int n)
{
    int k;

    if (n < 1 || id <= BLOCK_AIR || !item_slot_ok(id) || block_is_water(id))
        return;
    for (k = 0; k < DROPPED_MAX; k++) { /* join one near enough with room */
        DroppedItem *p = &d->d[k];
        float dx = p->x - x, dy = p->y - y, dz = p->z - z;

        if (p->live && p->id == id && !tool_is(id) && p->count + n <= item_count_max(id) /* bkt- */ &&
            dx * dx + dy * dy + dz * dz <= DROPPED_MERGE * DROPPED_MERGE) {
            p->count += n;
            return;
        }
    }
    while (n > 0) {
        DroppedItem *p = free_place(d);
        int most = item_count_max(id); /* a tool: one drop, its uses left (row 5-08) */
        int take = n < most ? n : most;

        memset(p, 0, sizeof *p);
        p->live = true;
        p->id = id;
        p->count = take;
        p->x = x;
        p->y = y;
        p->z = z;
        p->vx = (rnd(d) * 2.0f - 1.0f) * DROPPED_POP_SPEED;
        p->vy = DROPPED_HOP;
        p->vz = (rnd(d) * 2.0f - 1.0f) * DROPPED_POP_SPEED;
        p->t = -1.0f; /* not worked out yet */
        p->lit_age = DROPPED_LIGHT_REFRESH;
        n -= take;
    }
}

static int cell(float v)
{
    return (int)floorf(v);
}

/* fxs-: a solid block's cell, or a shaped block's boxes (body.h), so a
 * drop rests on a slab at its top (body_point_solid() says where). */
static bool solid_at(const World *w, float x, float y, float z)
{
    return body_point_solid(w, x, y, z, NULL);
}

/* A solid block level with the foot or the top of a drop with its foot at
 * height y, at (x, z). */
static bool blocked(const World *w, float x, float y, float z)
{
    return solid_at(w, x, y + EPS, z) || solid_at(w, x, y + DROPPED_SIZE - EPS, z);
}

/* One short move of drop p: x, then z, then y, each stopped by a solid
 * block (as particles.c moves a bit). */
static void move(DroppedItem *p, const World *w, float dt)
{
    const float r = DROPPED_SIZE * 0.5f;
    bool wet = block_is_water(world_get(w, cell(p->x), cell(p->y + r), cell(p->z)));
    float nx, nz, ny, top = 0.0f;

    if (wet) { /* settles slowly, and the water holds it still sideways */
        float keep = 1.0f - DROPPED_GROUND_STOP * dt;

        keep = keep < 0.0f ? 0.0f : keep;
        p->vx *= keep;
        p->vz *= keep;
        p->vy -= DROPPED_GRAVITY * 0.25f * dt;
        p->vy = p->vy < -DROPPED_SINK ? -DROPPED_SINK : p->vy;
    } else {
        p->vy -= DROPPED_GRAVITY * dt;
        p->vy = p->vy < -DROPPED_FALL_MAX ? -DROPPED_FALL_MAX : p->vy;
    }
    nx = p->x + p->vx * dt;
    if (blocked(w, nx + (p->vx > 0.0f ? r : -r), p->y, p->z))
        p->vx = 0.0f;
    else
        p->x = nx;
    nz = p->z + p->vz * dt;
    if (blocked(w, p->x, p->y, nz + (p->vz > 0.0f ? r : -r)))
        p->vz = 0.0f;
    else
        p->z = nz;
    ny = p->y + p->vy * dt;
    if (p->vy > 0.0f) {
        if (solid_at(w, p->x, ny + DROPPED_SIZE, p->z)) /* its top hit a ceiling */
            p->vy = 0.0f;
        else
            p->y = ny;
    } else if (body_point_solid(w, p->x, ny, p->z, &top)) {
        /* Landed on the top of a block: slide to a stop. */
        float keep = 1.0f - DROPPED_GROUND_STOP * dt;

        p->y = top;
        keep = keep < 0.0f ? 0.0f : keep;
        p->vx *= keep;
        p->vz *= keep;
        p->vy = 0.0f;
    } else {
        p->y = ny;
    }
}

static bool stale(const DroppedItem *p, const World *w)
{
    return p->lit_age >= DROPPED_LIGHT_REFRESH || p->lit_edits != w->torch_edits ||
           p->lit_at[0] != cell(p->x) || p->lit_at[1] != cell(p->y) || p->lit_at[2] != cell(p->z);
}

/* Work out again the torch light of DROPPED_LIGHTS_A_STEP stale drops at
 * most (light_world_level() searches thousands of cells), going round from
 * where the last step stopped so none waits for ever. */
static void relight(Dropped *d, const World *w)
{
    int i, done = 0, start = d->lit_next; /* lit_next moves as drops are lit */

    for (i = 0; i < DROPPED_MAX && done < DROPPED_LIGHTS_A_STEP; i++) {
        int k = (start + i) % DROPPED_MAX;
        DroppedItem *p = &d->d[k];

        if (!p->live || !stale(p, w))
            continue;
        p->lit_at[0] = cell(p->x);
        p->lit_at[1] = cell(p->y);
        p->lit_at[2] = cell(p->z);
        p->t = light_world_t(w, p->lit_at[0], p->lit_at[1], p->lit_at[2]); /* overnight 11-30: torch and sky */
        p->lit_edits = w->torch_edits;
        p->lit_age = 0.0f;
        done++;
        d->lit_next = (k + 1) % DROPPED_MAX;
    }
}

void dropped_step(Dropped *d, const World *w, float dt)
{
    int k;

    for (k = 0; k < DROPPED_MAX; k++) {
        DroppedItem *p = &d->d[k];
        float fast, sub, top = 0.0f;
        int n, s;

        if (!p->live)
            continue;
        if (!world_chunk(w, block_to_chunk(cell(p->x)), block_to_chunk(cell(p->z))))
            continue; /* its chunk is not loaded: it waits */
        p->age += dt;
        p->lit_age += dt;
        if (p->age >= DROPPED_LIFE || p->y < FLOOR_Y) {
            p->live = false;
            continue;
        }
        if (body_point_solid(w, p->x, p->y + EPS, p->z, &top)) { /* a block put on it: up out of it */
            p->y = top;
            p->vy = 0.0f;
        }
        /* Short enough moves that none passes through a block. */
        fast = fabsf(p->vx);
        fast = fabsf(p->vz) > fast ? fabsf(p->vz) : fast;
        fast = fabsf(p->vy) + DROPPED_GRAVITY * dt > fast ? fabsf(p->vy) + DROPPED_GRAVITY * dt : fast;
        n = (int)ceilf(fast * dt / STEP_MAX);
        n = n < 1 ? 1 : n;
        sub = dt / (float)n;
        for (s = 0; s < n; s++)
            move(p, w, sub);
    }
    relight(d, w);
}

int dropped_pickup(Dropped *d, Hotbar *hb, Bag *bag, float px, float py, float pz)
{
    int k, got = 0;

    for (k = 0; k < DROPPED_MAX; k++) {
        DroppedItem *p = &d->d[k];
        float dx = p->x - px, dz = p->z - pz;
        int g;

        if (!p->live || p->age < DROPPED_PICKUP_AFTER ||
            dx * dx + dz * dz > DROPPED_REACH * DROPPED_REACH || p->y < py - 0.5f ||
            p->y > py + PLAYER_HEIGHT + 0.5f)
            continue;
        g = item_give_n(hb, bag, p->id, p->count);
        p->count -= g;
        got += g;
        if (p->count <= 0)
            p->live = false;
    }
    return got;
}

int dropped_live(const Dropped *d)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        n += d->d[k].live;
    return n;
}

/* Item id's picture: a square facing the camera (rt, up), its middle at
 * (x, y, z). Returns MESH_FACE_VERTS. */
static int picture(MeshVertex *out, const float rt[3], const float up[3], float x, float y,
                   float z, int id, float t)
{
    static const signed char k_corner[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    const float s = DROPPED_ITEM_SIZE * 0.5f;
    float uv[4], rgb[3];
    int v;

    blocktex_tile_uv(item_tile(id), uv);
    dye_tint(id, rgb); /* dye-: the grey dye in its own colour; 1, 1, 1 else */
    for (v = 0; v < MESH_FACE_VERTS; v++) {
        const signed char *c = k_corner[k_order[v]];
        MeshVertex *o = &out[v];

        o->x = x + (c[0] * rt[0] + c[1] * up[0]) * s;
        o->y = y + (c[0] * rt[1] + c[1] * up[1]) * s;
        o->z = z + (c[0] * rt[2] + c[1] * up[2]) * s;
        o->u = c[0] < 0 ? uv[0] : uv[2];
        o->v = c[1] < 0 ? uv[1] : uv[3];
        o->r = rgb[0];
        o->g = rgb[1];
        o->b = rgb[2];
        o->t = t;
    }
    return MESH_FACE_VERTS;
}

/* A block's copy: mesh_block() of id shrunk to DROPPED_SIZE about the
 * middle of its foot, turned by angle a, its foot's middle at (x, y, z).
 * Returns the vertices written. */
static int copy(MeshVertex *out, float x, float y, float z, int id, float a, float t)
{
    float c = cosf(a), s = sinf(a);
    int n = mesh_block(out, 0.0f, 0.0f, 0.0f, id), v;

    for (v = 0; v < n; v++) {
        MeshVertex *o = &out[v];
        float lx = (o->x - 0.5f) * DROPPED_SIZE, lz = (o->z - 0.5f) * DROPPED_SIZE;

        o->x = x + lx * c - lz * s;
        o->y = y + o->y * DROPPED_SIZE;
        o->z = z + lx * s + lz * c;
        if (!block_emits_light(id)) /* a torch glows by itself (blk-: lanterns too) */
            o->t = t;
    }
    return n;
}

int dropped_build(const Dropped *d, const Camera *cam, MeshVertex out[DROPPED_VERTS_MAX])
{
    float f[3], rt[3], up[3];
    int k, n = 0;

    camera_forward(cam, f);
    rt[0] = cosf(cam->yaw);
    rt[1] = 0.0f;
    rt[2] = sinf(cam->yaw);
    up[0] = rt[1] * f[2] - rt[2] * f[1];
    up[1] = rt[2] * f[0] - rt[0] * f[2];
    up[2] = rt[0] * f[1] - rt[1] * f[0];
    for (k = 0; k < DROPPED_MAX; k++) {
        const DroppedItem *p = &d->d[k];
        float phase = (float)k * 0.7f; /* drops side by side do not turn together */
        float bob, t;

        if (!p->live)
            continue;
        bob = DROPPED_BOB * 0.5f * (1.0f + sinf(p->age * DROPPED_BOB_SPEED + phase));
        t = p->t < 0.0f ? 0.0f : p->t;
        if (item_is(p->id))
            n += picture(out + n, rt, up, p->x, p->y + bob + DROPPED_ITEM_SIZE * 0.5f, p->z,
                         p->id, t);
        else
            n += copy(out + n, p->x, p->y + bob, p->z, p->id, p->age * DROPPED_SPIN + phase, t);
    }
    return n;
}
