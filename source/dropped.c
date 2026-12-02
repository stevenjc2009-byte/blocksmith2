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

/* The camera's right and up, and the drop at which it is drawn. */
typedef struct {
    float rt[3], up[3];
    float x, y, z, t, c, s;
} Look;

/* Item id's picture's corner n (0 to 3): of a square facing the camera,
 * its middle at (x, y, z). */
static void picture(MeshVertex *o, const Look *l, const float uv[4], const float rgb[3], int n)
{
    static const signed char k_corner[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    const float s = DROPPED_ITEM_SIZE * 0.5f;
    const signed char *c = k_corner[n];

    o->x = l->x + (c[0] * l->rt[0] + c[1] * l->up[0]) * s;
    o->y = l->y + DROPPED_ITEM_SIZE * 0.5f + (c[0] * l->rt[1] + c[1] * l->up[1]) * s;
    o->z = l->z + (c[0] * l->rt[2] + c[1] * l->up[2]) * s;
    o->u = c[0] < 0 ? uv[0] : uv[2];
    o->v = c[1] < 0 ? uv[1] : uv[3];
    o->r = rgb[0];
    o->g = rgb[1];
    o->b = rgb[2];
    o->t = l->t;
}

/* A vertex of a block's mesh_block() turned into its copy's: shrunk to
 * DROPPED_SIZE about the middle of its foot, turned, its foot's middle at
 * (x, y, z); glows: a torch glows by itself (blk-: lanterns too). */
static void copy(MeshVertex *o, const Look *l, bool glows)
{
    float lx = (o->x - 0.5f) * DROPPED_SIZE, lz = (o->z - 0.5f) * DROPPED_SIZE;

    o->x = l->x + lx * l->c - lz * l->s;
    o->y = l->y + o->y * DROPPED_SIZE;
    o->z = l->z + lx * l->s + lz * l->c;
    if (!glows)
        o->t = l->t;
}

static void look_start(Look *l, const Camera *cam)
{
    float f[3];

    camera_forward(cam, f);
    l->rt[0] = cosf(cam->yaw);
    l->rt[1] = 0.0f;
    l->rt[2] = sinf(cam->yaw);
    l->up[0] = l->rt[1] * f[2] - l->rt[2] * f[1];
    l->up[1] = l->rt[2] * f[0] - l->rt[0] * f[2];
    l->up[2] = l->rt[0] * f[1] - l->rt[1] * f[0];
}

/* Drop k's place, light and turn. */
static void look_at(Look *l, const DroppedItem *p, int k)
{
    float phase = (float)k * 0.7f; /* drops side by side do not turn together */
    float a = p->age * DROPPED_SPIN + phase;

    l->x = p->x;
    l->y = p->y + DROPPED_BOB * 0.5f * (1.0f + sinf(p->age * DROPPED_BOB_SPEED + phase));
    l->z = p->z;
    l->t = p->t < 0.0f ? 0.0f : p->t;
    if (!item_is(p->id)) {
        l->c = cosf(a);
        l->s = sinf(a);
    }
}

int dropped_build(const Dropped *d, const Camera *cam, MeshVertex out[DROPPED_VERTS_MAX])
{
    static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    Look l;
    int k, v, n = 0;

    look_start(&l, cam);
    for (k = 0; k < DROPPED_MAX; k++) {
        const DroppedItem *p = &d->d[k];
        float uv[4], rgb[3];
        int m = MESH_FACE_VERTS;

        if (!p->live)
            continue;
        look_at(&l, p, k);
        if (item_is(p->id)) {
            blocktex_tile_uv(item_tile(p->id), uv);
            dye_tint(p->id, rgb); /* dye-: the grey dye in its own colour; 1, 1, 1 else */
            for (v = 0; v < m; v++)
                picture(out + n + v, &l, uv, rgb, k_order[v]);
        } else {
            m = mesh_block(out + n, 0.0f, 0.0f, 0.0f, p->id);
            for (v = 0; v < m; v++)
                copy(out + n + v, &l, block_emits_light(p->id));
        }
        n += m;
    }
    return n;
}

int dropped_pack(const Dropped *d, const Camera *cam, const PackSpot *s, PackedVertex *out)
{
    MeshVertex m[MESH_ITEM_VERTS];
    Look l;
    int k, v, n = 0;

    look_start(&l, cam);
    for (k = 0; k < DROPPED_MAX; k++) {
        const DroppedItem *p = &d->d[k];
        float uv[4], rgb[3];
        int count, f;

        if (!p->live || !pack_spot_takes(s, p->x, p->y, p->z))
            continue;
        look_at(&l, p, k);
        if (item_is(p->id)) {
            blocktex_tile_uv(item_tile(p->id), uv);
            dye_tint(p->id, rgb);
            for (v = 0; v < MESH_QUAD_VERTS; v++) {
                picture(&m[0], &l, uv, rgb, v);
                pack_spot_look(&m[0], out + n + v);
                pack_spot_place(s, &m[0], out + n + v);
            }
            n += MESH_QUAD_VERTS;
            continue;
        }
        count = mesh_block(m, 0.0f, 0.0f, 0.0f, p->id);
        for (f = 0; f < count; f += MESH_FACE_VERTS)
            for (v = 0; v < MESH_QUAD_VERTS; v++)
                copy(&m[f + k_mesh_pack_corner[v]], &l, block_emits_light(p->id));
        n += mesh_pack_spot(m, count, s, out + n);
    }
    return n / MESH_QUAD_VERTS;
}
