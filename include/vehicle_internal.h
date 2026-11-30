#ifndef VEHICLE_INTERNAL_H
#define VEHICLE_INTERNAL_H

#include <stdbool.h>

#include "vehicle.h"
#include "world.h"

/* Shared between vehicle.c and vehicle_cart.c only (row 6-06b). */

#define VEHICLE_EPS 0.001f
#define EPS VEHICLE_EPS

/* Fall, or rest on what is under it. True if it is resting. */
bool vehicle_fall(Vehicle *v, const World *w, float dt);

/* Move by (vx, vz) for dt, stopping each at what is in the way. */
void vehicle_slide(Vehicle *v, const World *w, float dt);

/* Take speed off (vx, vz) at `rate` blocks a second, a second, to 0. */
void vehicle_slow(Vehicle *v, float rate, float dt);

/* A minecart's move (vehicle_cart.c). */
void vehicle_cart_step(Vehicle *v, const World *w, float push, float dt);

#endif
