#include <3ds.h>
#include <math.h>

#include "controls.h"
#include "creature.h"
#include "gpu.h"
#include "gpu_pipe.h"
#include "hand.h"
#include "sfx.h"
#include "sound.h"
#include "survive_horse.h"
#include "survive_ride.h"
#include "use.h"
#include "vehicle_mesh.h"

/* Boats and minecarts in the game (row 6-06c, survive_ride.h). */

static Rides s_rides;
static bool s_started;
static MeshVertex *s_verts; /* VEHICLES_VERTS_MAX, linear memory, made on first use */
static FrameMem s_verts_mem; /* OPT-3: two sets with OVERLAP (gpu_pipe.h) */

static void start(void)
{
    if (s_started)
        return;
    rides_init(&s_rides);
    s_started = true;
}

Rides *survive_rides(void)
{
    start(); /* so a world's vehicles read in are not cleared after */
    return &s_rides;
}

bool survive_riding(void)
{
    start();
    return s_rides.riding >= 0 || survive_horse_riding(); /* WORLD-5: or a horse */
}

void survive_ride_respawn(void)
{
    start();
    s_rides.riding = -1;
    survive_horse_off(); /* WORLD-5 */
}

bool survive_ride(const SurviveParts *sp, float dt)
{
    circlePosition pad = { 0, 0 };
    Vehicle *v;
    float push, turn, was;

    start();
    if (survive_horse_ride(sp, dt)) /* WORLD-5: a horse ridden */
        return true;
    if (s_rides.riding < 0)
        return false;
    if (keys_down() & KEY_DDOWN) { /* sneak's button gets off (row 7-03: as remapped) */
        ride_get_off(&s_rides, sp->world, sp->player);
        return true;
    }
    v = &s_rides.vs.v[s_rides.riding];
    hidCircleRead(&pad);
    ride_controls(v, ride_pad(pad.dy), ride_pad(pad.dx), sp->cam->yaw, &push, &turn);
    was = v->yaw;
    vehicle_step(v, sp->world, push, turn, dt);
    if (v->kind == VEHICLE_BOAT) { /* the camera turns with the boat */
        float d = v->yaw - was;

        if (d > 3.1415927f)
            d -= 6.2831853f;
        else if (d < -3.1415927f)
            d += 6.2831853f;
        camera_turn(sp->cam, d, 0.0f);
    }
    ride_seat(&s_rides, sp->player);
    return true;
}

/* The vehicle under the crosshair, nearer than any block or animal there:
 * its index, or -1. None while riding (the ray starts inside the one
 * ridden). */
static int looked_at(const SurviveParts *sp, RayHit *hit, bool *block)
{
    float f[3], dist, near;
    int i, a;

    *block = hand_looked_at(sp->world, sp->cam, hit);
    if (survive_riding())
        return -1;
    near = *block ? hit->dist : (float)RAY_REACH;
    camera_forward(sp->cam, f);
    i = vehicle_ray(&s_rides.vs, sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2], near, &dist);
    if (i < 0)
        return -1;
    a = creature_ray(survive_animals(), sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2], dist,
                     &near);
    return a >= 0 && near < dist ? -1 : i;
}

bool survive_ride_hands(const SurviveParts *sp, Dropped *d, uint32_t down, uint32_t held)
{
    RayHit hit = { 0 };
    bool block;
    int i, item;

    start();
    if (!(held & KEY_R) && !(down & KEY_L))
        return false;
    i = looked_at(sp, &hit, &block);
    if (i >= 0 && (held & KEY_R)) {
        if (down & KEY_R) {
            Vehicle v = s_rides.vs.v[i];

            hand_dig();
            sound_play(SFX_HIT, 1.0f);
            if (ride_hit(&s_rides, sp->world, i, sp->player) && sp->rules->mode == GAMEMODE_SURVIVAL)
                dropped_pop(d, v.x, v.y + 0.3f, v.z, ride_item(v.kind), 1);
        }
        return true;
    }
    if (!(down & KEY_L))
        return false;
    if (i >= 0) {
        ride_get_on(&s_rides, i, sp->player);
        return true;
    }
    item = hotbar_block(sp->hotbar);
    if (ride_kind(item) == VEHICLE_NONE)
        return false;
    {
        float f[3];

        camera_forward(sp->cam, f);
        if (ride_place(&s_rides, sp->world, item, sp->cam->x, sp->cam->y, sp->cam->z, f[0], f[1], f[2],
                       sp->cam->yaw, block ? &hit : NULL) >= 0) {
            if (sp->rules->mode == GAMEMODE_SURVIVAL) /* not use_placed(): a ride is no block */
                hotbar_take(sp->hotbar);
            sound_play(SFX_PLACE, 0.8f);
        }
    }
    return true;
}

void survive_ride_step(const SurviveParts *sp, float dt)
{
    start();
    if (s_rides.riding >= 0 && survival_dead(sp->survival))
        ride_get_off(&s_rides, sp->world, sp->player);
    if (survival_dead(sp->survival))
        survive_horse_off(); /* WORLD-5 */
    vehicles_step(&s_rides.vs, sp->world, s_rides.riding, dt);
    vehicles_relight(&s_rides.vs, sp->world);
}

void survive_ride_draw(const SurviveParts *sp, const Mat4 *mvp)
{
    int n;

    start();
    if (vehicles_live(&s_rides.vs) == 0)
        return;
    s_verts = gpu_frame_mem(&s_verts_mem, VEHICLES_VERTS_MAX * sizeof *s_verts);
    if (!s_verts)
        return;
    n = vehicles_build(&s_rides.vs, sp->cam, s_verts);
    if (n > 0) {
        GSPGPU_FlushDataCache(s_verts, n * sizeof *s_verts);
        gpu_draw(s_verts, n, mvp);
    }
}

void survive_ride_exit(void)
{
    gpu_frame_mem_free(&s_verts_mem);
    s_verts = NULL;
}
