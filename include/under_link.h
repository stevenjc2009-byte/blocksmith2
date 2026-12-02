#ifndef UNDER_LINK_H
#define UNDER_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "save.h"
#include "save_job.h"
#include "under_portal.h"
#include "world.h"

/* und- group (row 9-21): which world the player is in and the pair of
 * rifts joined, kept in under.dat in the world's folder. A world saved
 * before row 9-21, or never taken below, has no under.dat: it is in the
 * world above with no pair, and its files are as they were.
 *
 * Below, the world's chunks, boxes, animals, rides and signs live in the
 * folder under/ inside the world's (SaveWorld.chunks, save.h); world.dat
 * (the player, the bag, health), map.dat, stats.dat and achievements.dat
 * stay in the world's own, so what the player carries goes with them.
 * world.dat's position is in the world under.dat names.
 *
 * Going down through a rift joins it to one below, at the same x and z
 * (built in a pocket carved over the lava sea, the first time). Going up
 * always lands at the rift joined to (rebuilt if it was broken), so the
 * player comes back where they went down. Pure C (no 3DS calls), so the
 * PC tests run it; the game's side is under_play.c. */

typedef struct {
    int dim;      /* UNDER_OVER or UNDER_BELOW (under.h) */
    bool linked;  /* over and below are a pair */
    UnderGate over, below;
} UnderLink;

#define UNDER_DAT_SIZE 52

/* cross- (12-02): the stream jobs run on the spot at arrival (meshes_stream(),
 * under_play.c); the rest of the view streams in over the next frames (7 ms
 * a frame, fps-) instead of freezing the crossing: the 3 x 3 meshes at once
 * cost 1.0 s on the emulator. Jobs run nearest first (stream.h): any loads
 * the player's chunk still needs (the rift's bottom row can be one chunk over
 * from the one arrive loads round: 3 at most), then the mesh of the chunk the
 * player stands in, so there is ground under the feet drawn from the first
 * frame. */
#define UNDER_ARRIVE_JOBS 5

void under_link_pack(const UnderLink *l, uint8_t out[UNDER_DAT_SIZE]);

/* False, with *l as it was, unless buf (n bytes) is a whole under.dat. */
bool under_link_unpack(const uint8_t *buf, long n, UnderLink *l);

/* The game's link (one world open at a time). */
UnderLink *under_link(void);

/* The SaveWorld under_open() was given, or NULL (none since under_reset()). */
SaveWorld *under_save(void);

/* Forget the link: the world above, no pair, no under.dat to write (a new
 * world, or one with no folder). The underworld's folder is closed. */
void under_reset(void);

/* A world just opened (world_init() done, no chunk loaded yet): under.dat
 * read from sw's folder (under_reset() first; none = the world above), and
 * below, the underworld's folder opened as sw->chunks, w->dim set and the
 * sky light off (light_sky_open()). False if it says below but the folder
 * will not open (the player is then put above, the pair kept). */
bool under_open(World *w, SaveWorld *sw);

/* under.dat into j for sw's folder, if the world has ever been below (or
 * had one); true if there was nothing to add or it was added. */
bool under_job_add(SaveJob *j, const SaveWorld *sw);

/* The rift the player stands in (feet x, y, z), whole: true with it in g.
 * A rift whose frame is no longer whole goes out (back to air). */
bool under_gate_at(World *w, float x, float y, float z, UnderGate *g);

/* Cross to the other world: every chunk put away (changed ones saved
 * through w's store), w->dim the other, sw's chunks the other folder
 * (under/ made when first needed; sw may be NULL: a world with no folder),
 * the sky light set, and w's store save_here(sw)'s (a game wanting its own
 * store sets it again before loading). False only if the underworld's
 * folder would not open (nothing changed then). */
bool under_switch(World *w, SaveWorld *sw);

/* Arrive in w's world (after under_switch()), having left by rift from:
 * the chunks round the far rift loaded, the rift found or built, the pair
 * noted, and the player's feet put in its bottom row (pos). */
void under_arrive(World *w, const UnderGate *from, float pos[3]);
/* mp-: the same with the pair kept in link, not the game's (a server's:
 * it never opens a SaveWorld). */
void under_arrive_link(World *w, UnderLink *link, const UnderGate *from, float pos[3]);

#endif
