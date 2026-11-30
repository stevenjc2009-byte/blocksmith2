#include "ride.h"

#include <math.h>
#include <string.h>

#include "block.h"
#include "item.h"
#include "walk.h"

/* Putting down, riding and breaking boats and minecarts (row 6-06c,
 * ride.h). */

static int down(float v)
{
    return (int)floorf(v);
}

void rides_init(Rides *r)
{
    vehicles_init(&r->vs);
    r->riding = -1;
}

int ride_kind(int item)
{
    return item == ITEM_BOAT ? VEHICLE_BOAT : item == ITEM_MINECART ? VEHICLE_CART : VEHICLE_NONE;
}

int ride_item(int kind)
{
    return kind == VEHICLE_BOAT ? ITEM_BOAT : kind == VEHICLE_CART ? ITEM_MINECART : 0;
}

/* A boat on the first water along the look, nearer than `stop`: -1 if
 * there is none, or it does not fit there; -2 if there is no water. */
static int boat_on_water(Rides *r, const World *w, const float o[3], const float d[3], float stop,
                         float yaw)
{
    float t;

    for (t = 0.0f; t <= stop; t += RIDE_WATER_STEP) {
        int x = down(o[0] + d[0] * t), y = down(o[1] + d[1] * t), z = down(o[2] + d[2] * t);
        Vehicle probe;
        float surface, bx = (float)x + 0.5f, bz = (float)z + 0.5f, by;

        if (!block_is_water(world_get(w, x, y, z)))
            continue;
        memset(&probe, 0, sizeof probe);
        probe.kind = VEHICLE_BOAT;
        probe.x = bx;
        probe.y = (float)y;
        probe.z = bz;
        if (!vehicle_in_water(w, &probe, &surface))
            return -1;
        by = surface - VEHICLE_BOAT_DRAFT;
        if (!vehicle_fits(w, VEHICLE_BOAT, bx, by, bz))
            return -1;
        return vehicle_add(&r->vs, w, VEHICLE_BOAT, bx, by, bz, yaw);
    }
    return -2;
}

int ride_place(Rides *r, const World *w, int item, float ox, float oy, float oz, float dx, float dy,
               float dz, float yaw, const RayHit *hit)
{
    int kind = ride_kind(item);

    if (kind == VEHICLE_BOAT) {
        float o[3] = { ox, oy, oz }, d[3] = { dx, dy, dz };
        float stop = hit != NULL && hit->dist < RAY_REACH ? hit->dist : RAY_REACH;
        int i = boat_on_water(r, w, o, d, stop, yaw);
        float bx, by, bz;

        if (i != -2)
            return i;
        if (hit == NULL || hit->face != FACE_POS_Y)
            return -1;
        /* On top of a solid block, or in a cell the player walks through
         * (tall grass, a torch's) on whatever is under it. */
        bx = (float)hit->x + 0.5f;
        bz = (float)hit->z + 0.5f;
        by = player_solid(w, hit->x, hit->y, hit->z) ? (float)(hit->y + 1) : (float)hit->y;
        if (!vehicle_fits(w, VEHICLE_BOAT, bx, by, bz))
            return -1;
        return vehicle_add(&r->vs, w, VEHICLE_BOAT, bx, by, bz, yaw);
    }
    if (kind == VEHICLE_CART && hit != NULL && block_is_rail(world_get(w, hit->x, hit->y, hit->z)))
        return vehicle_add(&r->vs, w, VEHICLE_CART, (float)hit->x + 0.5f, (float)hit->y,
                           (float)hit->z + 0.5f, yaw);
    return -1;
}

bool ride_hit(Rides *r, const World *w, int i, Player *p)
{
    Vehicle *v;

    if (i < 0 || i >= VEHICLE_MAX || r->vs.v[i].kind == VEHICLE_NONE)
        return false;
    v = &r->vs.v[i];
    v->hits++;
    v->since_hit = 0.0f;
    if (v->hits < RIDE_HITS)
        return false;
    if (r->riding == i)
        ride_get_off(r, w, p);
    vehicle_remove(&r->vs, i);
    return true;
}

bool ride_get_on(Rides *r, int i, Player *p)
{
    if (r->riding >= 0 || i < 0 || i >= VEHICLE_MAX || r->vs.v[i].kind == VEHICLE_NONE)
        return false;
    r->riding = i;
    ride_seat(r, p);
    return true;
}

void ride_seat(const Rides *r, Player *p)
{
    const Vehicle *v;

    if (r->riding < 0)
        return;
    v = &r->vs.v[r->riding];
    p->x = v->x;
    p->y = v->y - (v->kind == VEHICLE_BOAT ? RIDE_BOAT_SEAT : RIDE_CART_SEAT);
    p->z = v->z;
    p->vy = 0.0f;
    p->on_ground = true;
}

void ride_get_off(Rides *r, const World *w, Player *p)
{
    const Vehicle *v;
    float fx, fz, gap, high;
    /* Right, left, in front, behind: (along the way it faces, to its right). */
    static const signed char k_spot[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };
    int k, up;

    if (r->riding < 0)
        return;
    v = &r->vs.v[r->riding];
    r->riding = -1;
    fx = sinf(v->yaw);
    fz = -cosf(v->yaw);
    gap = vehicle_half(v->kind) + PLAYER_HALF + 0.05f;
    high = vehicle_high(v->kind);
    for (up = 0; up <= 1; up++) /* level with it, then a step up */
        for (k = 0; k < 4; k++) {
            float a = (float)k_spot[k][0] * gap, s = (float)k_spot[k][1] * gap;
            float x = v->x + a * fx - s * fz, z = v->z + a * fz + s * fx, y = v->y + (float)up;

            if (player_fits(w, x, y, z)) {
                p->x = x;
                p->y = y;
                p->z = z;
                p->vy = 0.0f;
                p->on_ground = false;
                return;
            }
        }
    p->x = v->x;
    p->z = v->z;
    p->y = player_fits(w, v->x, v->y + high, v->z) ? v->y + high : v->y;
    p->vy = 0.0f;
    p->on_ground = false;
}

float ride_pad(int pad)
{
    float f;

    if (pad <= WALK_PAD_DEAD && pad >= -WALK_PAD_DEAD)
        return 0.0f;
    f = (float)pad / (float)WALK_PAD_FULL;
    return f > 1.0f ? 1.0f : f < -1.0f ? -1.0f : f;
}

void ride_controls(const Vehicle *v, float up, float right, float cam_yaw, float *push, float *turn)
{
    if (v->kind == VEHICLE_BOAT) {
        *push = up;
        *turn = right;
        return;
    }
    *push = up * cosf(cam_yaw - v->yaw); /* forward along the track, as seen */
    *turn = 0.0f;
}
