#ifndef WORLD_H
#define WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "box.h"
#include "chunk.h"
#include "chunk_mesh.h"
#include "mapstore.h"
#include "sign.h"

/* The endless world (roadmap row 2-01, kickoff answer W-1). Pure C, so the
 * PC tests can run it.
 *
 * It holds up to WORLD_SLOTS x WORLD_SLOTS chunks at once (19 x 19).
 * Each chunk lives in the slot its position picks: slot
 * [world_slot(cz)][world_slot(cx)], the chunk position's remainder after
 * dividing by WORLD_SLOTS, rounded down for negative chunks. Any WORLD_SLOTS
 * chunks in a row on x (or on z) land in different slots, so the square of
 * chunks round the player always fits; loading a chunk puts away whatever
 * chunk was in its slot. stream.h decides which chunks are loaded.
 *
 * A chunk that is not loaded reads as air and ignores writes.
 *
 * Saving (roadmap row 2-04): a world can be given a store (save.h hands it
 * one). Then a chunk being loaded comes from the store if it was saved
 * there, else from the seed; and a chunk that was changed since it was
 * loaded or last kept goes to the store when it is put away, or when
 * world_save_changed() is called. With no store, changes to a chunk are
 * lost when it is put away. */

#define WORLD_SLOTS 19

/* view- (12-01): the chunks themselves are 33 KB each, so only the 13 x 13
 * an old 3DS ever holds (view 5) sit in the World; one more, for a New
 * 3DS's view 6 (15 x 15), comes from malloc() when the 169 are taken, so
 * the old 3DS's memory is as it was. */
#define WORLD_POOL 169

#define WORLD_HELD 4 /* bugs-2: changed chunks the store refused, kept in memory (4 x 33 KB at most) */

/* Where changed chunks are kept. load fills c with chunk (cx, cz) as it was
 * saved and returns true, or returns false if it never was (the chunk is
 * then made from the seed); save keeps changed chunk (cx, cz) and returns
 * false if it could not. Both get ctx back. */
typedef struct {
    bool (*load)(void *ctx, Chunk *c, int cx, int cz);
    bool (*save)(void *ctx, const Chunk *c, int cx, int cz);
    void *ctx;
} WorldStore;

typedef struct {
    Chunk *chunk; /* the chunk, when loaded: from World.pool or malloc() */
    int cx, cz;   /* which chunk is in the slot, when loaded */
    bool loaded;
    bool changed; /* a block changed since it was loaded or last kept */
} WorldSlot;

struct World;

/* Row 4-04: who is told when the world changes (water_flow.h wakes the
 * water round a change and finds the flowing water in a chunk as it
 * loads). set is called after world_set() really changed block (x, y, z);
 * load after world_load() loaded chunk (cx, cz). Either may be NULL. Both
 * get ctx back. */
typedef struct {
    void (*set)(void *ctx, const struct World *w, int x, int y, int z);
    void (*load)(void *ctx, const struct World *w, int cx, int cz);
    void *ctx;
} WorldWatch;

typedef struct World {
    WorldSlot slots[WORLD_SLOTS][WORLD_SLOTS]; /* [z][x], see world_slot() */
    Chunk pool[WORLD_POOL];   /* room for the chunks of the slots, to begin with */
    Chunk *spare[WORLD_POOL]; /* the pool's chunks not in a slot */
    int spares;
    uint32_t seed;
    const WorldStore *store; /* NULL: none */
    int lost; /* changed chunks put away that the store could not keep (bugs-2: most are held, see WORLD_HELD) */
    Chunk *held[WORLD_HELD]; /* bugs-2: malloc()ed copies of refused chunks, oldest first */
    int held_cx[WORLD_HELD], held_cz[WORLD_HELD], held_dim[WORLD_HELD];
    int held_n;
    unsigned torch_edits; /* world_set() calls that put or took away a torch
                             (row 3-03: meshes.c relights round them) */
    unsigned edits; /* PERF-3: world_set() calls that changed a block (sky_enclosed.h keeps its answer until it moves) */
    const WorldWatch *watch; /* NULL: nobody (row 4-04) */
    Boxes boxes; /* what its chests hold (row 5-09, box.h): none at first */
    MapStore *map; /* where the player has been (row 7-04, mapstore.h); NULL: none kept */
    Signs signs;   /* the words on its signs (row 7-10, sign.h): none at first */
    int dim;       /* und-: UNDER_OVER, or UNDER_BELOW for the underworld (under.h) */
} World;

/* bugs-2: how many refused chunks are held in memory now. A held chunk comes
 * back when it is loaded again and goes to the store at the next
 * world_save_changed() that can. */
int world_held(const World *w);

