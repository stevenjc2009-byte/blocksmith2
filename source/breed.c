#include "breed.h"

#include <math.h>
#include <string.h>

#include "block.h"
#include "boss.h" /* PLAY-10 */
#include "dye.h"
#include "item.h"

/* PLAY-6: breeding, babies, and a sheep's wool (breed.h). */

/* The next of c's own random numbers (xorshift, as creature_walk.c's). */
static uint32_t next(Creature *c)
{
    uint32_t x = c->rng ? c->rng : 0x9E3779B9u;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    c->rng = x;
    return x;
}

bool breed_farm(int kind)
{
    return kind >= CREATURE_PIG && kind <= CREATURE_CHICKEN;
}

bool breed_eats(int kind, int id)
{
    switch (kind) {
    case CREATURE_COW:
    case CREATURE_SHEEP: return id == ITEM_WHEAT;
    case CREATURE_PIG: return id == ITEM_CARROT || id == ITEM_POTATO;
    case CREATURE_CHICKEN: return id == ITEM_SEEDS || id == ITEM_MELON_SEEDS;
    default: return false;
    }
}

bool breed_baby(const Creature *c)
{
    return c->farm.grow > 0.0f;
}

int breed_feed(Creature *c, int id)
{
    if (!c->live || !breed_eats(c->kind, id))
        return BREED_FED_NONE;
    if (breed_baby(c)) {
        c->farm.grow -= BREED_GROW_TIME * BREED_GROW_FED;
        c->farm.grow = c->farm.grow < 0.0f ? 0.0f : c->farm.grow;
        return BREED_FED_GROW;
    }
    if (c->farm.rest > 0.0f || c->farm.love > 0.0f)
        return BREED_FED_NONE;
    c->farm.love = BREED_LOVE_TIME;
    return BREED_FED_LOVE;
}

bool breed_dye(Creature *c, int id)
{
    if (!c->live || c->kind != CREATURE_SHEEP || !dye_is(id) || id - ITEM_DYE_WHITE == c->farm.wool)
        return false;
    c->farm.wool = (uint8_t)(id - ITEM_DYE_WHITE);
    return true;
}

/* A baby of a and b's kind between them, if there is room. */
static bool make_baby(Creatures *cs, const World *w, Creature *a, Creature *b)
{
    float x = (a->x + b->x) * 0.5f, z = (a->z + b->z) * 0.5f;
    Creature *c = creatures_room(cs, w, x, z);
    uint32_t r = next(a);

    if (c == NULL || c == a || c == b)
        return false;
    memset(c, 0, sizeof *c);
    c->live = true;
    c->kind = a->kind;
    c->x = x;
    c->y = a->y > b->y ? a->y : b->y;
    c->z = z;
    c->yaw = (float)(r % 360u) * 0.017453293f;
    c->aim = c->yaw;
    c->t = -1.0f; /* not worked out yet */
    c->lit_age = CREATURE_LIGHT_REFRESH;
    c->rng = r ^ 0x5BD1E995u;
    c->farm.grow = BREED_GROW_TIME;
    c->farm.wool = (r >> 8) & 1 ? a->farm.wool : b->farm.wool; /* a lamb: one parent's colour */
    return true;
}

/* The nearest other of c's kind in love within BREED_RANGE, else NULL. */
static Creature *mate_of(Creatures *cs, const Creature *c, float *dist)
{
    Creature *best = NULL;
    float most = BREED_RANGE * BREED_RANGE;
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *o = &cs->c[k];
        float dx = o->x - c->x, dy = o->y - c->y, dz = o->z - c->z, d = dx * dx + dy * dy + dz * dz;

        if (o != c && o->live && o->kind == c->kind && o->farm.love > 0.0f && d < most) {
            most = d;
            best = o;
        }
    }
    *dist = sqrtf(most);
    return best;
}

/* One farm animal's clocks on by dt. */
static void tick(Creature *c, const World *w, float dt)
{
    c->farm.love = c->farm.love > dt ? c->farm.love - dt : 0.0f;
    c->farm.rest = c->farm.rest > dt ? c->farm.rest - dt : 0.0f;
    c->farm.grow = c->farm.grow > dt ? c->farm.grow - dt : 0.0f;
    if (c->kind == CREATURE_SHEEP && c->farm.shorn &&
        world_get(w, (int)floorf(c->x), (int)floorf(c->y - 0.5f), (int)floorf(c->z)) == BLOCK_GRASS &&
        (float)(next(c) % 65536u) < 65536.0f * dt / BREED_REGROW_MEAN)
        c->farm.shorn = false; /* it ate the grass: its wool is back */
}

int breed_step(Creatures *cs, const World *w, float dt)
{
    int k, made = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        if (cs->c[k].live && breed_farm(cs->c[k].kind))
            tick(&cs->c[k], w, dt);
    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k], *m;
        float d;

        if (!c->live || !breed_farm(c->kind) || c->farm.love <= 0.0f || (m = mate_of(cs, c, &d)) == NULL)
            continue;
        if (d > BREED_MEET) { /* walk to it */
            c->aim = atan2f(m->z - c->z, m->x - c->x);
            c->walking = true;
            c->think = 1.0f; /* creature_walk.c chooses no other way meanwhile */
            continue;
        }
        if (make_baby(cs, w, c, m))
            made++;
        c->farm.love = m->farm.love = 0.0f;
        c->farm.rest = m->farm.rest = BREED_REST_TIME;
    }
    return made;
}

float breed_scale(const Creature *c)
{
    if (c->kind == CREATURE_BRUTE)
        return BOSS_SCALE; /* PLAY-10: the boss, bigger */
    return breed_farm(c->kind) && breed_baby(c) ? BREED_BABY_SCALE : 1.0f;
}

int breed_wool(const Creature *c)
{
    return c->kind == CREATURE_SHEEP && !c->farm.shorn ? BLOCK_WOOL_WHITE + (c->farm.wool & 15) : BLOCK_AIR;
}

int breed_extra(const Creature *c)
{
    return c->kind == CREATURE_SHEEP ? breed_wool(c) : creature_extra(c->kind);
}

int breed_extra_count(const Creature *c, uint32_t roll)
{
    if (breed_baby(c) || breed_extra(c) == BLOCK_AIR)
        return 0;
    return creature_extra_count(c->kind, roll);
}

void breed_pack(const Creature *c, unsigned char out[2])
{
    int grow = (int)ceilf(c->farm.grow / BREED_GROW_STEP);

    out[0] = out[1] = 0;
    if (!breed_farm(c->kind) || (grow <= 0 && !c->farm.shorn && c->farm.wool == 0))
        return;
    out[0] = (unsigned char)(8 | (c->farm.shorn ? 2 : 0) | ((c->farm.wool & 15) << 4));
    out[1] = (unsigned char)(grow > BREED_GROW_SAVED ? BREED_GROW_SAVED : grow);
}

bool breed_bytes_ok(int kind, unsigned flags, unsigned grow)
{
    if (flags == 0 && grow == 0)
        return true;
    if (!breed_farm(kind) || (flags & 0x0D) != 8 || grow > BREED_GROW_SAVED)
        return false;
    return kind == CREATURE_SHEEP || (flags & 0xF2) == 0; /* wool, shorn: a sheep's alone */
}

void breed_unpack(Creature *c, unsigned flags, unsigned grow)
{
    memset(&c->farm, 0, sizeof c->farm);
    if (!(flags & 8))
        return;
    c->farm.shorn = (flags & 2) != 0;
    c->farm.wool = (uint8_t)(flags >> 4);
    c->farm.grow = (float)grow * BREED_GROW_STEP;
}
