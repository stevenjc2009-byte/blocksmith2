#include <math.h>
#include <string.h>

#include "block.h"
#include "boss.h"
#include "dim.h"
#include "light.h"
#include "mech.h"
#include "monster.h"
#include "pet.h"
#include "mech_rules.h"
#include "player.h"
#include "world_coords.h"

/* Monsters come in the dark and fade in the sun (row 6-02b, monster.h). */

#define TURN 6.2831853f

int monsters_cap_for(bool new3ds)
{
    return new3ds ? MONSTER_MAX : MONSTER_MAX_OLD;
}

void monsters_init(Monsters *m, uint32_t seed)
{
    m->clock = 0.0f;
    m->cap = MONSTER_MAX;
    m->rng = seed * 2654435761u + 0x6D2B79F5u;
    if (m->rng == 0)
        m->rng = 1u;
}

/* The next random number (xorshift). */
static uint32_t next(Monsters *m)
{
    uint32_t x = m->rng;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    m->rng = x;
    return x;
}

/* A random number 0 .. 1. */
static float unit(Monsters *m)
{
    return (float)(next(m) >> 8) * (1.0f / 16777216.0f);
}

bool monster_is(int kind)
{
    return kind >= CREATURE_ANIMALS && kind < CREATURE_KINDS && !creature_animal(kind); /* sq-: not the squid */
}

int monsters_live(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += cs->c[k].live && monster_is(cs->c[k].kind);
    return n;
}

static bool is_leaves(int b)
{
    return b >= BLOCK_OAK_LEAVES && b <= BLOCK_ACACIA_LEAVES;
}

bool monster_open_sky(const World *w, int x, int y, int z)
{
    for (y++; y < WORLD_HEIGHT; y++) {
        int b = world_get(w, x, y, z);

        if (block_opaque(b) && !is_leaves(b))
            return false;
    }
    return true;
}

bool monster_dark(const World *w, int x, int y, int z, float sky_light)
{
    if (sky_light >= MONSTER_DARK_SKY && monster_open_sky(w, x, y, z))
        return false;
    return light_world_level(w, x, y, z) < MONSTER_TORCH_SAFE;
}

static bool loaded(const World *w, float x, float z)
{
    return world_chunk(w, block_to_chunk((int)floorf(x)), block_to_chunk((int)floorf(z))) != NULL;
}

/* Is cell (x, y, z) free for a monster's body: nothing that stops the
 * player, no water? */
static bool free_cell(const World *w, int x, int y, int z)
{
    return !player_solid(w, x, y, z) && !block_is_water(world_get(w, x, y, z));
}

/* The first cell at or below y (MONSTER_TRY_HEIGHT at most) a monster can
 * stand in at column (x, z); -1 if none. */
static int stand_cell(const World *w, int x, int y, int z)
{
    int lo = y - MONSTER_TRY_HEIGHT;

    if (lo < 1)
        lo = 1;
    if (y > WORLD_HEIGHT - 2)
        y = WORLD_HEIGHT - 2;
    for (; y >= lo; y--) {
        int under = world_get(w, x, y - 1, z);

        if (player_solid(w, x, y - 1, z) && !is_leaves(under) && free_cell(w, x, y, z) &&
            free_cell(w, x, y + 1, z))
            return y;
    }
    return -1;
}

/* One try to make a monster round the player. */
static int try_make(Monsters *m, Creatures *cs, const World *w, float px, float py, float pz, float sky_light)
{
    float a = unit(m) * TURN, d = (float)MONSTER_NEAR + unit(m) * (float)(MONSTER_FAR - MONSTER_NEAR);
    int x = (int)floorf(px + cosf(a) * d), z = (int)floorf(pz + sinf(a) * d);
    int y = (int)floorf(py) - MONSTER_TRY_HEIGHT + (int)(next(m) % (2 * MONSTER_TRY_HEIGHT + 1));
    int kind = (int)(next(m) % 3) < dim_info(w->dim)->ghoul_in_three ? CREATURE_GHOUL : CREATURE_CRAWLER; /* DIM-14 */
    float yaw = unit(m) * TURN - TURN * 0.5f;
    uint32_t rng = next(m) | 1u;
    Creature *c = NULL;
    int k;

    if (!world_chunk(w, block_to_chunk(x), block_to_chunk(z)))
        return 0;
    y = stand_cell(w, x, y, z);
    if (y < 0 || !monster_dark(w, x, y, z, sky_light) || mech_near_bed(w, x, y, z)) /* MECH-8 */
        return 0;
    for (k = 0; k < CREATURE_MAX && c == NULL; k++)
        if (!cs->c[k].live)
            c = &cs->c[k];
    if (c == NULL)
        return 0;
    memset(c, 0, sizeof *c);
    c->kind = kind;
    c->x = (float)x + 0.5f;
    c->y = (float)y;
    c->z = (float)z + 0.5f;
    c->yaw = yaw;
    c->aim = yaw;
    c->t = -1.0f;
    c->rng = rng;
    if (creature_hits(c, w, c->x, c->y, c->z))
        return 0; /* a block beside the cell is in its way */
    c->live = true;
    return 1;
}

