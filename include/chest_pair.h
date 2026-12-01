#ifndef CHEST_PAIR_H
#define CHEST_PAIR_H

#include <stdbool.h>

#include "box.h"
#include "chest.h"
#include "world.h"

/* sto-: double chests (chest.h). Two chests side by side, along x or z on
 * the same level, are one: each finds the other as the first chest beside
 * it (west, east, north, south), and only when the other finds it back,
 * so a third in a row stays a chest of its own. Pure C, so the PC tests
 * run it. */

/* The chest at (x, y, z)'s other half: true and its place in out, or
 * false for none. */
bool chest_partner(const World *w, int x, int y, int z, int out[3]);

/* After chest_open() of a chest (not a furnace, barrel or table): make it
 * a double chest if it has another half and a Box for it can be had,
 * (x, y, z) then the half with the lower place (x, then z) and (tx, ty,
 * tz) the other, page 0. Else nothing changes. */
void chest_join(Chest *c, Boxes *bs, const World *w);

#endif
