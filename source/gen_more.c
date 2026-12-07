#include "gen_more.h"

#include <stdlib.h>

#include "block.h"
#include "caves.h"
#include "structure.h"

/* See gen_more.h. */

static uint32_t mix(uint32_t seed, int x, int y, int z, uint32_t salt)
{
    uint32_t h = seed ^ salt;

    h = (h ^ (uint32_t)x * 0x85EBCA77u) * 0x9E3779B1u;
    h = (h ^ (uint32_t)y * 0xC2B2AE3Du) * 0x85EBCA77u;
    h = (h ^ (uint32_t)z * 0x27D4EB2Fu) * 0x9E3779B1u;
    return h ^ (h >> 15);
}

static int floor_div(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

/* One rock patch: box (bx, by, bz) of the grid has one in GEN_ROCK_ODDS, a
 * ball at a place in the box, radius 2 or 3, of one of the three rocks. */
static void patch(Chunk *c, uint32_t seed, int cx, int cz, int bx, int by, int bz, bool spawn, int sx, int sz)
{
    uint32_t h = mix(seed, bx, by, bz, 0x50C4u);
    int px, py, pz, r2, rock, x, y, z;

    if (h % GEN_ROCK_ODDS != 0)
        return;
    px = bx * GEN_ROCK_BOX + (int)((h >> 8) % GEN_ROCK_BOX);
    py = by * GEN_ROCK_BOX + (int)((h >> 12) % GEN_ROCK_BOX);
    pz = bz * GEN_ROCK_BOX + (int)((h >> 16) % GEN_ROCK_BOX);
    r2 = (h >> 20) & 1 ? 9 : 5;
    rock = BLOCK_RED_ROCK + (int)((h >> 22) % 3u);
    for (z = pz - 3; z <= pz + 3; z++)
        for (x = px - 3; x <= px + 3; x++)
            for (y = py - 3; y <= py + 3; y++) {
                int lx = x - cx * CHUNK_SIZE, lz = z - cz * CHUNK_SIZE;

                if (lx < 0 || lx >= CHUNK_SIZE || lz < 0 || lz >= CHUNK_SIZE || y < 1 || y >= WORLD_HEIGHT ||
                    (spawn && abs(x - sx) <= CAVE_SPAWN_CLEAR && abs(z - sz) <= CAVE_SPAWN_CLEAR))
                    continue; /* the spawn column's ground is left whole, as for the caves */
                if ((x - px) * (x - px) + (y - py) * (y - py) + (z - pz) * (z - pz) <= r2 &&
                    c->blocks[y][lz][lx] == BLOCK_STONE)
                    c->blocks[y][lz][lx] = (uint8_t)rock;
            }
}

static bool open_cell(const Chunk *c, int x, int y, int z)
{
    int b;

    if (x < 0 || x >= CHUNK_SIZE || z < 0 || z >= CHUNK_SIZE || y < 0 || y >= WORLD_HEIGHT)
        return false;
    b = c->blocks[y][z][x];
    return b == BLOCK_AIR || b == BLOCK_WATER;
}

void gen_more_apply(Chunk *c, uint32_t seed, int cx, int cz, const TerrainColumn col[CHUNK_SIZE][CHUNK_SIZE])
{
    int bx, by, bz, x, y, z, sx = 0, sz = 0;
    bool spawn = structure_spawn(seed, &sx, &sz);
    int bx0 = floor_div(cx * CHUNK_SIZE - 3, GEN_ROCK_BOX), bx1 = floor_div(cx * CHUNK_SIZE + CHUNK_SIZE + 2, GEN_ROCK_BOX);
    int bz0 = floor_div(cz * CHUNK_SIZE - 3, GEN_ROCK_BOX), bz1 = floor_div(cz * CHUNK_SIZE + CHUNK_SIZE + 2, GEN_ROCK_BOX);

    for (bz = bz0; bz <= bz1; bz++)
        for (bx = bx0; bx <= bx1; bx++)
            for (by = 0; by < 7; by++) /* centres from y 0 to 55 */
                patch(c, seed, cx, cz, bx, by, bz, spawn, sx, sz);
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z, top = col[z][x].height - GEN_DEEP;

            for (y = 2; y <= top && y < WORLD_HEIGHT; y++) {
                uint32_t h;

                if (c->blocks[y][z][x] != BLOCK_STONE)
                    continue;
                h = mix(seed, wx, y, wz, 0xA055u);
                if (y <= GEN_CRYSTAL_MAX_Y && h % GEN_CRYSTAL_ODDS == 0 && c->blocks[y - 1][z][x] == BLOCK_AIR) {
                    c->blocks[y][z][x] = BLOCK_GLOW_CRYSTAL;
                    continue;
                }
                if (mix(seed, wx >> 2, y >> 2, wz >> 2, 0x3055u) % GEN_MOSS_ODDS == 0 && (h >> 8) % 10u < 6u &&
                    (open_cell(c, x, y + 1, z) || open_cell(c, x, y - 1, z) || open_cell(c, x + 1, y, z) ||
                     open_cell(c, x - 1, y, z) || open_cell(c, x, y, z + 1) || open_cell(c, x, y, z - 1)))
                    c->blocks[y][z][x] = BLOCK_MOSS_BLOCK;
            }
        }
}
