#include "glass_gen.h"

#include <string.h>

#include "biome.h"
#include "block.h"
#include "chunk_state.h"
#include "terrain_noise.h"

/* DIM-5: the Glasswild's land (glass_gen.h). */

#define SALT 0x6C455A55u /* its own noise, not the other worlds' */

static const NoiseLayer k_roll = { 41, 3, 2, 6 }; /* bumps about 18 blocks apart */

/* Floor division, for cells left of and behind the origin. */
static int cell_of(int v)
{
    return v >= 0 ? v / GLASS_CELL : -((-v + GLASS_CELL - 1) / GLASS_CELL);
}

int glass_ground(uint32_t seed, int x, int z)
{
    return GLASS_GROUND_LO + noise_value(seed ^ SALT, &k_roll, x, z) * GLASS_GROUND_SPAN / NOISE_ONE;
}

int glass_spire_top(uint32_t seed, int x, int z, bool *tip)
{
    int gx = cell_of(x), gz = cell_of(z), mx, mz, dx, dz, top;
    uint32_t h = noise_hash(seed ^ SALT ^ 0x5B1Eu, gx, gz);

    *tip = false;
    if (h % GLASS_SPIRE_ONE_IN != 0)
        return -1;
    /* Its middle 2 .. GLASS_CELL - 3 into the cell: the 3 x 3 never leaves it. */
    mx = gx * GLASS_CELL + 2 + (int)(h >> 8) % (GLASS_CELL - 4);
    mz = gz * GLASS_CELL + 2 + (int)(h >> 16) % (GLASS_CELL - 4);
    dx = x - mx;
    dz = z - mz;
    if (dx < -1 || dx > 1 || dz < -1 || dz > 1)
        return -1;
    top = glass_ground(seed, mx, mz) + GLASS_SPIRE_MIN + (int)(h >> 24) % GLASS_SPIRE_SPAN;
    *tip = dx == 0 && dz == 0;
    return *tip ? top : top - (top - glass_ground(seed, mx, mz)) / 3; /* the sides stop lower */
}

void glass_gen_chunk(Chunk *c, uint32_t seed, int cx, int cz)
{
    int x, y, z;

    memset(c->blocks, BLOCK_AIR, sizeof c->blocks);
    memset(c->biome, BIOME_DESERT, sizeof c->biome); /* sand, dry: and the same bytes every time */
    for (z = 0; z < CHUNK_SIZE; z++)
        for (x = 0; x < CHUNK_SIZE; x++) {
            int wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z;
            bool tip;
            int g = glass_ground(seed, wx, wz), top = glass_spire_top(seed, wx, wz, &tip);

            for (y = 0; y <= g && y < WORLD_HEIGHT; y++)
                c->blocks[y][z][x] = (uint8_t)(y == g ? BLOCK_SAND : y >= g - 3 ? BLOCK_SANDSTONE : BLOCK_STONE);
            for (y = g + 1; y <= top && y < WORLD_HEIGHT; y++)
                c->blocks[y][z][x] = (uint8_t)(y == top && tip ? BLOCK_GLOW_CRYSTAL : BLOCK_GLASS);
        }
    chunk_state_clear(c); /* none from whatever c held before */
}
