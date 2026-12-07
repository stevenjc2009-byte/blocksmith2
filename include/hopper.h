#ifndef HOPPER_H
#define HOPPER_H

#include <stdbool.h>

#include "box.h"
#include "circuit.h"
#include "dropped.h"
#include "world.h"

/* BUILD-6: hoppers, droppers and note blocks. Pure C, no 3DS calls.
 *
 * A hopper keeps things in a Box (box.h), opened with the chest's screen.
 * Every HOPPER_MS it takes one thing from what keeps things above it (a
 * chest, a barrel, a dropper, a furnace's cooked slot) and gives one thing
 * on into what keeps things where it points (down, or the side it was put
 * against; a furnace: from above into what cooks, from the side into the
 * fuel). A powered hopper is locked: it moves nothing. Hoppers tick in
 * loaded chunks only (hopper_tick()), as furnaces.
 *
 * A dropper keeps things too. When power comes to it (circuit.c) it gives
 * one thing into what keeps things before its front, or else throws it out
 * there (circuit.h's fired list, popped by the game or the server).
 *
 * A note block plays its note (0 .. NOTE_TOP, two octaves from F sharp)
 * when power comes to it; tapping it raises the note by one, round to 0
 * after NOTE_TOP. */

#define HOPPER_MS 400     /* one thing moved a hopper, at most */
#define BLD_FACING 7      /* state bits of a hopper or a dropper: the FACE_* it points */
#define BLD_ON 8          /* a dropper's: power came (so it fires once, as power comes) */
#define NOTE_TOP 24       /* the highest note */
#define NOTE_PITCH 31     /* state bits of a note block: its note */
#define NOTE_ON 32        /* a note block's: power came */

/* The state a hopper put against face (FACE_*) of a block takes: it points
 * into that block, or down if put on top of one or under one. */
int hopper_place_state(int face);

/* Can a hopper give into, or take from, block b: chests, barrels,
 * furnaces, hoppers and droppers (not an enchanting table). */
bool hopper_holds(int b);

/* One thing of slot s of from into to (any slot of to, or only slot only,
 * 0 .. BOX_SLOTS - 1, if only >= 0): joined to a stack of the same, else
 * into an empty slot. A tool goes whole. False if no room. */
bool hopper_move(Box *from, int s, Box *to, int only);

/* ms milliseconds of every hopper of w (as above). Returns things moved. */
int hopper_tick(World *w, int ms);

/* A dropper at (x, y, z) fires, power come to it: one thing of its first
 * filled slot goes into what keeps things before its front (1), or is taken
 * out to be thrown there, *id, *n and the cell at set (2); 0: empty, or a solid block
 * that keeps nothing before it. */
int dropper_fire(World *w, int x, int y, int z, int *id, int *n, int at[3]);

/* The tile of face (FACE_*) of a dropper in state s: its mouth on its
 * front, cobble round the rest. */
int hopper_tile(int b, int s, int face);

/* Pops into d what the droppers of c's last update threw out (circuit.h's
 * fired list). Returns how many. */
int circuit_fired_drops(const Circuits *c, Dropped *d);

/* The note a note block in state s plays after one tap. */
int note_tapped(int s);

/* How loud a note dist blocks off is heard: 1 close by, 0 from NOTE_NEAR. */
#define NOTE_NEAR 48.0f
float note_heard(float dist);

/* How much faster than its clip note n (0 .. NOTE_TOP) plays: 0.5 .. 2. */
float note_rate(int n);

#endif
