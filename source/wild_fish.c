#include <math.h>
#include <string.h>

#include "creature_squid.h"
#include "dim.h"
#include "terrain_noise.h"
#include "wild.h"
#include "world_coords.h"

/* WORLD-5: fish, made in deep water near the player as the squid are
 * (creature_squid.c), in chunks with no squid group; they swim, float and
 * dry out as a squid does (creature_squid_think()). */

#define SALT 0x61C88647u /* the fish's own numbers from the seed */
#define PLACE_SALT 0x1B873593u

int wild_fish_group(uint32_t seed, int cx, int cz, int *mx, int *mz)
{
    uint32_t h = noise_hash(seed ^ SALT, cx, cz);
    int sx, sz;

    if (h % WILD_FISH_ONE_IN != 0 || creature_squid_group(seed, cx, cz, &sx, &sz) != 0)
        return 0; /* a squid chunk has squid alone */
    h = noise_hash(h, cx, cz); /* fresh numbers for the rest */
    *mx = cx * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    *mz = cz * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    return CREATURE_GROUP_MIN + (int)(h % (CREATURE_GROUP_MAX - CREATURE_GROUP_MIN + 1));
}

int wild_fishes(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += cs->c[k].live && cs->c[k].kind == CREATURE_FISH;
    return n;
}

int wild_fish_make(Creatures *cs, const World *w, int cx, int cz)
{
    int mx, mz, n = wild_fish_group(w->seed, cx, cz, &mx, &mz), k, j, made = 0;
    int at[CREATURE_GROUP_MAX][2];

    for (k = 0; k < n && wild_fishes(cs) < WILD_FISH_MAX; k++) {
        uint32_t h = noise_hash(w->seed ^ PLACE_SALT ^ ((uint32_t)k * 0x9E3779B9u), cx, cz);
        int x = mx + (int)(h % 7) - CREATURE_GROUP_SPREAD, z = mz + (int)((h / 7) % 7) - CREATURE_GROUP_SPREAD;
        float feet;
        bool taken = false;
        Creature *c;

        for (j = 0; j < made; j++)
            taken |= at[j][0] == x && at[j][1] == z;
        if (taken || !creature_squid_spot(w, x, z, &feet))
            continue;
        c = creatures_room(cs, w, (float)x + 0.5f, (float)z + 0.5f);
        if (c == NULL)
            break;
        memset(c, 0, sizeof *c);
        c->live = true;
        c->kind = CREATURE_FISH;
        c->x = (float)x + 0.5f;
        c->y = feet;
        c->z = (float)z + 0.5f;
        c->yaw = (float)((h >> 16) % 360u) * 0.017453293f;
        c->aim = c->yaw;
        c->t = -1.0f; /* not worked out yet */
        c->lit_age = CREATURE_LIGHT_REFRESH;
        c->rng = h;
        c->afloat = true;
        at[made][0] = x;
        at[made][1] = z;
        made++;
    }
    return made;
}

/* A live fish within r blocks across of (x, z)? */
static bool fish_near(const Creatures *cs, float x, float z, float r)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];

        if (c->live && c->kind == CREATURE_FISH && (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z) <= r * r)
            return true;
    }
    return false;
}

int wild_fish_keep(Creatures *cs, const World *w, float px, float pz)
{
    int side = 2 * CREATURE_SQUID_RING + 1, cell, cx, cz, mx, mz, k;
    bool first = cs->fish_turn < (unsigned)(side * side);
    float dx, dz, d2;

    for (k = 0; k < CREATURE_MAX; k++) { /* far off: gone, room for ones nearer */
        Creature *c = &cs->c[k];

        dx = c->x - px;
        dz = c->z - pz;
        if (c->live && c->kind == CREATURE_FISH && dx * dx + dz * dz > CREATURE_SQUID_FAR * CREATURE_SQUID_FAR)
            c->live = false;
    }
    cell = (int)(cs->fish_turn % (unsigned)(side * side));
    cs->fish_turn++;
    cx = block_to_chunk((int)floorf(px)) + cell % side - CREATURE_SQUID_RING;
    cz = block_to_chunk((int)floorf(pz)) + cell / side - CREATURE_SQUID_RING;
    if (!dim_spawns(w->dim, DIM_SPAWN_WATER) || /* DIM-14 */
        world_chunk(w, cx, cz) == NULL || wild_fish_group(w->seed, cx, cz, &mx, &mz) == 0)
        return 0;
    dx = (float)mx + 0.5f - px;
    dz = (float)mz + 0.5f - pz;
    d2 = dx * dx + dz * dz;
    if (d2 > CREATURE_SQUID_MAKE_FAR * CREATURE_SQUID_MAKE_FAR ||
        (!first && d2 < CREATURE_SQUID_NEAR * CREATURE_SQUID_NEAR) ||
        fish_near(cs, (float)mx + 0.5f, (float)mz + 0.5f, CREATURE_SQUID_GROUP_ROOM))
        return 0;
    return wild_fish_make(cs, w, cx, cz);
}
