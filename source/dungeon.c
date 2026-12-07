#include <stdlib.h>

#include "block.h"
#include "block_door.h"
#include "block_ore.h"
#include "caves.h"
#include "dungeon.h"
#include "loot.h"
#include "structure.h"
#include "terrain.h"
#include "terrain_noise.h"
#include "ruins.h"
#include "village.h"

/* WORLD-2: a dungeon (dungeon.h). Mineshafts are mineshaft.c. */

/* The ground's roof rule needs no test of its own: a column not kept out
 * is over the sea (dungeon_keep_out()), so its ground is higher than any
 * room's roof by DUNGEON_ROOF or more. */
_Static_assert(DUNGEON_MIN_Y + DUNGEON_SPAN - 1 + DUNGEON_HIGH + 1 + DUNGEON_ROOF <= TERRAIN_SEA + 1,
               "a dungeon's roof DUNGEON_ROOF under the lowest dry ground");

#define SALT 0xD0496E05u
#define PLACE_SALT 0x0D6E0A11u

bool dungeon_fluid(int block)
{
    return block_is_water(block) || block_is_lava(block);
}

/* A box of world columns, inclusive; none when x0 > x1. */
typedef struct {
    int x0, z0, x1, z1;
} KeepBox;

static bool in_box(const KeepBox *b, int x, int z)
{
    return x >= b->x0 && x <= b->x1 && z >= b->z0 && z <= b->z1;
}

/* The boxes chunk (cx, cz) keeps out of: the spawn's clear ground, the
 * village's box and the ruin's footprint of its regions (as
 * trees_blocked()), each looked up once for the whole chunk. */
static void keep_boxes(uint32_t seed, int cx, int cz, KeepBox out[3])
{
    const VillagePlan *v = village_get(seed, structure_floor_div(cx, VILLAGE_REGION_CHUNKS),
                                       structure_floor_div(cz, VILLAGE_REGION_CHUNKS));
    const RuinPlan *r = ruin_get(seed, structure_floor_div(cx, RUIN_REGION_CHUNKS), structure_floor_div(cz, RUIN_REGION_CHUNKS));
    int sx, sz, i;

    for (i = 0; i < 3; i++)
        out[i] = (KeepBox){ 1, 0, 0, 0 };
    if (structure_spawn(seed, &sx, &sz))
        out[0] = (KeepBox){ sx - CAVE_SPAWN_CLEAR, sz - CAVE_SPAWN_CLEAR, sx + CAVE_SPAWN_CLEAR, sz + CAVE_SPAWN_CLEAR };
    if (v != NULL)
        out[1] = (KeepBox){ v->x0, v->z0, v->x1, v->z1 };
    if (r != NULL)
        out[2] = (KeepBox){ r->x0, r->z0, r->x0 + r->width - 1, r->z0 + r->depth - 1 };
}

void dungeon_keep_out(const Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE],
                      bool out[CHUNK_SIZE][CHUNK_SIZE])
{
    static const unsigned k_all[4] = { 0xFFFFu, 0xFFFFu, 0xFFFFu, 0xFFFFu };
    bool wet[CHUNK_SIZE][CHUNK_SIZE];
    int edge[4][CHUNK_SIZE], x, y, z;
    KeepBox box[3];

    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            wet[z][x] = col[z][x].height <= TERRAIN_SEA;
            for (y = 0; y < WORLD_HEIGHT && !wet[z][x]; y++)
                wet[z][x] = block_is_water(c->blocks[y][z][x]);
        }
    terrain_edge_heights(seed, cx, cz, k_all, edge);
    keep_boxes(seed, cx, cz, box);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z;

            out[z][x] = wet[z][x] || (x > 0 ? wet[z][x - 1] : edge[0][z] <= TERRAIN_SEA) ||
                        (x + 1 < CHUNK_SIZE ? wet[z][x + 1] : edge[1][z] <= TERRAIN_SEA) ||
                        (z > 0 ? wet[z - 1][x] : edge[2][x] <= TERRAIN_SEA) ||
                        (z + 1 < CHUNK_SIZE ? wet[z + 1][x] : edge[3][x] <= TERRAIN_SEA) ||
                        in_box(&box[0], wx, wz) || in_box(&box[1], wx, wz) || in_box(&box[2], wx, wz);
        }
}