/* Give back the memory a world that held chunks took from malloc() (more
 * than WORLD_POOL at once). Call it before world_init() on a World that was
 * used; a World still all zero (or never used) needs no call. */
void world_release(World *w);

/* An empty world: nothing loaded yet, no store. Its ground comes from the
 * seed. */
void world_init(World *w, uint32_t seed);

/* Give the world a store (NULL: none), which must stay valid while the
 * world uses it. Give it before loading any chunk. */
void world_set_store(World *w, const WorldStore *store);

/* Give the world a watcher (NULL: none, as world_init() leaves it), which
 * must stay valid while the world uses it (row 4-04). */
void world_set_watch(World *w, const WorldWatch *watch);

/* Give the world the map store (NULL: none, as world_init() leaves it) it
 * keeps up to date (row 7-04): every chunk loaded is recorded in it, and
 * the column of every block that changes. It must stay valid while the
 * world uses it. Give it before loading any chunk. */
void world_set_map(World *w, MapStore *map);

/* The slot index (0 to WORLD_SLOTS - 1) for chunk position c, on x or z. */
int world_slot(int c);

/* Load chunk (cx, cz) into its slot, putting away the chunk that was there:
 * from the store if it was saved there, else its ground from the seed
 * (terrain.h). */
void world_load(World *w, int cx, int cz);

/* core- (12-03): the same, with the chunk as the seed makes it already made
 * (gen_work.h): copied in, unless the store has it saved. */
void world_load_made(World *w, int cx, int cz, const Chunk *made);

/* Put chunk (cx, cz) away, if it is loaded: if it was changed, it goes to
 * the store first (w->lost counts one that could not be kept). */
void world_unload(World *w, int cx, int cz);

/* Hand every loaded chunk changed since it was loaded or last kept to the
 * store. Returns how many could not be kept (all of them with no store);
 * those stay marked changed. */
int world_save_changed(World *w);

/* Is chunk (cx, cz) loaded and changed since it was loaded or last kept? */
bool world_chunk_changed(const World *w, int cx, int cz);

/* Chunk (cx, cz), or NULL if it is not loaded. */
const Chunk *world_chunk(const World *w, int cx, int cz);

/* The block at world position (x, y, z); BLOCK_AIR outside a loaded chunk. */
int world_get(const World *w, int x, int y, int z);

/* Set the block at world (x, y, z); spots outside a loaded chunk are
 * ignored. A block that really changes marks its chunk changed, and counts
 * in w->torch_edits when it was or becomes a torch. */
void world_set(World *w, int x, int y, int z, int block);

/* The ladders hung on the sides of the block at (x, y, z) (row 5-10): a
 * bit 1 << f for each side face f with a ladder on it, in the cell over f
 * and facing f (block_ladder_face()). dye-: and a bit 1 << (f +
 * WORLD_HUNG_COCOA) for each with a cocoa pod on it facing f
 * (block_cocoa_face()). 0 for none. */
#define WORLD_HUNG_COCOA 8
#define WORLD_HUNG_RIPE 16 /* cocoa-: bit f + this also, when that pod is ripe */
int world_hung(const World *w, int x, int y, int z);

/* Break the block at (x, y, z): it turns to air, and so does a torch
 * standing on it (row 3-03: a torch needs a solid block under it), and so
 * does every ladder hung on its sides (row 5-10, world_hung()). A door
 * (row 5-10) goes whole: either half takes the other, and the block under
 * it takes both. False,
 * and nothing changes, for air, for water of any kind (rows 4-01, 4-04,
 * block_is_water()), for y 0 (the floor
 * of the world stays, so nobody can dig out of it) and for spots outside a
 * loaded chunk. */
bool world_break(World *w, int x, int y, int z);

/* Most chunks world_touched_chunks() lists. */
#define WORLD_TOUCHED_MAX 4

/* The chunks whose meshes change when the block at (x, any y, z) changes:
 * its own chunk, then the chunk across each side of it that the block
 * touches (a block on a chunk's edge shows or hides a face drawn by that
 * neighbour, and shades its corners), then, for a block on a chunk's
 * corner, the chunk across that corner (whose corner shadows it reaches,
 * row 3-01). Writes up to WORLD_TOUCHED_MAX chunk (cx, cz) pairs to out and
 * returns how many; none when the block's own chunk is not loaded, and no
 * neighbour that is not loaded. */
int world_touched_chunks(const World *w, int x, int z, int out[WORLD_TOUCHED_MAX][2]);

/* The eight chunks round chunk (cx, cz), in NB_* order (chunk_mesh.h),
 * NULL where one is not loaded, ready for chunk_mesh_build(). */
void world_neighbours(const World *w, int cx, int cz, const Chunk *nb[NB_COUNT]);

#endif
