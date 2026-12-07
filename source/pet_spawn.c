#include <math.h>
#include <string.h>

#include "block.h"
#include "pet.h"
#include "structure.h"
#include "terrain.h"
#include "terrain_noise.h"
#include "village.h"
#include "world_coords.h"

/* Wild wolves and village cats, made near the player (pet.h). */

#define WOLF_SALT 0x3E71B5C9u /* the packs' own numbers from the seed */
#define PLACE_SALT 0x6A2D94E1u

int pet_wolf_group(uint32_t seed, int cx, int cz, int *mx, int *mz)
{
    uint32_t h = noise_hash(seed ^ WOLF_SALT, cx, cz);

    if (h % PET_WOLF_ONE_IN != 0)
        return 0;
    h = noise_hash(h, cx, cz); /* fresh numbers for the rest */
    *mx = cx * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    *mz = cz * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    return PET_PACK_MIN + (int)(h % (PET_PACK_MAX - PET_PACK_MIN + 1));
}

bool pet_wolf_biome(int biome)
{
    return biome == BIOME_FOREST || biome == BIOME_BIRCH_FOREST || biome == BIOME_DARK_FOREST ||
           biome == BIOME_TAIGA || biome == BIOME_SNOWY_TAIGA;
}

bool pet_spot(const World *w, int x, int z, bool grass, float *y)
{
    int top, b = BLOCK_AIR, up;

    for (top = WORLD_HEIGHT - 1; top >= 0; top--) {
        b = world_get(w, x, top, z);
        if (b != BLOCK_AIR && !block_is_plant(b) && b != BLOCK_SNOW_LAYER) /* WORLD-3: the ground under the snow */
            break;
    }
    if (top < 0 || top + 2 >= WORLD_HEIGHT || block_is_water(b) || !block_solid(b) ||
        (b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES) ||
        (grass && b != BLOCK_GRASS && b != BLOCK_SNOWY_GRASS))
        return false;
    up = world_get(w, x, top + 1, z);
    if ((up != BLOCK_AIR && !block_is_plant(up) && up != BLOCK_SNOW_LAYER) || world_get(w, x, top + 2, z) != BLOCK_AIR)
        return false;
    *y = (float)(top + 1);
    return true;
}

static bool loaded_at(const World *w, float x, float z)
{
    return world_chunk(w, block_to_chunk((int)floorf(x)), block_to_chunk((int)floorf(z))) != NULL;
}

/* Is a wild pet of kind within r of (x, z)? */
static bool wild_near(const Creatures *cs, int kind, float x, float z, float r)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];

        if (c->live && c->kind == kind && !(c->pet & CREATURE_PET_TAMED) &&
            (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z) <= r * r)
            return true;
    }
    return false;
}

/* n pets of kind round column (mx, mz), each on a standing spot within spread. */
static int make(Creatures *cs, const World *w, int kind, int n, int mx, int mz, int spread, uint32_t salt)
{
    int k, j, made = 0, at[PET_PACK_MAX][2];

    for (k = 0; k < n && pets_wild(cs) < PET_WILD_MAX; k++) {
        uint32_t h = noise_hash(w->seed ^ PLACE_SALT ^ salt ^ ((uint32_t)k * 0x9E3779B9u), mx, mz);
        int x = mx + (int)(h % (uint32_t)(2 * spread + 1)) - spread;
        int z = mz + (int)((h / 16) % (uint32_t)(2 * spread + 1)) - spread;
        bool taken = false;
        float y;
        Creature *c;

        for (j = 0; j < made; j++)
            taken |= at[j][0] == x && at[j][1] == z;
        if (taken || !loaded_at(w, (float)x, (float)z) || !pet_spot(w, x, z, kind == CREATURE_WOLF, &y))
            continue;
        c = creatures_room(cs, w, (float)x + 0.5f, (float)z + 0.5f);
        if (c == NULL)
            break;
        memset(c, 0, sizeof *c);
        c->live = true;
        c->kind = kind;
        c->x = (float)x + 0.5f;
        c->y = y;
        c->z = (float)z + 0.5f;
        c->yaw = (float)((h >> 16) % 360u) * 0.017453293f;
        c->t = -1.0f;
        c->lit_age = CREATURE_LIGHT_REFRESH;
        c->rng = h | 1u;
        c->aim = c->yaw;
        at[made][0] = x;
        at[made][1] = z;
        made++;
    }
    return made;
}

#ifdef BS2_TEST_PET
/* Emulator checks only (make EXTRA_DEFS=-DBS2_TEST_PET): once, a tamed
 * sitting wolf 3 blocks north of the player and a tamed sitting cat beside
 * it, turned three-quarters to the player. */
