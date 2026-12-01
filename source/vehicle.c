#include "vehicle.h"

#include <math.h>
#include <string.h>

#include "block.h"
#include "body.h"
#include "chunk.h"
#include "player.h"
#include "vehicle_internal.h"
#include "water.h"

#define HALF_TURN 3.1415927f
#define PIECE 0.4f       /* longest single move: under half a block, so nothing is passed through */
#define HIT_FORGET 2.0f  /* seconds after which hits taken wear off */

static int down(float v)
{
    return (int)floorf(v);
}

float vehicle_half(int kind)
{
    return kind == VEHICLE_BOAT ? VEHICLE_BOAT_HALF : VEHICLE_CART_HALF;
}

float vehicle_high(int kind)
{
    return kind == VEHICLE_BOAT ? VEHICLE_BOAT_HIGH : VEHICLE_CART_HIGH;
}

void vehicles_init(Vehicles *vs)
{
    memset(vs, 0, sizeof *vs);
}

int vehicles_live(const Vehicles *vs)
{
    int i, n = 0;

    for (i = 0; i < VEHICLE_MAX; i++)
        n += vs->v[i].kind != VEHICLE_NONE;
    return n;
}

/* Does the vehicle's box, bottom middle at (x, y, z), touch anything the
 * player could not walk through (fxs-: as the player meets it, body.h: a
 * shaped block's own boxes)? With edge, as body_box_hits(). */
static bool hits_edge(const World *w, int kind, float x, float y, float z, int axis, int dir, float *edge)
{
    float h = vehicle_half(kind);
    float lo[3] = { x - h, y, z - h }, hi[3] = { x + h, y + vehicle_high(kind), z + h };

    return body_box_hits(w, lo, hi, axis, dir, edge);
}

static bool hits(const World *w, int kind, float x, float y, float z)
{
    return hits_edge(w, kind, x, y, z, 0, 0, NULL);
}

/* Move along one axis (0 x, 1 y, 2 z) by d, in pieces; stops short of
 * what is in the way. True if it was stopped. */
static bool move_axis(Vehicle *v, const World *w, int axis, float d)
{
    while (d != 0.0f) {
        float s = d > PIECE ? PIECE : d < -PIECE ? -PIECE : d;
        float x = v->x + (axis == 0 ? s : 0.0f), y = v->y + (axis == 1 ? s : 0.0f), z = v->z + (axis == 2 ? s : 0.0f);
        float edge = 0.0f;

        if (hits_edge(w, v->kind, x, y, z, axis, s > 0.0f ? 1 : -1, &edge)) {
            /* Stop flush against what is in the way: the box's near side
             * on its face (fxs-: a cell's, or a slab's top). */
            float *p = axis == 0 ? &v->x : axis == 1 ? &v->y : &v->z;
            float lo = axis == 1 ? 0.0f : -vehicle_half(v->kind);
            float hi = axis == 1 ? vehicle_high(v->kind) : vehicle_half(v->kind);
            float f = s > 0.0f ? edge - hi : edge - lo;
            float was = *p;

            if (s > 0.0f ? f >= was && f <= was + s : f <= was && f >= was + s) {
                *p = f;
                if (hits(w, v->kind, v->x, v->y, v->z))
                    *p = was;
            }
            return true;
        }
        v->x = x;
        v->y = y;
        v->z = z;
        d -= s;
    }
    return false;
}

bool vehicle_fits(const World *w, int kind, float x, float y, float z)
{
    return !hits(w, kind, x, y, z);
}

bool vehicle_in_water(const World *w, const Vehicle *v, float *surface)
{
    Player p;

    p.x = v->x;
    p.y = v->y;
    p.z = v->z;
    p.vy = 0.0f;
    p.on_ground = false;
    return player_in_water(w, &p, surface);
}

/* Fall, or rest on what is under it. True if it is resting. */
bool vehicle_fall(Vehicle *v, const World *w, float dt)
{
    v->vy -= VEHICLE_GRAVITY * dt;
    if (v->vy < -VEHICLE_FALL_MAX)
        v->vy = -VEHICLE_FALL_MAX;
    if (move_axis(v, w, 1, v->vy * dt)) {
        bool ground = v->vy < 0.0f;

        v->vy = 0.0f;
        return ground;
    }
    return false;
}

void vehicle_slide(Vehicle *v, const World *w, float dt)
{
    if (move_axis(v, w, 0, v->vx * dt))
        v->vx = 0.0f;
    if (move_axis(v, w, 2, v->vz * dt))
        v->vz = 0.0f;
}

/* Take speed off (vx, vz) at `rate` blocks a second, a second, to 0. */
void vehicle_slow(Vehicle *v, float rate, float dt)
{
    float s = sqrtf(v->vx * v->vx + v->vz * v->vz), k;

    if (s <= rate * dt) {
        v->vx = v->vz = 0.0f;
        return;
    }
    k = (s - rate * dt) / s;
    v->vx *= k;
    v->vz *= k;
}

/* yaw kept within a half turn either way, as the file keeps it
 * (save_vehicles.h); the camera's runs 0 to a whole turn. */
static float half_turns(float yaw)
{
    if (!(fabsf(yaw) < 100.0f))
        return 0.0f; /* a NaN or worse: facing north */
    while (yaw > HALF_TURN)
        yaw -= 2.0f * HALF_TURN;
    while (yaw < -HALF_TURN)
        yaw += 2.0f * HALF_TURN;
    return yaw;
}

