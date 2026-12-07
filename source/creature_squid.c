#include <math.h>
#include <string.h>

#include "block.h"
#include "creature_squid.h"
#include "dim.h"
#include "terrain.h"
#include "terrain_noise.h"
#include "world_coords.h"

/* sq- group: the squid (creature_squid.h): made with the water, swimming
 * in it, drying out of it. */

#define SALT 0x7C3A9E51u /* the squid's own numbers from the seed */
#define PLACE_SALT 0x4B1D2F87u
#define PI_F 3.14159265f
#define TWO_PI 6.2831853f
#define TOP_ROOM 0.2f /* blocks of water it keeps over its head when it can */

int creature_squid_group(uint32_t seed, int cx, int cz, int *mx, int *mz)
{
    uint32_t h = noise_hash(seed ^ SALT, cx, cz);

    if (h % CREATURE_SQUID_ONE_IN != 0)
        return 0;
    h = noise_hash(h, cx, cz); /* fresh numbers for the rest */
    *mx = cx * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    *mz = cz * CHUNK_SIZE + 4 + (int)(h % 8);
    h /= 8;
    return CREATURE_GROUP_MIN + (int)(h % (CREATURE_GROUP_MAX - CREATURE_GROUP_MIN + 1));
}

bool creature_squid_spot(const World *w, int x, int z, float *feet)
{
    int y, top, depth = 0;

    for (top = WORLD_HEIGHT - 1; top >= 0 && world_get(w, x, top, z) == BLOCK_AIR; top--)
        ;
    while (top >= 0 && world_get(w, x, top, z) == BLOCK_ICE) /* sq-: ice over the water is no lid */
        top--;
    if (top < 0 || top > TERRAIN_SEA)
        return false;
    for (y = top; y >= 0 && block_is_water(world_get(w, x, y, z)); y--)
        depth++;
    if (depth < CREATURE_SQUID_DEPTH)
        return false;
    *feet = (float)(top - 1);
    return true;
}

int creature_squids(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += cs->c[k].live && cs->c[k].kind == CREATURE_SQUID;
    return n;
}

static bool loaded_at(const World *w, float x, float z)
{
    return world_chunk(w, block_to_chunk((int)floorf(x)), block_to_chunk((int)floorf(z))) != NULL;
}

/* A place for a new squid at (x, z): any place while there are fewer than
 * CREATURE_SQUID_MAX; else the squid farthest from there whose chunk is
 * not loaded; else NULL. */
static Creature *squid_room(Creatures *cs, const World *w, float x, float z)
{
    Creature *far = NULL;
    float most = -1.0f;
    int k;

    if (creature_squids(cs) < CREATURE_SQUID_MAX)
        return creatures_room(cs, w, x, z);
    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        float d = (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z);

        if (c->live && c->kind == CREATURE_SQUID && !loaded_at(w, c->x, c->z) && d > most) {
            most = d;
            far = c;
        }
    }
    return far;
}

int creature_squid_make(Creatures *cs, const World *w, int cx, int cz)
{
    int mx, mz, n = creature_squid_group(w->seed, cx, cz, &mx, &mz), k, j, made = 0;
    int at[CREATURE_GROUP_MAX][2];

    for (k = 0; k < n; k++) {
        uint32_t h = noise_hash(w->seed ^ PLACE_SALT ^ ((uint32_t)k * 0x9E3779B9u), cx, cz);
        int x = mx + (int)(h % 7) - CREATURE_GROUP_SPREAD, z = mz + (int)((h / 7) % 7) - CREATURE_GROUP_SPREAD;
        float feet;
        bool taken = false;
        Creature *c;

        for (j = 0; j < made; j++)
            taken |= at[j][0] == x && at[j][1] == z;
        if (taken || !creature_squid_spot(w, x, z, &feet))
            continue;
        c = squid_room(cs, w, (float)x + 0.5f, (float)z + 0.5f);
        if (c == NULL)
            break;
        memset(c, 0, sizeof *c);
        c->live = true;
        c->kind = CREATURE_SQUID;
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

/* sq-fix: a live squid within r blocks across of (x, z)? */
static bool squid_near(const Creatures *cs, float x, float z, float r)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];

        if (c->live && c->kind == CREATURE_SQUID && (c->x - x) * (c->x - x) + (c->z - z) * (c->z - z) <= r * r)
            return true;
    }
    return false;
}

