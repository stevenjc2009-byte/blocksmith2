#include <math.h>

#include "block.h"
#include "creature.h"
#include "item.h"
#include "monster.h"
#include "pet.h"
#include "world_coords.h"

/* The wolf and the cat (pet.h): taming, sitting, following, biting. Making
 * them is pet_spawn.c. */

_Static_assert(PET_COLLAR_DEFAULT == BLOCK_WOOL_RED - BLOCK_WOOL_WHITE, "pets-: the default collar is red");

bool pet_kind(int kind)
{
    return kind == CREATURE_WOLF || kind == CREATURE_CAT;
}

bool pet_tamed(const Creature *c)
{
    return c->live && pet_kind(c->kind) && (c->pet & CREATURE_PET_TAMED) != 0;
}

bool pet_sitting(const Creature *c)
{
    return pet_tamed(c) && (c->pet & CREATURE_PET_SITTING) != 0;
}

int pet_tame_item(int kind)
{
    return kind == CREATURE_WOLF ? ITEM_BONE : kind == CREATURE_CAT ? ITEM_RAW_FISH : BLOCK_AIR;
}

bool pet_roll(Creature *c)
{
    c->rng = c->rng * 1664525u + 1013904223u; /* as creature_walk.c's next() */
    return ((c->rng >> 16) & 0xFFFFu) % PET_TAME_ONE_IN == 0;
}

static void stop(Creature *c)
{
    c->walking = false;
    c->speed = 0.0f;
    c->vx = c->vz = 0.0f;
    c->think = 1.0f; /* keeps it from choosing to wander */
}

int pet_use(Creature *c, int held, int owner)
{
    if (!c->live || !pet_kind(c->kind) || owner < 0 || owner >= PET_OWNERS)
        return PET_USE_NONE;
    if (!pet_tamed(c)) {
        if (held != pet_tame_item(c->kind))
            return PET_USE_NONE;
        if (!pet_roll(c))
            return PET_USE_FAILED;
        c->pet = CREATURE_PET_TAMED;
        c->owner = (uint8_t)owner;
        c->collar = PET_COLLAR_DEFAULT;
        stop(c);
        return PET_USE_TAMED;
    }
    if (held != BLOCK_AIR || c->owner != owner)
        return PET_USE_NONE;
    c->pet ^= CREATURE_PET_SITTING;
    stop(c);
    return (c->pet & CREATURE_PET_SITTING) ? PET_USE_SAT : PET_USE_STOOD;
}

static int cell(float v)
{
    return (int)floorf(v);
}

/* Put c on a free standing spot within two blocks of the owner at (px, py, pz). */
static bool beside(Creature *c, const World *w, float px, float py, float pz)
{
    int k, start = (int)((c->rng >> 16) % 25u);

    for (k = 0; k < 25; k++) {
        int j = (start + k) % 25, ox = j % 5 - 2, oz = j / 5 - 2, dy;
        float x = (float)cell(px) + (float)ox + 0.5f, z = (float)cell(pz) + (float)oz + 0.5f;

        if (ox == 0 && oz == 0)
            continue;
        if (world_chunk(w, block_to_chunk(cell(x)), block_to_chunk(cell(z))) == NULL)
            continue;
        for (dy = 1; dy >= -2; dy--) {
            float y = (float)cell(py) + (float)dy;

            if (!creature_hits(c, w, x, y, z) && creature_hits(c, w, x, y - 0.1f, z)) {
                c->x = x;
                c->y = y;
                c->z = z;
                c->vx = c->vy = c->vz = 0.0f;
                c->t = -1.0f;
                c->lit_age = CREATURE_LIGHT_REFRESH;
                return true;
            }
        }
    }
    return false;
}

/* Walk c toward (tx, tz) at speed. */
static void go(Creature *c, float tx, float tz, float speed)
{
    c->aim = atan2f(tz - c->z, tx - c->x);
    c->speed = speed;
    c->walking = true;
    c->think = 1.0f;
}

/* A wolf at the monster it is after: bite it when near enough. */
static void bite(Creatures *cs, Creature *c, float dt)
{
    Creature *m = &cs->c[c->foe - 1];
    float dx = m->x - c->x, dz = m->z - c->z;
    float touch = creature_half(c->kind) + creature_half(m->kind) + PET_BITE_REACH;

    c->strike = c->strike > dt ? c->strike - dt : 0.0f;
    go(c, m->x, m->z, PET_ATTACK_SPEED);
    if (fabsf(dx) < touch && fabsf(dz) < touch && fabsf(m->y - c->y) < 1.5f && c->strike <= 0.0f) {
        c->strike = PET_STRIKE_EVERY;
        if (creature_hit(cs, (int)(m - cs->c), PET_WOLF_DAMAGE, dx, dz) == CREATURE_HIT_KILLED)
            c->foe = 0;
    }
}

void pets_step(Creatures *cs, const World *w, int owner, float px, float py, float pz, bool on_ground,
               float dt)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        float dx, dz, d;

        if (!pet_tamed(c) || c->owner != owner)
            continue;
        if (cs->owner_foe > 0 && c->kind == CREATURE_WOLF && cs->c[cs->owner_foe - 1].live &&
            monster_is(cs->c[cs->owner_foe - 1].kind))
            c->foe = cs->owner_foe;
        if (c->foe > 0 && !(cs->c[c->foe - 1].live && monster_is(cs->c[c->foe - 1].kind)))
            c->foe = 0;
        if (pet_sitting(c)) {
            c->foe = 0;
            stop(c);
            continue;
        }
        dx = px - c->x;
        dz = pz - c->z;
        d = sqrtf(dx * dx + dz * dz);
        if (d > PET_TELEPORT_DIST && on_ground) {
            if (beside(c, w, px, py, pz))
                c->foe = 0;
        } else if (c->foe > 0) {
            bite(cs, c, dt);
        } else if (d > PET_FOLLOW_FAR) {
            go(c, px, pz, PET_WALK_SPEED);
        } else {
            c->speed = 0.0f; /* near enough: back to its own wandering */
        }
    }
    cs->owner_foe = 0;
}

bool pet_cat_scares(const Creatures *cs, float x, float z, float *ax, float *az)
{
    float best = PET_CAT_SCARE * PET_CAT_SCARE;
    bool found = false;
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        const Creature *c = &cs->c[k];
        float dx = x - c->x, dz = z - c->z;

        if (c->kind != CREATURE_CAT || !pet_tamed(c) || dx * dx + dz * dz > best)
            continue;
        best = dx * dx + dz * dz;
        *ax = dx;
        *az = dz;
        found = true;
    }
    return found;
}

int pets_wild(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += cs->c[k].live && pet_kind(cs->c[k].kind) && !(cs->c[k].pet & CREATURE_PET_TAMED);
    return n;
}
