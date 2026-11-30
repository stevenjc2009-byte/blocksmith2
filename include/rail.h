#ifndef RAIL_H
#define RAIL_H

#include <stdbool.h>

#include "block.h"
#include "world.h"

/* Row 6-06: rails, and how they join up. A rail lies flat on the block
 * under it, or climbs one block over its cell (an ascending rail). Each
 * shape has two ends, each a side FACE_* (+x, -x, +z or -z) of its cell;
 * a minecart (vehicle.h) runs in at one end and out at the other. Laid
 * down, a rail takes the shape the rails round it ask for, and a rail
 * next to it with an end free turns to meet it, so a line of rails laid
 * one after another is a track, a rail laid off to the side of a track's
 * end turns that end into a corner, and a rail laid a block higher turns
 * the one below it into a slope up to it. Pure C, no 3DS calls, so the PC
 * tests run it. */

enum {
    RAIL_Z,        /* straight, ends -z and +z: the one held, dropped and made */
    RAIL_X,        /* straight, ends -x and +x */
    RAIL_PX_PZ,    /* corners: ends +x and +z... */
    RAIL_NX_PZ,    /* ...-x and +z */
    RAIL_NX_NZ,    /* ...-x and -z */
    RAIL_PX_NZ,    /* ...+x and -z */
    RAIL_UP_PX,    /* ascending: straight along x, its +x end a block higher */
    RAIL_UP_NX,    /* ...its -x end higher */
    RAIL_UP_PZ,    /* straight along z, its +z end higher */
    RAIL_UP_NZ,    /* ...its -z end higher */
    RAIL_SHAPES
};

/* End k (0 or 1) of rail block b: a side FACE_*. -1 for anything not a
 * rail, or k out of range. */
int rail_end(int b, int k);

/* Does rail b have an end at side face f? */
bool rail_has_end(int b, int f);

/* The side FACE_* a rail climbs toward (its high end), or -1 for a flat
 * rail or anything not a rail. */
int rail_rise(int b);

/* Where the end at side f of the rail at (x, y, z) leads: true, with the
 * cell of the rail it joins, when a rail there has an end facing back the
 * way it came, at the right height (one up past a rail's high end, one
 * down onto a rail's high end). */
bool rail_link(const World *w, int x, int y, int z, int f, int *nx, int *ny, int *nz);

/* How many of the rail at (x, y, z)'s ends lead on (rail_link()): 0, 1
 * or 2. */
int rail_links(const World *w, int x, int y, int z);

/* The shape (a block, BLOCK_RAIL + RAIL_*) a rail at (x, y, z) takes from
 * the rails round it: a slope up to a rail a block higher; else a corner
 * to rails on two sides that meet at a corner; else straight to the rails
 * on one or both sides of one line; else `alone`. Only rails with an end
 * free, or one already facing (x, y, z), count. */
int rail_shape(const World *w, int x, int y, int z, int alone);

/* Lay a rail at (x, y, z), which is clear and on solid ground: it takes
 * its shape (rail_shape(), alone straight along the way yaw looks:
 * camera.h), then every rail next to it, at its level or one up or down,
 * that does not lead to it and has an end free turns to meet it. */
void rail_lay(World *w, int x, int y, int z, float yaw);

#endif