/* Stops chasing: stands, and chooses what to do next on its next step. */
static void give_up(Creature *c)
{
    if (c->speed > 0.0f) {
        c->speed = 0.0f;
        c->walking = false;
        c->think = 0.0f;
    }
}

int monsters_hunt(Creatures *cs, const GameRules *r, bool alive, float px, float py, float pz, float dt)
{
    int k, dealt = 0;
    float chase = MONSTER_CHASE * mech_chase_scale(mech_live()); /* MECH-7: noise */

    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        float dx = px - c->x, dy = py - c->y, dz = pz - c->z, touch, ax, az;

        if (!c->live || !monster_is(c->kind))
            continue;
        c->strike = c->strike > dt ? c->strike - dt : 0.0f;
        if (!alive || r->mode != GAMEMODE_SURVIVAL || !mech_monsters_on() || dx * dx + dz * dz > chase * chase ||
            fabsf(dy) > MONSTER_CHASE_UP) {
            give_up(c);
            continue;
        }
        c->speed = c->kind == CREATURE_BRUTE   ? BOSS_SPEED /* PLAY-10 */
                   : c->kind == CREATURE_GHOUL ? MONSTER_GHOUL_SPEED
                                               : MONSTER_CRAWLER_SPEED;
        if (pet_cat_scares(cs, c->x, c->z, &ax, &az)) { /* MECH-29: a cat's near: off, no hit */
            c->aim = atan2f(az, ax);
            c->walking = true;
            c->think = 1.0f;
            continue;
        }
        c->aim = atan2f(dz, dx);
        c->think = 1.0f; /* keeps it from choosing to wander */
        touch = creature_half(c->kind) + PLAYER_HALF + MONSTER_REACH;
        c->walking = !(fabsf(dx) < touch && fabsf(dz) < touch);
        if (c->walking || c->y >= py + PLAYER_HEIGHT || py >= c->y + creature_height(c->kind) ||
            c->strike > 0.0f)
            continue;
        dealt += mech_scale_hit(c->kind == CREATURE_BRUTE   ? BOSS_HIT /* PLAY-10 */
                                : c->kind == CREATURE_GHOUL ? MONSTER_GHOUL_HIT
                                                            : MONSTER_CRAWLER_HIT); /* MECH-1 */
        cs->owner_foe = (int16_t)(k + 1); /* pets-: the owner's wolves go for it */
        c->strike = MONSTER_HIT_EVERY;
    }
    return dealt;
}

int monsters_step(Monsters *m, Creatures *cs, const World *w, const GameRules *r, float px, float py,
                  float pz, float sky_light, float dt)
{
    int k;

    m->clock += dt;
    if (m->clock < MONSTER_TRY_EVERY)
        return 0;
    m->clock = m->clock < 2.0f * MONSTER_TRY_EVERY ? m->clock - MONSTER_TRY_EVERY : 0.0f;
    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        float dx = c->x - px, dz = c->z - pz;

        if (!c->live || !monster_is(c->kind))
            continue;
        if (r->mode != GAMEMODE_SURVIVAL || !mech_monsters_on() || !loaded(w, c->x, c->z) ||
            dx * dx + dz * dz > MONSTER_GONE * MONSTER_GONE)
            c->live = false;
        else if (sky_light >= MONSTER_DARK_SKY &&
                 monster_open_sky(w, (int)floorf(c->x), (int)floorf(c->y), (int)floorf(c->z)) &&
                 next(m) % MONSTER_FADE_ONE_IN == 0)
            c->live = false; /* faded in the sun */
    }
    if (r->mode != GAMEMODE_SURVIVAL || monsters_live(cs) >= mech_monster_cap(m->cap) ||
        !dim_spawns(w->dim, DIM_SPAWN_MONSTERS)) /* DIM-14 */
        return 0;
    return try_make(m, cs, w, px, py, pz, sky_light);
}
