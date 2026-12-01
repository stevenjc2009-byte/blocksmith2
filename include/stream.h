#ifndef STREAM_H
#define STREAM_H

#include <stdbool.h>

#include "world.h"

/* Which chunks are kept round the player (roadmap row 2-01). Pure C, so the
 * PC tests can run it.
 *
 * The player stands in chunk (pcx, pcz). A chunk's ring is how far it is
 * from there in whole chunks, on x or z, whichever is more: the player's
 * own chunk is ring 0, the eight round it ring 1, and so on.
 * - Chunks up to ring view, the view distance, are drawn (view 3: a 7 x 7
 *   square). The settings screen chooses it (roadmap row 2-02).
 * - One ring further, ring view + 1, is loaded too, so every drawn chunk
 *   has all eight neighbours and its mesh hides the faces between them,
 *   and shades its corners from theirs (row 3-01), from the start (no
 *   rebuild when a neighbour arrives).
 * - Everything further away is put away (a changed chunk saved first, if
 *   the world has a store: world.h).
 *
 * New work comes as jobs, one at a time, nearest first: load a chunk (make
 * its ground), or build a chunk's mesh once it and its eight neighbours are
 * loaded. The order is: load ring 0, load ring 1, mesh ring 0, load ring 2,
 * mesh ring 1, ... load ring view + 1, mesh ring view. Within a ring the
 * chunk nearest the player's chunk (straight-line distance between chunk
 * positions) goes first, ties in reading order (north to south, west to
 * east).
 *
 * Every function here takes the view distance; one outside STREAM_VIEW_MIN
 * .. STREAM_VIEW_MAX_NEW counts as the nearer end. When it changes, the next
 * put-away and jobs follow the new one: a longer view loads and meshes the
 * new rings, a shorter one puts away the chunks and meshes now outside. */

#define STREAM_VIEW_MIN 2
#define STREAM_VIEW_MAX 5     /* the longest view on an old 3DS */
#define STREAM_VIEW_MAX_NEW 8 /* ...and on a New 3DS (settings.h) */
#define STREAM_VIEW_DEFAULT 3

#if WORLD_SLOTS < 2 * (STREAM_VIEW_MAX_NEW + 1) + 1
#error "the world holds too few chunks for the square round the player"
#endif

typedef enum { STREAM_NONE, STREAM_LOAD, STREAM_MESH } StreamJobKind;

typedef struct {
    StreamJobKind kind;
    int cx, cz; /* the chunk to load or mesh */
} StreamJob;

/* Row 9-10: keep chunks loaded out to ring r instead of putting them away
 * at ring view + 1, so walking back finds them (a New 3DS with the memory
 * for it, n3ds_keep_ring()). Never less than ring view + 1, never more than
 * the world holds ((WORLD_SLOTS - 1) / 2). 0, as at start: no extra. Only
 * put-away reads it: nothing is loaded or meshed past ring view + 1. */
void stream_cache_ring(int ring);

/* The view distance actually used for view: kept within STREAM_VIEW_MIN ..
 * STREAM_VIEW_MAX_NEW (an old 3DS never gets more than STREAM_VIEW_MAX:
 * settings.h). */
int stream_view(int view);

/* Chunk (cx, cz)'s ring round the player's chunk (pcx, pcz). */
int stream_ring(int cx, int cz, int pcx, int pcz);

/* Put away every loaded chunk further than ring view + 1. */
void stream_put_away(World *w, int pcx, int pcz, int view);

/* Should the mesh in slot [j][i] stay? Only while the slot holds a loaded
 * chunk no further than ring view. */
bool stream_keep_mesh(const World *w, int i, int j, int pcx, int pcz, int view);

/* The next job, or false (kind STREAM_NONE) when everything round the
 * player is loaded and meshed. meshed[j][i] says slot [j][i]'s chunk has its
 * mesh built; whoever runs the jobs clears it whenever that slot's chunk is
 * loaded, put away or leaves ring view. */
bool stream_next(const World *w, const bool meshed[WORLD_SLOTS][WORLD_SLOTS], int pcx, int pcz,
                 int view, StreamJob *job);

#endif