#ifdef BS2_TEST_SQUID
/* Emulator checks only (make EXTRA_DEFS=-DBS2_TEST_SQUID): once, a squid
 * 2 to 8 blocks north of the player, hanging still, so a script can hit it. */
static void test_squid(Creatures *cs, const World *w, float px, float pz)
{
    static bool done;
    float feet;
    int back;
    Creature *c;

    if (done)
        return;
    for (back = 2; back <= 8; back++) /* the nearest deep water ahead */
        if (creature_squid_spot(w, (int)floorf(px), (int)floorf(pz) - back, &feet))
            break;
    if (back > 8)
        return;
    c = creatures_room(cs, w, px, pz - (float)back);
    if (c == NULL)
        return;
    done = true;
    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = CREATURE_SQUID;
    c->x = floorf(px) + 0.5f;
    c->y = feet;
    c->z = floorf(pz) + 0.5f - (float)back;
    c->t = -1.0f;
    c->lit_age = CREATURE_LIGHT_REFRESH;
    c->rng = 12345u;
    c->afloat = true;
    c->think = 1.0e9f; /* never chooses a way: it hangs still */
}
#endif

int creature_squids_keep(Creatures *cs, const World *w, float px, float pz)
{
    int k;
    float dx, dz;

#ifdef BS2_TEST_SQUID
    test_squid(cs, w, px, pz);
#endif

    for (k = 0; k < CREATURE_MAX; k++) { /* far off: gone, room for ones nearer */
        Creature *c = &cs->c[k];

        dx = c->x - px;
        dz = c->z - pz;
        if (c->live && c->kind == CREATURE_SQUID && dx * dx + dz * dz > CREATURE_SQUID_FAR * CREATURE_SQUID_FAR)
            c->live = false;
    }
    return creature_squids_near(cs, w, px, pz);
}

int creature_squids_near(Creatures *cs, const World *w, float px, float pz)
{
    int side = 2 * CREATURE_SQUID_RING + 1, cell, cx, cz, mx, mz;
    bool first = cs->squid_turn < (unsigned)(side * side);
    float dx, dz, d2;

    cell = (int)(cs->squid_turn % (unsigned)(side * side));
    cs->squid_turn++;
    cx = block_to_chunk((int)floorf(px)) + cell % side - CREATURE_SQUID_RING;
    cz = block_to_chunk((int)floorf(pz)) + cell / side - CREATURE_SQUID_RING;
    if (!dim_spawns(w->dim, DIM_SPAWN_WATER) || /* DIM-14 */
        world_chunk(w, cx, cz) == NULL || creature_squid_group(w->seed, cx, cz, &mx, &mz) == 0)
        return 0;
    dx = (float)mx + 0.5f - px;
    dz = (float)mz + 0.5f - pz;
    d2 = dx * dx + dz * dz;
    if (d2 > CREATURE_SQUID_MAKE_FAR * CREATURE_SQUID_MAKE_FAR ||
        (!first && d2 < CREATURE_SQUID_NEAR * CREATURE_SQUID_NEAR) ||
        squid_near(cs, (float)mx + 0.5f, (float)mz + 0.5f, CREATURE_SQUID_GROUP_ROOM))
        return 0;
    return creature_squid_make(cs, w, cx, cz);
}

/* The next of c's own random numbers, 0 to 65535 (as creature_walk.c's). */
static unsigned next(Creature *c)
{
    c->rng = c->rng * 1664525u + 1013904223u;
    return (c->rng >> 16) & 0xFFFFu;
}

static float frac(Creature *c)
{
    return (float)next(c) / 65536.0f;
}

