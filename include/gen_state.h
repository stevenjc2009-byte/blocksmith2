#ifndef GEN_STATE_H
#define GEN_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "ruins.h"
#include "village_internal.h"

/* core- (12-03): everything making land keeps between calls, in one place.
 *
 * A chunk is a pure function of the seed and its place, but making one uses
 * caches (the spawn, village and ruin plans), working grids and a plan half
 * made. They were statics of the files that use them, so only one thread
 * could make land. Now each thread has its own: the game's thread (and
 * everything on a PC and the server) the one it always had, and the New
 * 3DS's land thread (gen_core.h) one it is handed. Nothing in it is shared,
 * so nothing needs a lock. What each field means is told where it is used
 * (structure.c, village_cache.c, ruins.c, village_site.c, village_ctx.c,
 * gen_job.c). */

#define GEN_SPAWN_MEMO 4
#define GEN_VILLAGES 6
#define GEN_RUINS 16

typedef struct {
    uint32_t seed;
    int x, z;
    bool found, used;
} GenSpawn;

typedef struct {
    bool used;
    uint32_t seed;
    int rx, rz;
    VillagePlan plan;
} GenVillage;

typedef struct {
    bool used;
    uint32_t seed;
    int rx, rz;
    RuinPlan plan;
} GenRuin;

typedef struct {
    struct {
        int stage, rx, rz, t, cx, cz, k, n;
        SiteGrid grid; /* its own: a plan made meanwhile fills the shared one */
        Ctx c;
        VillagePlan plan;
    } v;
    struct {
        int stage, rx, rz, t, cx, cz, sx, sz;
        bool has_spawn;
        uint32_t base;
        RuinPlan plan;
    } r;
    uint32_t seed;
    bool have; /* seed set */
} GenJob;

typedef struct GenState {
    GenSpawn spawn[GEN_SPAWN_MEMO];
    int spawn_next;
    GenVillage village[GEN_VILLAGES];
    int village_next, village_made;
    GenRuin ruin[GEN_RUINS];
    int ruin_next, ruin_made;
    SiteGrid site;                     /* the grid site_land() and site_height() read */
    uint8_t occ[SITE_SIZE][SITE_SIZE]; /* what is on each column of it */
    GenJob job;
} GenState;

/* This thread's. */
GenState *gen_state(void);

/* This thread uses gs (all zero to begin with) from now on; NULL: the
 * game's own again. Never hand the same one to two threads. */
void gen_state_use(GenState *gs);

#endif
