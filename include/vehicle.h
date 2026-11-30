#ifndef VEHICLE_H
#define VEHICLE_H

#include <stdbool.h>

#include "world.h"

/* Boats and minecarts (roadmap row 6-06b): how they move. Pure C, no 3DS
 * calls, so the PC tests can run it. Placing, riding and breaking them
 * are row 6-06c.
 *
 * A vehicle stands on (x, y, z): y is its bottom, x and z its middle.
 * yaw is the way it faces, as the camera's (camera.h): 0 looks along -z,
 * a quarter turn (pi / 2) along +x.
 *
 * A boat floats with its bottom VEHICLE_BOAT_DRAFT under the water line,
 * turns with the circle pad's left and right and is pushed with its up
 * and down. On land it only creeps (Minecraft's boat drags on ground),
 * and with nothing under it it falls.
 *
 * A minecart on a rail runs along the track (rail.h): it is in one rail
 * cell, going from one of the rail's ends (`from`) to the other (`to`),
 * `t` of the way. Its speed is along the track: a push speeds it up,
 * pulling back slows it and then runs it the other way, a slope speeds
 * it going down and slows it going up, and friction slows it a little all
 * the time. At the track's end it stops. Off a rail it is a box that
 * falls and slides to a stop; landing on a rail puts it on the track. */

#define VEHICLE_MAX 32

enum {
    VEHICLE_NONE, /* a free slot */
    VEHICLE_BOAT,
    VEHICLE_CART,
};

#define VEHICLE_BOAT_HALF 0.6f     /* half its width and length (a square, so turning never sticks) */
#define VEHICLE_BOAT_HIGH 0.6f
#define VEHICLE_BOAT_DRAFT 0.25f   /* how far its bottom sits under the water line */
#define VEHICLE_BOAT_SPEED 6.0f    /* fastest on water, blocks a second */
#define VEHICLE_BOAT_LAND 0.8f     /* fastest on land */
#define VEHICLE_BOAT_PUSH 6.0f     /* speed gained a second, pad all the way */
#define VEHICLE_BOAT_DRAG 1.2f     /* share of its speed lost a second on water */
#define VEHICLE_BOAT_TURN 2.2f     /* turn a second, pad all the way (radians) */

#define VEHICLE_CART_HALF 0.45f
#define VEHICLE_CART_HIGH 0.7f
#define VEHICLE_CART_SPEED 8.0f    /* fastest along a track */
#define VEHICLE_CART_PUSH 4.0f     /* speed gained a second, pad all the way */
#define VEHICLE_CART_SLOPE 8.0f    /* speed gained a second down a slope (lost going up) */
#define VEHICLE_CART_FRICTION 0.4f /* speed lost a second on a level track */
#define VEHICLE_CART_STOP 3.0f     /* speed lost a second off a track, on the ground */

#define VEHICLE_GRAVITY 28.0f      /* as the player's */
#define VEHICLE_FALL_MAX 40.0f

typedef struct {
    int kind;             /* VEHICLE_*; VEHICLE_NONE: the slot is free */
    float x, y, z;        /* bottom, middle */
    float yaw;            /* the way it faces */
    float vx, vy, vz;     /* a boat's speed, and a cart's off a track */
    /* A cart on a track: */
    bool on_rail;
    int rx, ry, rz;       /* the rail cell it is in */
    int from, to;         /* the rail's ends (FACE_*) it runs from and to */
    float t;              /* how far from `from` to `to`, 0 to 1 */
    float speed;          /* along the track toward `to`, never under 0 */
    /* Row 6-06c: */
    int hits;             /* hits taken; three and it breaks */
    float since_hit;      /* seconds since the last */
    float light;          /* torch light of its cell (mesh.h), -1 not worked out yet */
    int lit_at[3];        /* the cell light is for */
    unsigned lit_edits;   /* the world's torch_edits when light was worked out */
} Vehicle;

typedef struct {
    Vehicle v[VEHICLE_MAX];
} Vehicles;

void vehicles_init(Vehicles *vs);

/* Put a new vehicle of `kind` at (x, y, z) facing yaw; a cart put on a
 * rail goes on the track. Returns its index, or -1 if all VEHICLE_MAX are
 * used or kind is not one. */
int vehicle_add(Vehicles *vs, const World *w, int kind, float x, float y, float z, float yaw);

/* Take vehicle i away. */
void vehicle_remove(Vehicles *vs, int i);

/* How many there are. */
int vehicles_live(const Vehicles *vs);

/* Half its width (a square seen from above) and its height. */
float vehicle_half(int kind);
float vehicle_high(int kind);

/* Would a vehicle of kind fit with its bottom middle at (x, y, z),
 * touching nothing the player could not walk through? */
bool vehicle_fits(const World *w, int kind, float x, float y, float z);

/* Is the water line at the vehicle's bottom: is the block it sits in
 * water? Sets *surface, if given, to the top of that run of water. */
bool vehicle_in_water(const World *w, const Vehicle *v, float *surface);

/* Move one vehicle for dt seconds. push and turn are the circle pad's up
 * and right, -1 to 1 (0 with nobody riding): a boat turns with turn and
 * goes with push; a cart's push is along the way it faces. */
void vehicle_step(Vehicle *v, const World *w, float push, float turn, float dt);

/* Move all of them, nobody pushing; `ridden` (or -1) is moved by
 * vehicle_step() with the pad instead and is skipped here. */
void vehicles_step(Vehicles *vs, const World *w, int ridden, float dt);

/* Put a cart on the rail in cell (x, y, z) heading as near yaw as the
 * rail goes. False, and nothing changes, if there is no rail there. */
bool vehicle_cart_onto(Vehicle *v, const World *w, int x, int y, int z);

/* The first vehicle the ray from (ox, oy, oz) along (dx, dy, dz) (a unit
 * vector) meets within `reach`; -1 for none. *dist gets how far, if
 * given. */
int vehicle_ray(const Vehicles *vs, float ox, float oy, float oz, float dx, float dy, float dz, float reach,
                float *dist);

#endif
