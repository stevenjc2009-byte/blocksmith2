#include "block.h"
#include "block_door.h"
#include "dungeon.h"
#include "loot.h"
#include "rail.h"
#include "terrain.h"
#include "terrain_noise.h"

/* WORLD-2: a mineshaft's corridors through a chunk (dungeon.h). */

/* As a dungeon's (dungeon.c): dry ground is far enough over any level. */
_Static_assert(MINE_MIN_Y + MINE_SPAN - 1 + 4 + MINE_ROOF <= TERRAIN_SEA + 1, "a corridor's roof MINE_ROOF under the lowest dry ground");

#define SALT 0x313E5A4Fu
#define WAY_SALT 0x5BD1E995u
#define CELL_SALT 0x27D4EB2Fu

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

int mineshaft_level(uint32_t seed, int cx, int cz, int *ways)
{
    int rx = floor_div(cx, MINE_REGION), rz = floor_div(cz, MINE_REGION);
    uint32_t h = noise_hash(seed ^ SALT, rx, rz), w;

    *ways = 0;
    if (h % MINE_ODDS != 0)
        return -1;
    w = noise_hash(seed ^ WAY_SALT, cx, cz) % 4u; /* along x, along z, both, both */
    *ways = w == 0 ? 1 : w == 1 ? 2 : 3;
    return MINE_MIN_Y + (int)((h >> 8) % MINE_SPAN);
}

/* Cell (a along the corridor, height y, w across) of a corridor along z
 * (alongz) or x. */
static uint8_t *cell(Chunk *c, bool alongz, int a, int y, int w)
{
    return alongz ? &c->blocks[y][a][w] : &c->blocks[y][w][a];
}

/* May the slice across at a be dug: no column kept out
 * (dungeon_keep_out()), no water or lava in it or the slices beside it? */
static bool slice_ok(Chunk *c, const bool keep[CHUNK_SIZE][CHUNK_SIZE], bool alongz, int a, int y)
{
    int i, w, k;

    for (w = MINE_LO; w <= MINE_HI; w++) {
        int x = alongz ? w : a, z = alongz ? a : w;

        if (keep[z][x])
            return false;
    }
    for (i = a - 1; i <= a + 1; i++)
        for (w = MINE_LO - 1; w <= MINE_HI + 1; w++)
            for (k = y; k <= y + 4; k++)
                if (i >= 0 && i < CHUNK_SIZE && dungeon_fluid(*cell(c, alongz, i, k, w)))
                    return false;
    return true;
}

/* One corridor through the chunk; cross: the other way's is there too (no
 * frames or rails where they meet). */
static void corridor(Chunk *c, uint32_t seed, int cx, int cz, const bool keep[CHUNK_SIZE][CHUNK_SIZE], bool alongz, int y,
                     bool cross)
{
    int a, w, k, rail = BLOCK_RAIL + (alongz ? RAIL_Z : RAIL_X);
    uint32_t h0 = noise_hash(seed ^ CELL_SALT ^ (alongz ? 1u : 0u), cx, cz);
    int chest_at = (h0 >> 4) % MINE_CHEST_ODDS == 0 ? 1 + (int)((h0 >> 8) % 5u) : -1; /* off the crossing */

    for (a = 0; a < CHUNK_SIZE; a++) {
        bool meet = cross && a >= MINE_LO && a <= MINE_HI;
        uint32_t h = noise_hash(h0, a, y);

        if (!slice_ok(c, keep, alongz, a, y))
            continue;
        for (w = MINE_LO; w <= MINE_HI; w++) {
            uint8_t *floor = cell(c, alongz, a, y, w);

            for (k = 1; k <= 3; k++)
                *cell(c, alongz, a, y + k, w) = BLOCK_AIR;
            if (*floor == BLOCK_AIR)
                *floor = BLOCK_PLANKS; /* over a cave: a bridge */
        }
        if (meet)
            continue;
        if (a % MINE_FRAME == 0) { /* a support: two posts and a beam */
            for (k = 1; k <= 2; k++) {
                *cell(c, alongz, a, y + k, MINE_LO) = BLOCK_OAK_FENCE;
                *cell(c, alongz, a, y + k, MINE_HI) = BLOCK_OAK_FENCE;
            }
            for (w = MINE_LO; w <= MINE_HI; w++)
                *cell(c, alongz, a, y + 3, w) = BLOCK_PLANKS;
        } else if (h % MINE_WEB_ODDS == 0) {
            int side = (h >> 8) & 1u ? MINE_LO : MINE_HI, out = side == MINE_LO ? MINE_LO - 1 : MINE_HI + 1;

            /* In its roof's corner: rock over it and beside it, as a cave's. */
            if (block_opaque(*cell(c, alongz, a, y + 4, side)) && block_opaque(*cell(c, alongz, a, y + 3, out)))
                *cell(c, alongz, a, y + 3, side) = BLOCK_COBWEB;
        }
        if ((h >> 12) % 3u != 0)
            *cell(c, alongz, a, y + 1, (MINE_LO + MINE_HI) / 2) = (uint8_t)rail; /* two cells in three */
        if (a == chest_at) {
            int x = alongz ? MINE_HI : a, z = alongz ? a : MINE_HI;

            /* Against the far side, its front into the corridor. */
            if (c->blocks[y + 1][z][x] == BLOCK_AIR)
                loot_put(c, x, y + 1, z, alongz ? BLOCK_CHEST_WEST : BLOCK_CHEST_NORTH, LOOT_MINE);
        }
    }
}

/* Rock at (x, y, z) of the chunk (none past its sides), as caves_webs.c. */
static bool rock(const Chunk *c, int x, int y, int z)
{
    return x >= 0 && x < CHUNK_SIZE && z >= 0 && z < CHUNK_SIZE && block_opaque(c->blocks[y][z][x]);
}

/* A cave's cobweb the corridors dug beside may have lost its roof or its
 * last wall: such a one goes, so every web keeps the caves' rule. */
static void loose_webs(Chunk *c, int y)
{
    int x, z, k;

    for (k = y; k <= y + 4; k++)
        for (z = 0; z < CHUNK_SIZE; z++)
            for (x = 0; x < CHUNK_SIZE; x++)
                if (c->blocks[k][z][x] == BLOCK_COBWEB &&
                    !(rock(c, x, k + 1, z) &&
                      (rock(c, x + 1, k, z) || rock(c, x - 1, k, z) || rock(c, x, k, z + 1) || rock(c, x, k, z - 1))))
                    c->blocks[k][z][x] = BLOCK_AIR;
}

void mineshaft_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    bool keep[CHUNK_SIZE][CHUNK_SIZE];
    int ways, y = mineshaft_level(seed, cx, cz, &ways);

    if (y < 0)
        return;
    dungeon_keep_out(c, seed, cx, cz, col, keep); /* before either way is dug: the same for both */
    if (ways & 1)
        corridor(c, seed, cx, cz, keep, false, y, ways == 3);
    if (ways & 2)
        corridor(c, seed, cx, cz, keep, true, y, ways == 3);
    loose_webs(c, y);
}
