#include "farm.h"

#include "block.h"
#include "cane.h"
#include "chunk.h"
#include "cocoa.h"
#include "crops.h"
#include "dim.h"
#include "dim_crop.h"
#include "item.h"
#include "light.h"
#include "melon.h"
#include "monster.h"
#include "sapling.h"
#include "shape_world.h"
#include "stats.h"
#include "tool.h"

/* A hash of the world's seed and a place, its bits well mixed. */
static uint32_t mix(uint32_t seed, int x, int y, int z)
{
    uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^
                 (uint32_t)z * 0x27D4EB2Fu ^ 0x5EED5u;

    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    h ^= h >> 12;
    h *= 0x297A2D39u;
    h ^= h >> 15;
    return h;
}

int farm_seeds(uint32_t seed, int x, int y, int z, int block)
{
    if (block == BLOCK_SHORT_GRASS)
        return mix(seed, x, y, z) % FARM_GRASS_SEEDS == 0;
    if (block == BLOCK_TALL_GRASS || block == BLOCK_LARGE_FERN) /* BLK-19: twice as often */
        return mix(seed, x, y, z) % (FARM_GRASS_SEEDS / 2) == 0;
    if (block == BLOCK_WHEAT_RIPE)
        return 1 + (int)(mix(seed, x, y, z) % FARM_RIPE_SEEDS_MAX);
    return 0;
}

int farm_use(World *w, int held, int x, int y, int z)
{
    int b;

    if (y < 0 || y + 1 >= WORLD_HEIGHT || world_get(w, x, y + 1, z) != BLOCK_AIR)
        return FARM_NONE;
    b = world_get(w, x, y, z);
    if (tool_kind(held) == TOOL_HOE && (b == BLOCK_GRASS || b == BLOCK_SNOWY_GRASS || b == BLOCK_DIRT)) {
        world_set(w, x, y, z, BLOCK_FARMLAND);
        return FARM_TILLED;
    }
    if (dim_crop_planted(held) > 0 && b == BLOCK_FARMLAND) /* DIM-17: wheat marked with its dimension */
        return world_set_shape(w, x, y + 1, z, BLOCK_WHEAT, dim_crop_planted(held)) ? FARM_PLANTED : FARM_NONE;
    if (crop_planted_by(held) != BLOCK_AIR && b == BLOCK_FARMLAND) { /* PLAY-7: carrots, potatoes too */
        world_set(w, x, y + 1, z, crop_planted_by(held));
        return FARM_PLANTED;
    }
    if (melon_stem_for(held) != BLOCK_AIR && b == BLOCK_FARMLAND) { /* mel- */
        world_set(w, x, y + 1, z, melon_stem_for(held));
        return FARM_PLANTED;
    }
    return FARM_NONE;
}

#define FARM_LAYER (CHUNK_SIZE * CHUNK_SIZE)
#define FARM_CELLS (WORLD_HEIGHT * FARM_LAYER) /* a power of two: picked by a mask */
#define FARM_SIDE (2 * FARM_REACH + 1)

typedef char farm_cells_pow2[(FARM_CELLS & (FARM_CELLS - 1)) == 0 ? 1 : -1];

static uint32_t next(uint32_t *r) /* xorshift32 */
{
    uint32_t x = *r;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *r = x;
}

void farm_clock_init(FarmClock *f, uint32_t seed)
{
    f->rng = seed * 2654435761u ^ 0x6d2b79f5u;
    if (f->rng == 0)
        f->rng = 1; /* xorshift's one stuck state */
    f->carry = 0.0f;
    f->rain = false;
}

bool farm_lit(const World *w, int x, int y, int z)
{
    return monster_open_sky(w, x, y, z) || light_world_level(w, x, y, z) >= FARM_LIGHT_TORCH;
}

bool farm_wet(const World *w, bool rain, int x, int y, int z)
{
    int dx, dz, dy;

    if (rain && dim_info(w->dim)->weather)
        return true; /* DIM-9: not where the weather never reaches */
    for (dy = 0; dy <= 1; dy++)
        for (dz = -FARM_WET_RANGE; dz <= FARM_WET_RANGE; dz++)
            for (dx = -FARM_WET_RANGE; dx <= FARM_WET_RANGE; dx++)
                if (block_is_water(world_get(w, x + dx, y + dy, z + dz)))
                    return true;
    return false;
}

