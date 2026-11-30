#include "save_vehicles.h"

#include <math.h>
#include <string.h>

#include "block.h"
#include "save_internal.h"
#include "save_io.h"
#include "world_coords.h"

/* vehicles.dat's packing and reading (save_vehicles.h). */

#define VEHICLES_VERSION 1u
#define HALF_TURN 3.1415927f
#define MARK_RAIL 1u
#define MARK_RIDDEN 2u

static uint8_t s_buf[SAVE_VEHICLES_MAX]; /* one file read at a time */

static bool speed_ok(float s)
{
    return fabsf(s) < SAVE_VEHICLE_FAST; /* a NaN fails */
}

/* Values a vehicle can have (save_vehicles_ok()). A NaN or infinity fails
 * every test. */
static bool values_ok(const Vehicle *v)
{
    if ((v->kind != VEHICLE_BOAT && v->kind != VEHICLE_CART) || !(fabsf(v->x) < SAVE_VEHICLE_FAR) ||
        !(fabsf(v->z) < SAVE_VEHICLE_FAR) || !(v->y >= 0.0f) || !(v->y <= (float)WORLD_HEIGHT) ||
        !(fabsf(v->yaw) <= HALF_TURN) || !speed_ok(v->vx) || !speed_ok(v->vy) || !speed_ok(v->vz))
        return false;
    if (!v->on_rail)
        return v->from == 0 && v->to == 0 && v->rx == 0 && v->ry == 0 && v->rz == 0 && v->t == 0.0f &&
               v->speed == 0.0f;
    return v->kind == VEHICLE_CART && v->from >= 0 && v->from < FACE_COUNT && v->to >= 0 &&
           v->to < FACE_COUNT && v->from != v->to && fabsf((float)v->rx) < SAVE_VEHICLE_FAR &&
           fabsf((float)v->rz) < SAVE_VEHICLE_FAR && v->ry >= 0 && v->ry < WORLD_HEIGHT && v->t >= 0.0f &&
           v->t <= 1.0f && v->speed >= 0.0f && v->speed <= VEHICLE_CART_SPEED;
}

/* What the file keeps of v: off a track, its track values zeroed. */
static Vehicle as_kept(const Vehicle *v)
{
    Vehicle k;

    memset(&k, 0, sizeof k);
    k.kind = v->kind;
    k.x = v->x;
    k.y = v->y;
    k.z = v->z;
    k.yaw = v->yaw;
    k.vx = v->vx;
    k.vy = v->vy;
    k.vz = v->vz;
    k.on_rail = v->on_rail;
    if (v->on_rail) {
        k.from = v->from;
        k.to = v->to;
        k.rx = v->rx;
        k.ry = v->ry;
        k.rz = v->rz;
        k.t = v->t;
        k.speed = v->speed;
    }
    return k;
}

static bool kept(const Vehicle *v)
{
    Vehicle k = as_kept(v);

    return v->kind != VEHICLE_NONE && values_ok(&k);
}

static int kept_count(const Rides *r)
{
    int i, n = 0;

    for (i = 0; i < VEHICLE_MAX; i++)
        n += kept(&r->vs.v[i]);
    return n;
}

size_t save_vehicles_size(const Rides *r)
{
    return SAVE_VEHICLES_SIZE(kept_count(r));
}

size_t save_vehicles_pack(const Rides *r, uint8_t *out)
{
    size_t size = save_vehicles_size(r);
    uint8_t *p = out + 12;
    int i;

    put32(out + 8, (uint32_t)kept_count(r));
    for (i = 0; i < VEHICLE_MAX; i++) {
        Vehicle k;

        if (!kept(&r->vs.v[i]))
            continue;
        k = as_kept(&r->vs.v[i]);
        p[0] = (uint8_t)k.kind;
        p[1] = (uint8_t)((k.on_rail ? MARK_RAIL : 0u) | (r->riding == i ? MARK_RIDDEN : 0u));
        p[2] = (uint8_t)k.from;
        p[3] = (uint8_t)k.to;
        put_float(p + 4, k.x);
        put_float(p + 8, k.y);
        put_float(p + 12, k.z);
        put_float(p + 16, k.yaw);
        put_float(p + 20, k.vx);
        put_float(p + 24, k.vy);
        put_float(p + 28, k.vz);
        put32(p + 32, (uint32_t)k.rx);
        put32(p + 36, (uint32_t)k.ry);
        put32(p + 40, (uint32_t)k.rz);
        put_float(p + 44, k.t);
        put_float(p + 48, k.speed);
        p += SAVE_VEHICLE_BYTES;
    }
    seal_as(out, size, "BS2V", VEHICLES_VERSION);
    return size;
}

/* One vehicle's bytes into v; its marks into *marks. */
static void read_one(const uint8_t *p, Vehicle *v, unsigned *marks)
{
    memset(v, 0, sizeof *v);
    v->kind = p[0];
    *marks = p[1];
    v->on_rail = (p[1] & MARK_RAIL) != 0;
    v->from = p[2];
    v->to = p[3];
    v->x = get_float(p + 4);
    v->y = get_float(p + 8);
    v->z = get_float(p + 12);
    v->yaw = get_float(p + 16);
    v->vx = get_float(p + 20);
    v->vy = get_float(p + 24);
    v->vz = get_float(p + 28);
    v->rx = (int32_t)get32(p + 32);
    v->ry = (int32_t)get32(p + 36);
    v->rz = (int32_t)get32(p + 40);
    v->t = get_float(p + 44);
    v->speed = get_float(p + 48);
}

bool save_vehicles_ok(const uint8_t *in, long n)
{
    uint32_t count, i;
    int ridden = 0;

    if (n < (long)SAVE_VEHICLES_SIZE(0))
        return false;
    count = get32(in + 8);
    if (count > VEHICLE_MAX || n != (long)SAVE_VEHICLES_SIZE(count) ||
        !sealed_as(in, (size_t)n, "BS2V", VEHICLES_VERSION))
        return false;
    for (i = 0; i < count; i++) {
        Vehicle v;
        unsigned marks;

        read_one(in + 12 + i * SAVE_VEHICLE_BYTES, &v, &marks);
        if (marks > (MARK_RAIL | MARK_RIDDEN) || !values_ok(&v))
            return false;
        ridden += (marks & MARK_RIDDEN) != 0;
    }
    return ridden <= 1;
}

bool save_vehicles_unpack(const uint8_t *in, long n, Rides *r)
{
    uint32_t count, i;

    if (!save_vehicles_ok(in, n))
        return false;
    rides_init(r);
    count = get32(in + 8);
    for (i = 0; i < count; i++) {
        Vehicle *v = &r->vs.v[i];
        unsigned marks;

        read_one(in + 12 + i * SAVE_VEHICLE_BYTES, v, &marks);
        v->light = -1.0f; /* worked out again, as a new one's */
        v->since_hit = 2.0f;
        if (marks & MARK_RIDDEN)
            r->riding = (int)i;
    }
    return true;
}

static bool file_ok(const uint8_t *buf, long n, void *arg)
{
    (void)arg;
    return save_vehicles_ok(buf, n);
}

bool save_vehicles_read(const SaveWorld *sw, Rides *r)
{
    char path[SAVE_PATH_MAX];
    long n;

    rides_init(r);
    if (!save_join(path, sw->dir, "vehicles.dat"))
        return false;
    n = save_read_file(path, s_buf, sizeof s_buf, file_ok, NULL);
    return n >= 0 && save_vehicles_unpack(s_buf, n, r);
}
