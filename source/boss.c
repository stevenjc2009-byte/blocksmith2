#include "boss.h"

#include <math.h>
#include <string.h>

#include "achieve.h"
#include "block.h"
#include "item.h"
#include "player.h"
#include "under.h"
#include "world_coords.h"

/* PLAY-10: the underworld's brute and its guards (boss.h). */

#define TURN 6.2831853f

static Boss s_boss;

Boss *boss_live(void)
{
    return &s_boss;
}

void boss_init(Boss *b, uint32_t seed)
{
    b->clock = 0.0f;
    b->rng = seed * 2246822519u + 0x9E3779B9u;
    if (b->rng == 0)
        b->rng = 1u;
}

/* The next random number (xorshift). */
static uint32_t next(Boss *b)
{
    uint32_t x = b->rng ? b->rng : 0x9E3779B9u; /* boss_live() starts at 0 */

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    b->rng = x;
    return x;
}

bool boss_about(const Creatures *cs)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++)
        if (cs->c[k].live && cs->c[k].kind == CREATURE_BRUTE)
            return true;
    return false;
}

/* A kind standing at (x, y, z), its feet's middle, if its body has room
 * there on a floor and the chunk is loaded; true if made. */
static bool make(Boss *b, Creatures *cs, const World *w, int kind, float x, float y, float z)
{
    Creature probe, *c = NULL;
    int k;

    if (!world_chunk(w, block_to_chunk((int)floorf(x)), block_to_chunk((int)floorf(z))) ||
        !player_solid(w, (int)floorf(x), (int)floorf(y) - 1, (int)floorf(z)))
        return false;
    memset(&probe, 0, sizeof probe);
    probe.kind = kind;
    if (creature_hits(&probe, w, x, y, z))
        return false;
    for (k = 0; k < CREATURE_MAX && c == NULL; k++)
        if (!cs->c[k].live)
            c = &cs->c[k];
    if (c == NULL)
        return false;
    *c = probe;
    c->x = x;
    c->y = y;
    c->z = z;
    c->yaw = c->aim = (float)(next(b) >> 8) * (TURN / 16777216.0f) - TURN * 0.5f;
    c->t = -1.0f;
    c->rng = next(b) | 1u;
    c->live = true;
    return true;
}

/* Where the guards stand round the brute, blocks: the first BOSS_GUARDS
 * that have room. */
static const signed char k_guard[8][2] = { { 2, 0 }, { -2, 0 }, { 0, 2 }, { 0, -2 },
                                            { 2, 2 }, { -2, -2 }, { 2, -2 }, { -2, 2 } };

/* One place tried round the player: the brute on the first floor going
 * down from a little above the player's feet, then its guards beside it
 * on the same floor. Returns how many were made. */
static int try_place(Boss *b, Creatures *cs, const World *w, float px, float py, float pz)
{
    float a = (float)(next(b) >> 8) * (TURN / 16777216.0f);
    float d = (float)BOSS_NEAR + (float)(next(b) % (BOSS_FAR - BOSS_NEAR + 1));
    float x = floorf(px + cosf(a) * d) + 0.5f, z = floorf(pz + sinf(a) * d) + 0.5f;
    int y, lo = (int)floorf(py) - 12, made = 0, g;

    if (lo <= UNDER_FLOOR_TOP)
        lo = UNDER_FLOOR_TOP + 1;
    for (y = (int)floorf(py) + 4; y >= lo && made == 0; y--)
        made = make(b, cs, w, CREATURE_BRUTE, x, (float)y, z);
    if (made == 0)
        return 0;
    y++; /* the floor it was made on */
    for (g = 0; g < 8 && made <= BOSS_GUARDS; g++)
        made += make(b, cs, w, CREATURE_GHOUL, x + k_guard[g][0], (float)y, z + k_guard[g][1]);
    return made;
}

int boss_step(Boss *b, Creatures *cs, const World *w, const GameRules *r, bool monsters_on, float px, float py,
              float pz, float dt)
{
    int k;

    if (w->dim != UNDER_BELOW || r->mode != GAMEMODE_SURVIVAL || !monsters_on || boss_about(cs)) {
        b->clock = 0.0f;
        return 0;
    }
    b->clock += dt;
    if (b->clock < BOSS_EVERY)
        return 0;
    b->clock = 0.0f;
    for (k = 0; k < BOSS_TRIES; k++) {
        int made = try_place(b, cs, w, px, py, pz);

        if (made > 0)
            return made;
    }
    return 0;
}

void boss_killed(Dropped *d, const Creature *c, const GameRules *r)
{
    if (c->kind != CREATURE_BRUTE)
        return;
    if (r->mode == GAMEMODE_SURVIVAL)
        dropped_pop(d, c->x, c->y + creature_height(c->kind) * 0.5f, c->z, ITEM_DARK_HEART, 1);
    achieve_earn(achieve_live(), ACHIEVE_BOSS);
}