bool farm_grow(FarmClock *f, World *w, int pcx, int pcz, float dt, int at[3])
{
    float due = f->carry + dt * ((float)FARM_CELLS / FARM_STAGE_SECONDS);
    int n, k, s, start;

    if (!(due >= 1.0f)) {
        f->carry = due > 0.0f ? due : 0.0f;
        return false;
    }
    if (due > FARM_SAMPLES_MAX) {
        n = FARM_SAMPLES_MAX;
        f->carry = 0.0f;
    } else {
        n = (int)due;
        f->carry = due - (float)n;
    }
    start = (int)(next(&f->rng) % (FARM_SIDE * FARM_SIDE)); /* no chunk first always */
    for (k = 0; k < FARM_SIDE * FARM_SIDE; k++) {
        int c = (start + k) % (FARM_SIDE * FARM_SIDE);
        int cx = pcx - FARM_REACH + c % FARM_SIDE, cz = pcz - FARM_REACH + c / FARM_SIDE;
        const Chunk *ch = world_chunk(w, cx, cz);
        const uint8_t *b;

        if (!ch)
            continue;
        b = &ch->blocks[0][0][0]; /* [y][z][x] */
        for (s = 0; s < n; s++) {
            int i = (int)(next(&f->rng) & (FARM_CELLS - 1));

            if (b[i] >= BLOCK_OAK_SAPLING && b[i] <= BLOCK_ACACIA_SAPLING && /* blk-: a tree, at times */
                next(&f->rng) % SAPLING_ODDS == 0 && i >= FARM_LAYER) {
                at[0] = cx * CHUNK_SIZE + i % CHUNK_SIZE;
                at[1] = i / FARM_LAYER;
                at[2] = cz * CHUNK_SIZE + i / CHUNK_SIZE % CHUNK_SIZE;
                if (sapling_grow(w, at[0], at[1], at[2], next(&f->rng)))
                    return true;
                continue;
            }
            if (block_cocoa_next(b[i]) != BLOCK_AIR && next(&f->rng) % COCOA_ODDS == 0) { /* cocoa-: a young pod */
                at[0] = cx * CHUNK_SIZE + i % CHUNK_SIZE;
                at[1] = i / FARM_LAYER;
                at[2] = cz * CHUNK_SIZE + i / CHUNK_SIZE % CHUNK_SIZE;
                if (cocoa_grow(w, at[0], at[1], at[2], at))
                    return true;
                continue;
            }
            if (b[i] == BLOCK_SUGAR_CANE && i + FARM_LAYER < FARM_CELLS && /* itm-: its top piece grows */
                b[i + FARM_LAYER] == BLOCK_AIR && next(&f->rng) % CANE_ODDS == 0) {
                at[0] = cx * CHUNK_SIZE + i % CHUNK_SIZE;
                at[1] = i / FARM_LAYER;
                at[2] = cz * CHUNK_SIZE + i / CHUNK_SIZE % CHUNK_SIZE;
                if (cane_grow(w, at[0], at[1], at[2], at))
                    return true;
                continue;
            }

            if (b[i] == BLOCK_FARMLAND && i + FARM_LAYER < FARM_CELLS && /* dry and bare: back to dirt */
                !block_is_crop(b[i + FARM_LAYER])) {
                at[0] = cx * CHUNK_SIZE + i % CHUNK_SIZE;
                at[1] = i / FARM_LAYER;
                at[2] = cz * CHUNK_SIZE + i / CHUNK_SIZE % CHUNK_SIZE;
                if (!farm_wet(w, f->rain, at[0], at[1], at[2])) {
                    world_set(w, at[0], at[1], at[2], BLOCK_DIRT);
                    return true;
                }
                continue;
            }
            if (block_is_stem(b[i]) && i >= FARM_LAYER && b[i - FARM_LAYER] == BLOCK_FARMLAND) { /* mel- */
                at[0] = cx * CHUNK_SIZE + i % CHUNK_SIZE;
                at[1] = i / FARM_LAYER;
                at[2] = cz * CHUNK_SIZE + i / CHUNK_SIZE % CHUNK_SIZE;
                if ((!farm_wet(w, f->rain, at[0], at[1] - 1, at[2]) || !farm_lit(w, at[0], at[1], at[2])) &&
                    next(&f->rng) % FARM_DRY_ODDS != 0)
                    continue; /* dry or dark: slower (MECH-15) */
                if (melon_grow(w, at[0], at[1], at[2], next(&f->rng), at))
                    return true;
                continue;
            }
            if (crop_grows(b[i]) && i >= FARM_LAYER && /* wheat; PLAY-7: carrots, potatoes */
                b[i - FARM_LAYER] == BLOCK_FARMLAND) {
                at[0] = cx * CHUNK_SIZE + i % CHUNK_SIZE;
                at[1] = i / FARM_LAYER;
                at[2] = cz * CHUNK_SIZE + i / CHUNK_SIZE % CHUNK_SIZE;
                if ((!farm_wet(w, f->rain, at[0], at[1] - 1, at[2]) || !farm_lit(w, at[0], at[1], at[2])) &&
                    next(&f->rng) % FARM_DRY_ODDS != 0)
                    continue; /* dry or dark: slower (MECH-15) */
                dim_crop_set(w, at[0], at[1], at[2], b[i] + 1); /* DIM-17: keeps a shifted crop's mark */
                if (b[i] + 1 == BLOCK_WHEAT_RIPE)
                    stats_bump(STATS_CROPS, 1); /* MECH-24 */
                return true;
            }
        }
    }
    return false;
}
