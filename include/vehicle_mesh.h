#ifndef VEHICLE_MESH_H
#define VEHICLE_MESH_H

#include "camera.h"
#include "creature_mesh.h"
#include "mesh.h"
#include "vehicle.h"
#include "world.h"

/* What boats and minecarts look like (row 6-06c): boxes, as an animal's
 * (creature_mesh.h), shaded by the way each face points, with their cell's
 * torch light; red for a moment when hit.
 *
 * A boat: a plank floor, four low plank walls round it and a seat across
 * the middle. VEHICLE_BOAT_PARTS boxes.
 *
 * A minecart: a metal floor a little off the ground, four metal walls
 * round it and four small wheels under it. VEHICLE_CART_PARTS boxes. */

#define VEHICLE_BOAT_PARTS 6
#define VEHICLE_CART_PARTS 9
#define VEHICLE_PARTS_MAX 9
#define VEHICLE_VERTS_MAX (VEHICLE_PARTS_MAX * MESH_BLOCK_VERTS) /* the most one needs */

/* Only the VEHICLE_DRAWN_MAX nearest the camera are drawn, within
 * VEHICLE_DRAW_RANGE blocks and not more than VEHICLE_DRAW_BEHIND behind. */
#define VEHICLE_DRAWN_MAX 12
#define VEHICLE_DRAW_RANGE 40.0f
#define VEHICLE_DRAW_BEHIND 2.0f
#define VEHICLES_VERTS_MAX (VEHICLE_DRAWN_MAX * VEHICLE_VERTS_MAX)

/* Work out again the light of each vehicle that has moved to another
 * cell, or whose world has had a torch put or taken since, in a loaded
 * chunk; and of one more each call, in turn (a roof built over one that
 * stands still: every VEHICLE_MAX calls, about a second). */
void vehicles_relight(Vehicles *vs, const World *w);

/* One vehicle's boxes, turned by its yaw, at its place. Returns the number
 * of vertices written; 0 for a free slot. */
int vehicle_mesh(MeshVertex out[VEHICLE_VERTS_MAX], const Vehicle *v);

/* The vehicles to draw (see above), nearest first. Returns the number of
 * vertices written. */
int vehicles_build(const Vehicles *vs, const Camera *cam, MeshVertex out[VEHICLES_VERTS_MAX]);

#endif
