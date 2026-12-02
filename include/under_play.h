#ifndef UNDER_PLAY_H
#define UNDER_PLAY_H

#include <stdbool.h>

#include "survive.h"
#include "survive_ride.h"
#include "circuit.h" /* and water_flow.h */

/* und- group (row 9-21): the game's side of the rift (under_link.h), out of
 * main.c (400-line rule). 3DS only (it calls meshes.c and savebg.c); the
 * rules are in under_portal.c and under_link.c, which the PC tests run. */

/* survive_step(), then the rift: about 3 s standing in one takes the
 * player across. The world being left is saved first (its chunks, boxes,
 * animals, rides and signs, savebg_leave()), the drops, flowing water, circuits
 * (circ-) and meshes start again, the other world's files are read, and the player
 * stands in the far rift (with what they carry, health and food). True
 * when they crossed: the caller saves the game then. */
bool under_step(const SurviveParts *sp, WaterFlow *flow, Circuits *circ, float dt);

/* RESPAWN: below, back to the world above first (the bed and the spawn
 * are there), then survive_respawn(). */
bool under_respawn(const SurviveParts *sp, WaterFlow *flow, Circuits *circ, int view);

/* und-: on a server, which times the rift: into world dim (swapped if not
 * in it: the chunks, drops, boxes, signs, animals, rides and meshes of the
 * one left go; no water flow or circuits, the server runs those), the
 * player's feet at pos. False only if a mesh was built wrong. */
bool under_net_cross(const SurviveParts *sp, int dim, const float pos[3]);

#endif
