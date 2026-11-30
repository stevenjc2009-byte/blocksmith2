#ifndef RIDE_H
#define RIDE_H

#include <stdbool.h>

#include "player.h"
#include "raycast.h"
#include "vehicle.h"
#include "world.h"

/* Putting down, riding and breaking boats and minecarts (roadmap row
 * 6-06c). Pure C, so the PC tests run it; survive_ride.c is the 3DS glue
 * that reads the buttons.
 *
 * L with a boat in the hand puts it on the water the camera looks at (the
 * first water within reach, nearer than any block), or on top of the block
 * looked at; with a minecart, on the rail looked at. L on a boat or cart
 * gets in; D-pad Down gets out, the player stood beside it. R hits it:
 * RIDE_HITS hits, none more than vehicle.c's two seconds apart, break it
 * and give back its item.
 *
 * Riding a boat, the circle pad's up and down push it and left and right
 * turn it, the camera turning with it. In a cart, the pad's up pushes it
 * the way the camera looks along the track (down, the other way). */

#define RIDE_HITS 3
#define RIDE_HURT_TIME 0.25f /* seconds a hit shows red */
#define RIDE_BOAT_SEAT 0.45f /* the rider's feet this far under the boat's bottom (sat down) */
#define RIDE_CART_SEAT 0.35f
#define RIDE_WATER_STEP 0.1f /* how finely the look is walked to find water */

typedef struct {
    Vehicles vs;
    int riding; /* the vehicle ridden, or -1 */
} Rides;

void rides_init(Rides *r);

/* VEHICLE_BOAT for ITEM_BOAT, VEHICLE_CART for ITEM_MINECART, else
 * VEHICLE_NONE; and back. */
int ride_kind(int item);
int ride_item(int kind);

/* Put the vehicle `item` makes where the camera at (ox, oy, oz) looks along
 * (dx, dy, dz) (a unit vector), facing yaw: hit is the block looked at, or
 * NULL for none. Returns the new vehicle's index, or -1 if it could not go
 * there (or item makes none, or all VEHICLE_MAX are used). */
int ride_place(Rides *r, const World *w, int item, float ox, float oy, float oz, float dx, float dy,
               float dz, float yaw, const RayHit *hit);

/* R hit vehicle i: true if that broke it (it is gone; ride_item() of its
 * kind is what it gives back). Breaking the one ridden gets the rider
 * out first, at p. */
bool ride_hit(Rides *r, const World *w, int i, Player *p);

/* Get in vehicle i (not while riding one); p sat in it. */
bool ride_get_on(Rides *r, int i, Player *p);

/* Sit p in the vehicle ridden: feet under its seat, still, standing (so
 * no fall is counted). */
void ride_seat(const Rides *r, Player *p);

/* Get out: p stood beside the vehicle where it fits (its sides first, then
 * in front, behind, on top), or where it sits if nowhere fits. */
void ride_get_off(Rides *r, const World *w, Player *p);

/* A circle pad reading (-156 to 156) as -1 to 1, with walk.h's dead zone. */
float ride_pad(int pad);

/* What the pad does to the vehicle ridden, the camera facing cam_yaw: a
 * boat's push is up, its turn right; a cart's push is up times how much
 * the camera looks the way it runs (its yaw), and it does not turn. */
void ride_controls(const Vehicle *v, float up, float right, float cam_yaw, float *push, float *turn);

#endif
