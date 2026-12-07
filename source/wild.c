#include <math.h>

#include "biome.h"
#include "block.h"
#include "creature_squid.h"
#include "terrain_noise.h"
#include "wild.h"
#include "world_coords.h"

/* WORLD-5: where horses and rabbits are made, and a rabbit's hop
 * (wild.h). Riding is horse.c; fish are wild_fish.c. */

#define HORSE_SALT 0x3E8F1A27u /* the horses' own numbers from the seed */

bool creature_swims(int kind)
{
    return kind == CREATURE_SQUID || kind == CREATURE_FISH;
}

int wild_group_kind(int kind, int biome)
{
    switch (biome) {
    case BIOME_SNOWY_PLAINS:
    case BIOME_SNOWY_TAIGA:
    case BIOME_DESERT:
        return CREATURE_RABBIT;
    default:
        return kind;
    }
}

int wild_horse_group(uint32_t seed, int cx, int cz, int *mx, int *mz)
{
    uint32_t h = noise_hash(seed ^ HORSE_SALT, cx, cz);

    if (h % WILD_HORSE_ONE_IN != 0)
        return 0;
    h = noise_hash(h, cx, cz); /* fresh numbers for the rest */
    *mx = cx * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    *mz = cz * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    return CREATURE_GROUP_MIN + (int)(h % (CREATURE_GROUP_MAX - CREATURE_GROUP_MIN + 1));
}

bool wild_ground_ok(int kind, int block)
{
    if (block == BLOCK_GRASS)
        return true;
    return kind == CREATURE_RABBIT &&
           (block == BLOCK_SNOWY_GRASS || block == BLOCK_SAND || block == BLOCK_SNOW || block == BLOCK_SNOW_LAYER);
}

int wild_chunk_group(const World *w, int cx, int cz, int *kind, int *mx, int *mz)
{
    const Chunk *c = world_chunk(w, cx, cz);
    int n = creature_group(w->seed, cx, cz, kind, mx, mz), biome;

    if (c == NULL)
        return 0;
    if (n > 0) {
        *kind = wild_group_kind(*kind, c->biome[*mz & (CHUNK_SIZE - 1)][*mx & (CHUNK_SIZE - 1)]);
        return n;
    }
    n = wild_horse_group(w->seed, cx, cz, mx, mz);
    if (n == 0)
        return 0;
    biome = c->biome[*mz & (CHUNK_SIZE - 1)][*mx & (CHUNK_SIZE - 1)];
    if (biome != BIOME_PLAINS && biome != BIOME_SAVANNA)
        return 0;
    *kind = CREATURE_HORSE;
    return n;
}

void wild_rabbit_hop(Creature *c, const World *w)
{
    if (c->kind != CREATURE_RABBIT || !c->walking || c->vy > 0.0f ||
        c->vx * c->vx + c->vz * c->vz < 0.01f || !creature_hits(c, w, c->x, c->y - 0.01f, c->z))
        return;
    c->vy = WILD_RABBIT_HOP; /* on the ground and going: up again */
}
