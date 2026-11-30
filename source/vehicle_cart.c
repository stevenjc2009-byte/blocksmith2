#include "vehicle.h"

#include <math.h>

#include "block.h"
#include "rail.h"
#include "vehicle_internal.h"

/* A minecart (row 6-06b, vehicle.h): along its track, or off it as a box
 * that falls and slides. Split from vehicle.c (400-line rule). */

static int down(float v)
{
    return (int)floorf(v);
}

/* The middle of the edge of cell (x, y, z) on side f, at height y + dy. */
static void edge(int x, int y, int z, int f, float dy, float *ex, float *ey, float *ez)
{
    *ex = (float)x + 0.5f + 0.5f * (float)block_face_dx(f);
    *ey = (float)y + dy;
    *ez = (float)z + 0.5f + 0.5f * (float)block_face_dz(f);
}

/* Where the track in the cart's cell starts and ends: its `from` and `to`
 * edges, the high end of a slope a block up. */
static void track(const Vehicle *v, const World *w, float a[3], float b[3])
{
    int rise = rail_rise(world_get(w, v->rx, v->ry, v->rz));

    edge(v->rx, v->ry, v->rz, v->from, v->from == rise ? 1.0f : 0.0f, &a[0], &a[1], &a[2]);
    edge(v->rx, v->ry, v->rz, v->to, v->to == rise ? 1.0f : 0.0f, &b[0], &b[1], &b[2]);
}

static float length(const float a[3], const float b[3])
{
    float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];

    return sqrtf(dx * dx + dy * dy + dz * dz);
}

/* Put the cart where it is along its track, facing the way it runs. */
static void place_on_track(Vehicle *v, const World *w)
{
    float a[3], b[3];

    track(v, w, a, b);
    v->x = a[0] + (b[0] - a[0]) * v->t;
    v->y = a[1] + (b[1] - a[1]) * v->t;
    v->z = a[2] + (b[2] - a[2]) * v->t;
    v->yaw = atan2f(b[0] - a[0], -(b[2] - a[2]));
    v->vx = v->vy = v->vz = 0.0f;
}

bool vehicle_cart_onto(Vehicle *v, const World *w, int x, int y, int z)
{
    int b = world_get(w, x, y, z), e0, e1;
    float fx = sinf(v->yaw), fz = -cosf(v->yaw);

    if (!block_is_rail(b))
        return false;
    e0 = rail_end(b, 0);
    e1 = rail_end(b, 1);
    /* Run toward the end nearer the way it faces. */
    if ((float)block_face_dx(e1) * fx + (float)block_face_dz(e1) * fz <
        (float)block_face_dx(e0) * fx + (float)block_face_dz(e0) * fz) {
        int k = e0;

        e0 = e1;
        e1 = k;
    }
    v->on_rail = true;
    v->rx = x;
    v->ry = y;
    v->rz = z;
    v->from = e0;
    v->to = e1;
    v->t = 0.5f;
    v->speed = sqrtf(v->vx * v->vx + v->vz * v->vz);
    place_on_track(v, w);
    return true;
}

/* The cart's rail is gone, or no longer runs its way: off the track,
 * keeping its speed. */
static void derail(Vehicle *v)
{
    float fx = sinf(v->yaw), fz = -cosf(v->yaw);

    v->on_rail = false;
    v->vx = fx * v->speed;
    v->vz = fz * v->speed;
    v->vy = 0.0f;
    v->speed = 0.0f;
}

static void reverse(Vehicle *v)
{
    int k = v->from;

    v->from = v->to;
    v->to = k;
    v->t = 1.0f - v->t;
    v->speed = -v->speed;
}

static void cart_rail_step(Vehicle *v, const World *w, float push, float dt)
{
    int b = world_get(w, v->rx, v->ry, v->rz);
    float a[3], e[3], len, d;

    if (!rail_has_end(b, v->from) || !rail_has_end(b, v->to)) {
        /* Reshaped under it (a rail laid beside, rail_lay()): back on
         * the same cell's new shape, or off. */
        float s = v->speed, t = v->t;

        if (!vehicle_cart_onto(v, w, v->rx, v->ry, v->rz)) {
            derail(v);
            return;
        }
        v->speed = s; /* its speed and place along, not the stop onto() starts from */
        v->t = t;
    }
    track(v, w, a, e);
    len = length(a, e);
    v->speed += push * VEHICLE_CART_PUSH * dt;
    v->speed -= VEHICLE_CART_SLOPE * (e[1] - a[1]) / len * dt; /* up slows it, down speeds it */
    if (v->speed > 0.0f) /* friction, toward a stop */
        v->speed = v->speed > VEHICLE_CART_FRICTION * dt ? v->speed - VEHICLE_CART_FRICTION * dt : 0.0f;
    else if (v->speed < 0.0f)
        v->speed = -v->speed > VEHICLE_CART_FRICTION * dt ? v->speed + VEHICLE_CART_FRICTION * dt : 0.0f;
    if (v->speed < 0.0f) /* runs back the way it came */
        reverse(v);
    if (v->speed > VEHICLE_CART_SPEED)
        v->speed = VEHICLE_CART_SPEED;
    d = v->speed * dt;
    while (d > 0.0f) {
        float left;
        int nx, ny, nz, nb;

        track(v, w, a, e);
        len = length(a, e);
        left = (1.0f - v->t) * len;
        if (d < left) {
            v->t += d / len;
            break;
        }
        d -= left;
        v->t = 1.0f;
        if (!rail_link(w, v->rx, v->ry, v->rz, v->to, &nx, &ny, &nz)) {
            v->speed = 0.0f; /* the end of the track */
            break;
        }
        nb = world_get(w, nx, ny, nz);
        v->rx = nx;
        v->ry = ny;
        v->rz = nz;
        v->from = v->to ^ 1; /* FACE_* pairs: the side it comes in by */
        v->to = rail_end(nb, 0) == v->from ? rail_end(nb, 1) : rail_end(nb, 0);
        v->t = 0.0f;
    }
    place_on_track(v, w);
}

void vehicle_cart_step(Vehicle *v, const World *w, float push, float dt)
{
    bool ground;

    if (v->on_rail) {
        cart_rail_step(v, w, push, dt);
        return;
    }
    ground = vehicle_fall(v, w, dt);
    if (ground)
        vehicle_slow(v, VEHICLE_CART_STOP, dt);
    vehicle_slide(v, w, dt);
    /* On a rail's cell, low enough to sit on it: onto the track. */
    if (v->vy <= 0.0f && v->y - (float)down(v->y + EPS) < 0.5f)
        vehicle_cart_onto(v, w, down(v->x), down(v->y + EPS), down(v->z));
}