bool dungeon_plan(uint32_t seed, int cx, int cz, int *x, int *y, int *z, int *hx, int *hz)
{
    uint32_t h = noise_hash(seed ^ SALT, cx, cz);

    if (h % DUNGEON_ODDS != 0)
        return false;
    h = noise_hash(h, cx, cz); /* fresh numbers for the rest */
    *hx = 2 + (int)(h & 1u);
    *hz = 2 + (int)((h >> 1) & 1u);
    h >>= 2;
    *x = *hx + 1 + (int)(h % (unsigned)(CHUNK_SIZE - 2 * (*hx + 1))); /* the walls inside the chunk */
    h /= 16;
    *z = *hz + 1 + (int)(h % (unsigned)(CHUNK_SIZE - 2 * (*hz + 1)));
    h /= 16;
    *y = DUNGEON_MIN_Y + (int)(h % DUNGEON_SPAN);
    return true;
}

/* May the room (walls and all) go here: dry, no column kept out
 * (dungeon_keep_out(), which keeps it deep enough too)? */
static bool room_ok(const Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE],
                    int x0, int x1, int y0, int y1, int z0, int z1)
{
    bool keep[CHUNK_SIZE][CHUNK_SIZE];
    int x, y, z;

    dungeon_keep_out(c, seed, cx, cz, col, keep);
    for (z = z0; z <= z1; z++)
        for (x = x0; x <= x1; x++) {
            if (keep[z][x])
                return false;
            for (y = y0; y <= y1; y++)
                if (dungeon_fluid(c->blocks[y][z][x]))
                    return false;
        }
    return true;
}

/* A chest against wall side k (0 -x, 1 +x, 2 -z, 3 +z) of the room, its
 * front into the room, at along (a number to pick the place). */
static void chest(Chunk *c, int x, int y, int z, int hx, int hz, int k, uint32_t along)
{
    static const int k_face[4] = { BLOCK_CHEST, BLOCK_CHEST_WEST, BLOCK_CHEST_SOUTH, BLOCK_CHEST_NORTH };
    int px, pz;

    if (k < 2) {
        px = k == 0 ? x - hx : x + hx;
        pz = z - hz + (int)(along % (unsigned)(2 * hz + 1));
    } else {
        pz = k == 2 ? z - hz : z + hz;
        px = x - hx + (int)(along % (unsigned)(2 * hx + 1));
    }
    if (c->blocks[y + 1][pz][px] == BLOCK_AIR)
        loot_put(c, px, y + 1, pz, k_face[k], LOOT_DUNGEON);
}

void dungeon_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    int x, y, z, hx, hz, i, j, k, top;
    uint32_t h;

    if (!dungeon_plan(seed, cx, cz, &x, &y, &z, &hx, &hz) ||
        !room_ok(c, seed, cx, cz, col, x - hx - 1, x + hx + 1, y, y + DUNGEON_HIGH + 1, z - hz - 1, z + hz + 1))
        return;
    top = y + DUNGEON_HIGH + 1;
    for (j = z - hz - 1; j <= z + hz + 1; j++)
        for (i = x - hx - 1; i <= x + hx + 1; i++)
            for (k = y; k <= top; k++) {
                bool inside = abs(i - x) <= hx && abs(j - z) <= hz && k > y && k < top;
                uint8_t *cell = &c->blocks[k][j][i];

                h = noise_hash(seed ^ PLACE_SALT ^ (uint32_t)k * 0x9E3779B9u, cx * CHUNK_SIZE + i, cz * CHUNK_SIZE + j);
                if (inside)
                    *cell = BLOCK_AIR;
                else if (k == y || k == top || *cell != BLOCK_AIR) /* a cave's open wall cell stays: the way in */
                    *cell = (uint8_t)(h % (k == y ? 3u : 4u) == 0 ? BLOCK_MOSSY_COBBLESTONE : BLOCK_COBBLESTONE);
            }
    h = noise_hash(seed ^ PLACE_SALT, cx, cz);
    chest(c, x, y, z, hx, hz, (int)(h % 4u), h >> 4);
    if ((h >> 12) & 1u)
        chest(c, x, y, z, hx, hz, (int)((h % 4u) ^ 1u), h >> 16); /* the other side's wall */
}
