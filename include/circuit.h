#ifndef CIRCUIT_H
#define CIRCUIT_H

#include <stdbool.h>
#include <stdint.h>

#include "water_flow.h"
#include "world.h"

/* circ- group (row 9-20): the circuits running (circ.h has the parts and
 * the rules in words). Pure C, so the PC tests and the server run it.
 *
 * As water_flow.h's water, a circuit only moves when something wakes it:
 * any change world_set() or world_set_shape() makes wakes the circuit
 * cells (circ.h's parts and lamps, and doors) CIRC_WAKE blocks round it
 * (counted along the axes), and a chunk loading wakes every circuit cell
 * in it, so what was saved is checked again (a button saved pressed is let
 * go). A woken cell waits in a queue (a ring with a table, as the
 * water's, never more memory) and takes its turn at the next tick, every
 * CIRC_TICK seconds:
 * - dust works out the power of all the dust joined to it (up to
 *   CIRC_NET_MAX cells): 15 beside a source, one less a block on;
 * - a lamp lights or goes out, a door opens or shuts (only when its power
 *   comes or goes, so L still works on a powered door);
 * - a red torch, a repeater or a pressed button that should turn is put on
 *   a list to turn later (CIRC_TORCH_TICKS, its delay, CIRC_BUTTON_TICKS),
 *   up to CIRC_SCHED_MAX at once, and turns then if it still should.
 * One circuit_update() takes at most CIRC_CAP turns and looks at most
 * CIRC_LOOKS queue entries; the rest wait. A full queue or list turns a
 * wake away (counted in dropped). Chunks with no circuit cell are never
 * searched: a change in one wakes nothing. */
#define CIRC_QUEUE 1024
#define CIRC_HASH (2 * CIRC_QUEUE)
#define CIRC_CAP 64
#define CIRC_LOOKS 256
#define CIRC_SCHED_MAX 256
#define CIRC_NET_MAX 256 /* dust cells one turn works out */
#define CIRC_WAKE 2
#define CIRC_CHANGES 640 /* room for a turn's dust and then some */
#define CIRC_FIRED_MAX 16 /* BUILD-6: droppers and note blocks fired in one update */

typedef struct {
    int32_t x, z;
    int16_t y;
    uint32_t due; /* the tick it may have its turn */
} CircCell;

/* BUILD-6: a dropper that threw a thing out (at its front cell: id, n), or
 * a note block that played (at it: id its note), as power came. */
typedef struct {
    int at[3];
    int block, id, n;
} CircFired;

typedef struct {
    CircCell queue[CIRC_QUEUE]; /* a ring, the oldest at head */
    uint16_t hash[CIRC_HASH];   /* queue index + 1 of each waiting cell; 0 empty */
    int head, count;
    CircCell sched[CIRC_SCHED_MAX]; /* parts to turn at their due tick */
    int sched_n;
    uint32_t tick;   /* ticks so far */
    float time;      /* seconds into this tick */
    int dropped;     /* wakes turned away */
    int worked;      /* turns in the last update */
    bool quiet;      /* writing dust: wakes no dust */
    bool has[WORLD_SLOTS][WORLD_SLOTS]; /* a slot's chunk may hold circuit cells */
    WaterFlowChange changed[CIRC_CHANGES]; /* what the last update changed, for the meshes */
    int changed_n;
    CircFired fired[CIRC_FIRED_MAX]; /* BUILD-6: what fired in the last update (cleared each call) */
    int fired_n;
    const WorldWatch *prev; /* the watcher before (the water's), told first */
    WorldWatch watch;
} Circuits;

/* Clear c and make it w's watcher, chained after w's watcher before (the
 * water's): it is told of every change and load first. c must stay where
 * it is while attached; attach it before any chunk loads. */
void circuit_attach(Circuits *c, World *w);

/* Let dt seconds pass: a new tick each CIRC_TICK seconds (at most one a
 * call), then the parts whose tick has come turn and the cells woken take
 * their turns, within the caps. Returns c->changed_n, what changed (for
 * meshes_water_changed(); cleared each call). */
int circuit_update(Circuits *c, World *w, float dt);

/* BUILD-6 (circuit_build.c): the turn of a dropper or a note block at
 * (x, y, z): power come, it fires once (onto c's fired list). */
void circuit_build_turn(Circuits *c, World *w, int x, int y, int z);

/* Queue cell (x, y, z) for a turn at the next tick (false: queue full). */
bool circuit_add(Circuits *c, int x, int y, int z);

/* L on part (x, y, z) (block_circ_usable()): a lever thrown, a button
 * pressed (the circuits let it go), a repeater's delay one more (4 goes
 * back to 1). False for anything else. */
bool circuit_use(World *w, int x, int y, int z);

/* circuit_power.c: the rules, read from w. Is the opaque block at (x, y,
 * z) strongly powered (a lever or button on it on, a lit red torch under
 * it, a repeater giving into it); weakly (that, or lit dust on it or
 * running into it)? */
bool circuit_strong(const World *w, int x, int y, int z);
bool circuit_weak(const World *w, int x, int y, int z);

/* Does the part at (x, y, z) give power out of its side f? */
bool circuit_gives(const World *w, int x, int y, int z, int f);

/* Is the cell at (x, y, z) powered (for a lamp, a door, a red torch's
 * block): something round it giving into it, or a weakly powered block
 * beside it? */
bool circuit_powered(const World *w, int x, int y, int z);

/* Does a repeater at (x, y, z) get power at its back (its input side)? */
bool circuit_repeater_in(const World *w, int x, int y, int z);

/* Should a red torch at (x, y, z) be out: its block powered? */
bool circuit_torch_out(const World *w, int x, int y, int z);

/* The power dust at (x, y, z) gets from outside its dust: 15 beside a
 * source or a strongly powered block, else 0. */
int circuit_dust_seed(const World *w, int x, int y, int z);

/* The dust joined to dust (x, y, z): beside it on its level, one up when
 * nothing opaque is over it, one down when nothing opaque is beside it.
 * Writes up to 4 cells ([i][0..2]) to out; returns how many. */
int circuit_dust_next(const World *w, int x, int y, int z, int out[4][3]);

/* circuit_net.c: the dust joined to dust (x, y, z), it first, up to
 * CIRC_NET_MAX cells, into pos, and the power each should have (its seed
 * or its best neighbour's less one) into power. Returns how many. */
int circuit_net(const World *w, int x, int y, int z, int32_t pos[][3], uint8_t *power);

#endif
