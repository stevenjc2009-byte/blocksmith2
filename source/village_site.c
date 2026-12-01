#include "village_site.h"

#include "structure.h"
#include "terrain.h"

static SiteGrid s_g; /* the grid site_land() and site_height() read */

/* hitch- (12-01): a grid a chunk at a time, so a plan can be made over
 * frames (gen_job.h); site_load() does them all at once. */
int site_grid_begin(SiteGrid *g, uint32_t seed, int cx, int cz)
{
    int x0 = cx - SITE_HALF, z0 = cz - SITE_HALF;

    g->seed = seed;
    g->x0 = x0;
    g->z0 = z0;
    g->ccx0 = structure_floor_div(x0, CHUNK_SIZE);
    g->ccz0 = structure_floor_div(z0, CHUNK_SIZE);
    g->ncx = structure_floor_div(x0 + SITE_SIZE - 1, CHUNK_SIZE) - g->ccx0 + 1;
    return g->ncx * (structure_floor_div(z0 + SITE_SIZE - 1, CHUNK_SIZE) - g->ccz0 + 1);
}

void site_grid_piece(SiteGrid *g, int k)
{
    TerrainColumn cols[CHUNK_SIZE][CHUNK_SIZE];
    int ccx = g->ccx0 + k % g->ncx, ccz = g->ccz0 + k / g->ncx, x, z;

    terrain_chunk_columns(g->seed, ccx, ccz, cols);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int gx = ccx * CHUNK_SIZE + x - g->x0, gz = ccz * CHUNK_SIZE + z - g->z0;
            if (gx < 0 || gx >= SITE_SIZE || gz < 0 || gz >= SITE_SIZE)
                continue;
            g->height[gz][gx] = (uint8_t)cols[z][x].height;
            g->land[gz][gx] = cols[z][x].kind == TERRAIN_PLAINS || cols[z][x].kind == TERRAIN_HILLS;
        }
}

void site_use(const SiteGrid *g)
{
    s_g = *g;
}

void site_load(uint32_t seed, int cx, int cz)
{
    int k, n = site_grid_begin(&s_g, seed, cx, cz);

    for (k = 0; k < n; k++)
        site_grid_piece(&s_g, k);
}

bool site_land(int x, int z)
{
    int gx = x - s_g.x0, gz = z - s_g.z0;

    return gx >= 0 && gx < SITE_SIZE && gz >= 0 && gz < SITE_SIZE && s_g.land[gz][gx];
}

int site_height(int x, int z)
{
    int gx = x - s_g.x0, gz = z - s_g.z0;

    return gx >= 0 && gx < SITE_SIZE && gz >= 0 && gz < SITE_SIZE ? s_g.height[gz][gx] : -1;
}
