#ifndef SAVE_VEHICLES_H
#define SAVE_VEHICLES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ride.h"
#include "save.h"

/* vehicles.dat (roadmap row 6-06c): a world's boats and minecarts
 * (vehicle.h) and which one the player sits in, next to its world.dat.
 * Its mark "BS2V", version 1, how many vehicles, then each one's kind, a
 * byte of marks (1: on a track, 2: ridden), the rail ends it runs from and
 * to (a byte each, 0 off a track), its x, y, z, yaw, vx, vy and vz
 * (4-byte floats), its rail cell's x, y and z (4-byte whole numbers) and
 * its t and speed along the track (floats); and a CRC-32 at the end, as
 * the other files.
 *
 * A vehicle with values it could not have (out of the world, say) is left
 * out when packing, so one bad one never costs the rest. Hits and torch
 * light are not kept. A world saved before row 6-06 has no vehicles.dat:
 * it has no vehicles. */

#define SAVE_VEHICLE_BYTES 52
#define SAVE_VEHICLES_SIZE(n) (12 + (n) * SAVE_VEHICLE_BYTES + 4)
#define SAVE_VEHICLES_MAX SAVE_VEHICLES_SIZE(VEHICLE_MAX)
#define SAVE_VEHICLE_FAR 1.0e7f  /* blocks from 0 along x or z one may be */
#define SAVE_VEHICLE_FAST 64.0f  /* fastest it may be going, any way */

/* How many bytes save_vehicles_pack() writes for r. */
size_t save_vehicles_size(const Rides *r);

/* r into out (save_vehicles_size() bytes); returns that size. */
size_t save_vehicles_pack(const Rides *r, uint8_t *out);

/* Is in (n bytes) a whole vehicles.dat the game would take: sealed, its
 * size right for its count (at most VEHICLE_MAX), each one a kind there
 * is, its marks 0 to 3 with at most one ridden, x and z under
 * SAVE_VEHICLE_FAR either way, y from the world's bottom to its top, yaw
 * under a half turn either way, each speed under SAVE_VEHICLE_FAST, and a
 * cart on a track with two rail ends (FACE_*) that differ, a rail cell in
 * the world, t 0 to 1 and speed 0 to VEHICLE_CART_SPEED (off a track, its
 * ends, cell, t and speed all 0)? */
bool save_vehicles_ok(const uint8_t *in, long n);

/* in (n bytes) into r (the ridden one ridden); false (r untouched) unless
 * save_vehicles_ok(). */
bool save_vehicles_unpack(const uint8_t *in, long n, Rides *r);

/* The open world's vehicles.dat into r. False if it has none, or none that
 * reads whole: then r is left with no vehicles. */
bool save_vehicles_read(const SaveWorld *sw, Rides *r);

#endif