/* a - b, -pi to pi. */
static float apart(float a, float b)
{
    float d = fmodf(a - b, TWO_PI);

    if (d > PI_F)
        d -= TWO_PI;
    else if (d < -PI_F)
        d += TWO_PI;
    return d;
}

static bool water_at(const World *w, float x, float y, float z)
{
    return block_is_water(world_get(w, (int)floorf(x), (int)floorf(y), (int)floorf(z)));
}

/* Swims (3 in 4) a new way, up or down a little, or drifts still. */
static void choose(Creature *c)
{
    c->think = CREATURE_THINK_MIN + frac(c) * (CREATURE_THINK_MAX - CREATURE_THINK_MIN);
    c->walking = next(c) % 4 != 0;
    c->rise = 0.0f;
    if (c->walking) {
        c->aim = frac(c) * TWO_PI - PI_F;
        c->rise = (frac(c) - 0.5f) * CREATURE_SQUID_SPEED;
    }
}

/* Out of water: no swimming, slowing to a stop, and drying. */
static void dry_out(Creature *c, const World *w, float dt)
{
    float grip = (creature_hits(c, w, c->x, c->y - 0.01f, c->z) ? CREATURE_GRIP : CREATURE_AIR_GRIP) * dt;

    grip = grip > 1.0f ? 1.0f : grip;
    c->vx -= c->vx * grip;
    c->vz -= c->vz * grip;
    c->dry += dt;
    while (c->live && c->dry >= CREATURE_SQUID_AIR + CREATURE_SQUID_DRY_EVERY) {
        c->dry -= CREATURE_SQUID_DRY_EVERY;
        c->harm += CREATURE_SQUID_DRY_DAMAGE;
        c->hurt = CREATURE_HURT_TIME; /* flashes red, as a hit */
        if (c->harm >= creature_health(c->kind))
            c->live = false;
    }
}

void creature_squid_think(Creature *c, const World *w, float dt)
{
    float high = creature_height(c->kind), reach = creature_half(c->kind) + CREATURE_LOOK_AHEAD;
    float want_x = 0.0f, want_y = 0.0f, want_z = 0.0f, grip;

    c->afloat = water_at(w, c->x, c->y + high * 0.5f, c->z);
    if (!c->afloat) {
        dry_out(c, w, dt);
        return;
    }
    c->dry = 0.0f; /* its air back at once */
    c->think -= dt;
    if (c->think <= 0.0f)
        choose(c);
    if (c->walking) {
        float d = apart(c->aim, c->yaw), step = CREATURE_TURN_SPEED * dt, fx, fz, ax, az;

        c->yaw = apart(c->yaw + (d > step ? step : d < -step ? -step : d), 0.0f);
        fx = cosf(c->yaw);
        fz = sinf(c->yaw);
        ax = c->x + fx * reach;
        az = c->z + fz * reach;
        if (!loaded_at(w, ax, az) || !water_at(w, ax, c->y + 0.05f, az) ||
            !water_at(w, ax, c->y + high - 0.05f, az)) {
            c->aim = apart(c->yaw + PI_F * 0.5f + frac(c) * PI_F, 0.0f); /* not water ahead: away */
        } else if (fabsf(apart(c->aim, c->yaw)) < CREATURE_WALK_TURNED) {
            want_x = fx * CREATURE_SQUID_SPEED;
            want_z = fz * CREATURE_SQUID_SPEED;
        }
        if ((c->rise > 0.0f && !water_at(w, c->x, c->y + high + TOP_ROOM, c->z)) ||
            (c->rise < 0.0f && !water_at(w, c->x, c->y - 0.05f, c->z)))
            c->rise = -c->rise; /* the water's top or bottom: back the other way */
        want_y = c->rise;
    }
    grip = CREATURE_GRIP * dt;
    grip = grip > 1.0f ? 1.0f : grip;
    c->vx += (want_x - c->vx) * grip;
    c->vy += (want_y - c->vy) * grip;
    c->vz += (want_z - c->vz) * grip;
}
