#include <math.h>

#include "block.h"
#include "creature.h"
#include "dim.h"
#include "terrain_noise.h"
#include "wild.h"
#include "world_coords.h"

/* Animals made with the land (row 6-01, creature.h): which chunks get a
 * group, where each one stands, and remembering which chunks have made
 * theirs. */

#define SALT 0x5A1D7E3Bu /* the animals' own numbers from the seed */
#define PLACE_SALT 0x2C9B61F5u

int creature_group(uint32_t seed, int cx, int cz, int *kind, int *mx, int *mz)
{
    uint32_t h = noise_hash(seed ^ SALT, cx, cz);

    if (h % CREATURE_GROUP_ONE_IN != 0)
        return 0;
    h = noise_hash(h, cx, cz); /* fresh numbers for the rest */
    *kind = (int)(h % CREATURE_ANIMALS); /* never a monster (row 6-02) */
    h /= CREATURE_ANIMALS;
    *mx = cx * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    *mz = cz * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    return CREATURE_GROUP_MIN + (int)(h % (CREATURE_GROUP_MAX - CREATURE_GROUP_MIN + 1));
}

/* Chunk c's square along one axis, rounded down for negative chunks. */
static int square_of(int c)
{
    return c < 0 ? -((-c - 1) / CREATURE_REGION) - 1 : c / CREATURE_REGION;
}

/* The square holding chunk (cx, cz), NULL if none remembers it; and the
 * bit for the chunk in it. */
static CreatureRegion *region_of(const Creatures *cs, int cx, int cz, int *bit)
{
    int rx = square_of(cx), rz = square_of(cz), k;

    *bit = (cz - rz * CREATURE_REGION) * CREATURE_REGION + (cx - rx * CREATURE_REGION);
    for (k = 0; k < cs->regions; k++)
        if (cs->region[k].rx == rx && cs->region[k].rz == rz)
            return (CreatureRegion *)&cs->region[k];
    return NULL;
}

bool creatures_made(const Creatures *cs, int cx, int cz)
{
    int bit;
    const CreatureRegion *r = region_of(cs, cx, cz, &bit);

    if (r == NULL) /* none remembers it: not made, unless there is no room to remember */
        return cs->regions >= CREATURE_REGIONS_MAX;
    return (r->made[bit / 8] >> (bit % 8)) & 1;
}

static void remember(Creatures *cs, int cx, int cz)
{
    int bit;
    CreatureRegion *r = region_of(cs, cx, cz, &bit);

    if (r == NULL) {
        if (cs->regions >= CREATURE_REGIONS_MAX)
            return;
        r = &cs->region[cs->regions++];
        r->rx = square_of(cx);
        r->rz = square_of(cz);
    }
    r->made[bit / 8] |= (uint8_t)(1u << (bit % 8));
}

/* The height of the top of column (x, z): the highest block that is solid
 * or water, -1 if none. */
static int top_of(const World *w, int x, int z)
{
    int y;

    for (y = WORLD_HEIGHT - 1; y >= 0; y--) {
        int b = world_get(w, x, y, z);

        if (block_solid(b) || block_is_water(b))
            return y;
    }
    return -1;
}

static bool loaded_at(const World *w, float x, float z)
{
    return world_chunk(w, block_to_chunk((int)floorf(x)), block_to_chunk((int)floorf(z))) != NULL;
}

/* A place for a new animal at (x, z): an empty one, else the one farthest
 * from there whose chunk is not loaded, else NULL. */
Creature *creatures_room(Creatures *cs, const World *w, float x, float z)
{
    Creature *far = NULL;
    float most = -1.0f;
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        float d;

        if (!c->live)
            return c;
        if (loaded_at(w, c->x, c->z) || (c->pet & CREATURE_PET_TAMED)) /* pets-: a pet is never given up */
            continue;
        d = (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z);
        if (d > most) {
            most = d;
            far = c;
        }
    }
    return far;
}

int creatures_make_chunk(Creatures *cs, const World *w, int cx, int cz)
{
    int kind, mx, mz, n, k, j, made = 0, at[CREATURE_GROUP_MAX][2];

    if (world_chunk(w, cx, cz) == NULL || creatures_made(cs, cx, cz))
        return 0;
    remember(cs, cx, cz);
    if (!dim_spawns(w->dim, DIM_SPAWN_WILD))
        return 0; /* DIM-14: none here */
    n = wild_chunk_group(w, cx, cz, &kind, &mx, &mz); /* WORLD-5: rabbits on snow and sand, horses */
    for (k = 0; k < n; k++) {
        uint32_t h = noise_hash(w->seed ^ PLACE_SALT ^ ((uint32_t)k * 0x9E3779B9u), cx, cz);
        int x = mx + (int)(h % 7) - CREATURE_GROUP_SPREAD, z = mz + (int)((h / 7) % 7) - CREATURE_GROUP_SPREAD;
        int y = top_of(w, x, z);
        bool taken = false;
        Creature *c;

        for (j = 0; j < made; j++)
            taken |= at[j][0] == x && at[j][1] == z;
        if (taken || y < 0 || y + 1 >= WORLD_HEIGHT || !wild_ground_ok(kind, world_get(w, x, y, z)))
            continue;
        c = creatures_room(cs, w, (float)x + 0.5f, (float)z + 0.5f);
        if (c == NULL)
            break;
        c->live = true;
        c->kind = kind;
        c->x = (float)x + 0.5f;
        c->y = (float)y + 1.0f;
        c->z = (float)z + 0.5f;
        c->yaw = (float)((h >> 16) % 360u) * 0.017453293f;
        c->vx = c->vy = c->vz = 0.0f;
        c->t = -1.0f; /* not worked out yet */
        c->lit_age = CREATURE_LIGHT_REFRESH;
        c->rng = h;
        c->think = 0.0f; /* chooses on its first step */
        c->aim = c->yaw;
        c->walking = false;
        c->harm = 0; /* row 6-01d */
        c->half = 0;
        c->hurt = 0.0f;
        c->burn = 0.0f; /* PLAY-3: a place given up may have burned */
        c->farm = (CreatureFarm){ 0 }; /* PLAY-6: grown, white, woolly */
        c->saddled = c->ridden = false; /* WORLD-5 */
        at[made][0] = x;
        at[made][1] = z;
        made++;
    }
    return made; /* sq-fix: squid come near the player instead (creature_squids_keep()) */
}

int creatures_watch(Creatures *cs, const World *w)
{
    int i, j, made = 0;

    for (j = 0; j < WORLD_SLOTS; j++)
        for (i = 0; i < WORLD_SLOTS; i++) {
            const WorldSlot *s = &w->slots[j][i];

            if (!s->loaded) {
                cs->seen[j][i].loaded = false;
                continue;
            }
            if (cs->seen[j][i].loaded && cs->seen[j][i].cx == s->cx && cs->seen[j][i].cz == s->cz)
                continue;
            cs->seen[j][i].loaded = true;
            cs->seen[j][i].cx = s->cx;
            cs->seen[j][i].cz = s->cz;
            made += creatures_make_chunk(cs, w, s->cx, s->cz);
        }
    return made;
}