static void test_pets(Creatures *cs, const World *w, float px, float pz)
{
    static bool done;
    int k;

    if (done)
        return;
    for (k = 0; k < 2; k++) {
        float x = floorf(px) + 0.5f + (k ? 1.6f : -0.4f), z = floorf(pz) + 0.5f - 3.0f, y;
        Creature *c;

        if (!pet_spot(w, (int)floorf(x), (int)floorf(z), false, &y))
            return;
        c = creatures_room(cs, w, x, z);
        if (c == NULL)
            return;
        memset(c, 0, sizeof *c);
        c->live = true;
        c->kind = k ? CREATURE_CAT : CREATURE_WOLF;
        c->x = x;
        c->y = y;
        c->z = z;
        c->yaw = 1.5707963f + (k ? -0.7f : 0.7f);
        c->t = -1.0f;
        c->lit_age = CREATURE_LIGHT_REFRESH;
        c->rng = 777u + (uint32_t)k;
        c->pet = CREATURE_PET_TAMED | CREATURE_PET_SITTING;
        c->collar = k ? 11 : PET_COLLAR_DEFAULT; /* blue for the cat */
        c->owner = 0;
    }
    done = true;
}
#endif

static int region_of(int c)
{
    return c < 0 ? -((-c - 1) / VILLAGE_REGION_CHUNKS) - 1 : c / VILLAGE_REGION_CHUNKS;
}

int pets_keep(Creatures *cs, const World *w, float px, float pz)
{
    int k;
    float dx, dz;

#ifdef BS2_TEST_PET
    test_pets(cs, w, px, pz);
#endif
    for (k = 0; k < CREATURE_MAX; k++) { /* far off: gone, room for ones nearer */
        Creature *c = &cs->c[k];

        dx = c->x - px;
        dz = c->z - pz;
        if (c->live && pet_kind(c->kind) && !(c->pet & CREATURE_PET_TAMED) &&
            dx * dx + dz * dz > PET_FAR * PET_FAR)
            c->live = false;
    }
    return pets_near(cs, w, px, pz);
}

int pets_near(Creatures *cs, const World *w, float px, float pz)
{
    int side = 2 * PET_RING + 1, cell, cx, cz, mx, mz, n, rx, rz;
    bool first = cs->pet_turn < (unsigned)(side * side);
    float dx, dz, d2;
    const VillagePlan *vp;

    cell = (int)(cs->pet_turn % (unsigned)(side * side));
    cs->pet_turn++;
    cx = block_to_chunk((int)floorf(px)) + cell % side - PET_RING;
    cz = block_to_chunk((int)floorf(pz)) + cell / side - PET_RING;
    if (world_chunk(w, cx, cz) == NULL || pets_wild(cs) >= PET_WILD_MAX)
        return 0;
    n = pet_wolf_group(w->seed, cx, cz, &mx, &mz);
    if (n > 0 && pet_wolf_biome(terrain_biome(w->seed, mx, mz))) {
        dx = (float)mx + 0.5f - px;
        dz = (float)mz + 0.5f - pz;
        d2 = dx * dx + dz * dz;
        if (d2 <= PET_MAKE_FAR * PET_MAKE_FAR && (first || d2 >= PET_NEAR * PET_NEAR) &&
            !wild_near(cs, CREATURE_WOLF, (float)mx + 0.5f, (float)mz + 0.5f, PET_GROUP_ROOM))
            return make(cs, w, CREATURE_WOLF, n, mx, mz, 3, 0);
    }
    /* A village's middle in this chunk: a cat or two about the well (a plan already made only). */
    rx = region_of(cx);
    rz = region_of(cz);
    if (!village_cached(w->seed, rx, rz) || (vp = village_get(w->seed, rx, rz)) == NULL || !vp->valid ||
        block_to_chunk(vp->cx) != cx || block_to_chunk(vp->cz) != cz)
        return 0;
    dx = (float)vp->cx + 0.5f - px;
    dz = (float)vp->cz + 0.5f - pz;
    d2 = dx * dx + dz * dz;
    if (d2 > PET_MAKE_FAR * PET_MAKE_FAR || (!first && d2 < PET_NEAR * PET_NEAR) ||
        wild_near(cs, CREATURE_CAT, (float)vp->cx + 0.5f, (float)vp->cz + 0.5f, PET_GROUP_ROOM))
        return 0;
    n = PET_CAT_MIN + (int)(noise_hash(w->seed ^ WOLF_SALT, vp->cx, vp->cz) % (PET_CAT_MAX - PET_CAT_MIN + 1));
    return make(cs, w, CREATURE_CAT, n, vp->cx, vp->cz, 4, 0x55u);
}