static void boat_step(Vehicle *v, const World *w, float push, float turn, float dt)
{
    float surface, fx, fz, along, side, top, keep;
    bool wet = vehicle_in_water(w, v, &surface);

    v->yaw = half_turns(v->yaw + turn * VEHICLE_BOAT_TURN * dt);
    fx = sinf(v->yaw); /* camera.h: yaw 0 looks along -z */
    fz = -cosf(v->yaw);
    along = v->vx * fx + v->vz * fz;
    side = v->vx * fz - v->vz * fx; /* right of the way it faces is (-fz, fx) */
    along += push * VEHICLE_BOAT_PUSH * dt;
    /* Water lets go of a share of the speed each second; the side
     * slips away faster (a keel), so the boat goes where it points. */
    keep = 1.0f - (wet ? VEHICLE_BOAT_DRAG : 4.0f) * dt;
    along *= keep < 0.0f ? 0.0f : keep;
    keep = 1.0f - 6.0f * dt;
    side *= keep < 0.0f ? 0.0f : keep;
    top = wet ? VEHICLE_BOAT_SPEED : VEHICLE_BOAT_LAND;
    if (along > top)
        along = top;
    if (along < -top * 0.5f) /* backs up at half speed */
        along = -top * 0.5f;
    v->vx = along * fx + side * fz;
    v->vz = along * fz - side * fx;
    if (wet) { /* settle on the water line, as the player floats (player.h) */
        float want = (surface - VEHICLE_BOAT_DRAFT - v->y) * 4.0f, k = 12.0f * dt;

        if (want > 3.0f)
            want = 3.0f;
        if (want < -3.0f)
            want = -3.0f;
        v->vy += (want - v->vy) * (k > 1.0f ? 1.0f : k);
        if (move_axis(v, w, 1, v->vy * dt))
            v->vy = 0.0f;
    } else {
        vehicle_fall(v, w, dt);
    }
    vehicle_slide(v, w, dt);
}


void vehicle_step(Vehicle *v, const World *w, float push, float turn, float dt)
{
    if (dt <= 0.0f)
        return;
    v->since_hit += dt;
    if (v->since_hit > HIT_FORGET)
        v->hits = 0;
    if (v->kind == VEHICLE_BOAT)
        boat_step(v, w, push, turn, dt);
    else if (v->kind == VEHICLE_CART)
        vehicle_cart_step(v, w, push, dt);
}

void vehicles_step(Vehicles *vs, const World *w, int ridden, float dt)
{
    int i;

    for (i = 0; i < VEHICLE_MAX; i++)
        if (i != ridden && vs->v[i].kind != VEHICLE_NONE &&
            /* Still where its land is not loaded: there a rail reads as air. */
            world_chunk(w, block_to_chunk(down(vs->v[i].x)), block_to_chunk(down(vs->v[i].z))))
            vehicle_step(&vs->v[i], w, 0.0f, 0.0f, dt);
}

int vehicle_add(Vehicles *vs, const World *w, int kind, float x, float y, float z, float yaw)
{
    int i;

    if (kind != VEHICLE_BOAT && kind != VEHICLE_CART)
        return -1;
    for (i = 0; i < VEHICLE_MAX; i++)
        if (vs->v[i].kind == VEHICLE_NONE) {
            Vehicle *v = &vs->v[i];

            memset(v, 0, sizeof *v);
            v->kind = kind;
            v->x = x;
            v->y = y;
            v->z = z;
            v->yaw = half_turns(yaw);
            v->since_hit = HIT_FORGET;
            v->light = -1.0f;
            if (kind == VEHICLE_CART)
                vehicle_cart_onto(v, w, down(x), down(y + EPS), down(z));
            return i;
        }
    return -1;
}

void vehicle_remove(Vehicles *vs, int i)
{
    if (i >= 0 && i < VEHICLE_MAX)
        memset(&vs->v[i], 0, sizeof vs->v[i]);
}

/* Where along the ray it enters the box, if it does within reach. */
static bool ray_box(float o[3], float d[3], float lo[3], float hi[3], float reach, float *at)
{
    float t0 = 0.0f, t1 = reach;
    int k;

    for (k = 0; k < 3; k++) {
        if (fabsf(d[k]) < 1e-6f) {
            if (o[k] < lo[k] || o[k] > hi[k])
                return false;
        } else {
            float a = (lo[k] - o[k]) / d[k], b = (hi[k] - o[k]) / d[k];

            if (a > b) {
                float s = a;

                a = b;
                b = s;
            }
            if (a > t0)
                t0 = a;
            if (b < t1)
                t1 = b;
            if (t0 > t1)
                return false;
        }
    }
    *at = t0;
    return true;
}

int vehicle_ray(const Vehicles *vs, float ox, float oy, float oz, float dx, float dy, float dz, float reach,
                float *dist)
{
    float o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz }, best = reach;
    int i, hit = -1;

    for (i = 0; i < VEHICLE_MAX; i++) {
        const Vehicle *v = &vs->v[i];
        float h, lo[3], hi[3], at;

        if (v->kind == VEHICLE_NONE)
            continue;
        h = vehicle_half(v->kind);
        lo[0] = v->x - h;
        lo[1] = v->y;
        lo[2] = v->z - h;
        hi[0] = v->x + h;
        hi[1] = v->y + vehicle_high(v->kind);
        hi[2] = v->z + h;
        if (ray_box(o, d, lo, hi, best, &at)) {
            best = at;
            hit = i;
        }
    }
    if (hit >= 0 && dist != NULL)
        *dist = best;
    return hit;
}
