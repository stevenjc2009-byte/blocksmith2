#include <stdbool.h>
#include <string.h>

#include "chunk.h"
#include "terrain.h"
#include "test.h"
#include "world.h"

/* The small test world other tests share (test.h), kept apart from
 * test_world.c for its length. */

#define LO (SMALL_MIN * CHUNK_SIZE)                 /* first block, -32 */
#define HI ((SMALL_MIN + SMALL_CHUNKS) * CHUNK_SIZE) /* one past the last, 32 */

void test_world_small(World *w, uint32_t seed)
{
    int cx, cz;

    memset(w, 0xA5, sizeof *w); /* whatever was there before must not matter */
    world_init(w, seed);
    for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
        for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++)
            world_load(w, cx, cz);
}

uint32_t test_land_seed(void)
{
    static uint32_t s_land;
    static bool s_found;
    uint32_t seed;
    int x, z;

    for (seed = 2026u; !s_found; seed++) {
        bool dry = true;

        for (z = LO; z < HI && dry; z++)
            for (x = LO; x < HI && dry; x++) {
                TerrainKind k = terrain_column(seed, x, z).kind;

                dry = k == TERRAIN_PLAINS || k == TERRAIN_HILLS;
            }
        if (dry) {
            s_land = seed;
            s_found = true;
        }
    }
    return s_land;
}

void test_world_cleared(World *w)
{
    int cx, cz;

    test_world_small(w, 0u);
    for (cz = SMALL_MIN; cz < SMALL_MIN + SMALL_CHUNKS; cz++)
        for (cx = SMALL_MIN; cx < SMALL_MIN + SMALL_CHUNKS; cx++)
            chunk_clear(test_slot_chunk(w, cx, cz));
}

Chunk *test_slot_chunk(World *w, int cx, int cz)
{
    return &w->slots[world_slot(cz)][world_slot(cx)].chunk;
}
