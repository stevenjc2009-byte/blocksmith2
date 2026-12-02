#include "ores.h"

#include "block.h"
#include "caves.h"
#include "structure.h"

/* Ore veins (ores.h): per ore, so many tries a chunk, each a walk of so
 * many steps from a random centre at a random height in the ore's band. */

typedef struct {
    uint8_t block;
    uint8_t veins; /* tries a chunk */
    uint8_t size;  /* blocks a vein walks */
    uint8_t max;   /* the highest the vein goes */
    uint8_t peak;  /* dye-: its centre's height two numbers added, likeliest half way */
} OreKind;

static const OreKind k_ores[] = {
    { BLOCK_COAL_ORE, 20, 16, ORE_COAL_MAX, 0 },
    { BLOCK_IRON_ORE, 20, 8, ORE_IRON_MAX, 0 },
    { BLOCK_GOLD_ORE, 2, 8, ORE_GOLD_MAX, 0 },
    { BLOCK_DIAMOND_ORE, 1, 7, ORE_DIAMOND_MAX, 0 },
    { BLOCK_LAPIS_ORE, 1, 7, ORE_LAPIS_MAX, 1 }, /* dye-: last, so the others are as they were */
    { BLOCK_RED_ORE, 8, 8, ORE_RED_MAX, 0 }, /* circ-: after it, the same */
};

#define ORE_KINDS ((int)(sizeof k_ores / sizeof k_ores[0]))
#define ORE_EDGE 2 /* a centre this far in from the chunk's sides */

/* The next of a chunk's random numbers (xorshift32, never zero). */
static uint32_t next(uint32_t *r)
{
    uint32_t x = *r;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *r = x;
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

void ores_apply(Chunk *c, uint32_t seed, int cx, int cz)
{
    int sx = 0, sz = 0, k, v, s;
    bool spawn = structure_spawn(seed, &sx, &sz);
    uint32_t r = seed * 0x9E3779B1u ^ (uint32_t)cx * 0x85EBCA77u ^ (uint32_t)cz * 0xC2B2AE3Du ^ 0x6F7265u;

    r = r ? r : 1;
    next(&r);
    for (k = 0; k < ORE_KINDS; k++) {
        const OreKind *o = &k_ores[k];

        for (v = 0; v < o->veins; v++) {
            int x = ORE_EDGE + (int)(next(&r) % (CHUNK_SIZE - 2 * ORE_EDGE));
            int z = ORE_EDGE + (int)(next(&r) % (CHUNK_SIZE - 2 * ORE_EDGE));
            int y = ORE_MIN + 1 + (int)(next(&r) % (uint32_t)(o->max - ORE_MIN));

            if (o->peak) /* dye-: ORE_MIN + 1 up to max, likeliest half way */
                y = ORE_MIN + 1 + (int)(next(&r) % (uint32_t)((o->max - ORE_MIN) / 2 + 1)) +
                    (int)(next(&r) % (uint32_t)((o->max - ORE_MIN + 1) / 2));

            for (s = 0; s < o->size; s++) {
                uint32_t step = next(&r);
                int wx = cx * CHUNK_SIZE + x, wz = cz * CHUNK_SIZE + z;
                bool clear = spawn && wx - sx <= CAVE_SPAWN_CLEAR && sx - wx <= CAVE_SPAWN_CLEAR &&
                             wz - sz <= CAVE_SPAWN_CLEAR && sz - wz <= CAVE_SPAWN_CLEAR;

                if (!clear && c->blocks[y][z][x] == BLOCK_STONE)
                    c->blocks[y][z][x] = o->block;
                switch (step % 6) { /* one step along one way */
                case 0: x++; break;
                case 1: x--; break;
                case 2: y++; break;
                case 3: y--; break;
                case 4: z++; break;
                default: z--; break;
                }
                x = clamp(x, 0, CHUNK_SIZE - 1);
                z = clamp(z, 0, CHUNK_SIZE - 1);
                y = clamp(y, ORE_MIN + 1, o->max);
            }
        }
    }
    ores_emerald_apply(c, seed, cx, cz); /* vil-: last, its own numbers */
}
