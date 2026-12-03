#ifndef VILLAGE_SITE_H
#define VILLAGE_SITE_H

#include <stdbool.h>
#include <stdint.h>

/* The ground round a village's middle, looked at once (roadmap row 4-05):
 * the height and kind of every column from 44 blocks west and north of the
 * middle to 44 east and south of it. Village planning works from this grid
 * instead of asking terrain_column() again and again. One grid is held at a
 * time: village_site.c is only used by village.c while it plans. */

#define SITE_HALF 44
#define SITE_SIZE (2 * SITE_HALF + 1)

/* Fill the grid round world column (cx, cz) from the seed. */
void site_load(uint32_t seed, int cx, int cz);

/* hitch- (12-01): the same in pieces, into a grid of the caller's own, so
 * a plan made meanwhile (site_load()) cannot spoil it. site_grid_begin()
 * starts g round (cx, cz) and returns how many pieces fill it;
 * site_grid_piece(g, k) fills piece k (0 to that - 1, any order);
 * site_use(g) makes the full g the grid site_land() and site_height() read. */
typedef struct {
    uint8_t height[SITE_SIZE][SITE_SIZE]; /* [z][x] from the grid's north-west corner */
    uint8_t land[SITE_SIZE][SITE_SIZE];
    int x0, z0, ccx0, ccz0, ncx;
    uint32_t seed;
} SiteGrid;

int site_grid_begin(SiteGrid *g, uint32_t seed, int cx, int cz);
void site_grid_piece(SiteGrid *g, int k);
void site_use(const SiteGrid *g);

/* True for a column of plains or hills inside the grid; false for water,
 * beach, river, mountains and anything outside it. */
bool site_land(int x, int z);

/* y of the top ground block of a column inside the grid, -1 outside. */
int site_height(int x, int z);

/* core- (12-03): the same two, of grid g (the planner holds its thread's:
 * Ctx.site), so its hot loops look for no thread's state. */
static inline bool site_land_in(const SiteGrid *g, int x, int z)
{
    int gx = x - g->x0, gz = z - g->z0;

    return gx >= 0 && gx < SITE_SIZE && gz >= 0 && gz < SITE_SIZE && g->land[gz][gx];
}

static inline int site_height_in(const SiteGrid *g, int x, int z)
{
    int gx = x - g->x0, gz = z - g->z0;

    return gx >= 0 && gx < SITE_SIZE && gz >= 0 && gz < SITE_SIZE ? g->height[gz][gx] : -1;
}

#endif
