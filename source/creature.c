#include <math.h>
#include <string.h>

#include "body.h"
#include "boss.h"
#include "creature.h"
#include "light.h"
#include "wild.h"
#include "world_coords.h"

/* Animals' bodies (row 6-01): falling, walls, landing, and torch light.
 * Making them with the land is creature_spawn.c. */

#define STEP_MAX 0.2f  /* blocks one may move in one go, so none passes through a block */
#define FEET 0.05f /* fxs-: how high up its body a block put on it is looked for */

/* pig, cow (row 6-01f), sheep (6-01g), chicken (6-01h), ghoul and
 * crawler (6-02: the ghoul fits a door, the crawler a one-block hole),
 * squid (sq-: fits a block of water), wolf and cat (pets-; vil-: their
 * widths were left out, so 0), villager (vil-: fits a doorway) */
static const float k_half[CREATURE_KINDS] = { 0.45f, 0.45f, 0.45f, 0.25f, 0.4f, 0.45f, 0.35f, 0.3f, 0.25f, 0.3f,
                                              0.4f * BOSS_SCALE, /* PLAY-10: a ghoul's, bigger */
                                              0.45f, 0.2f, 0.2f }; /* WORLD-5: horse (fits a doorway), rabbit, fish */
static const float k_height[CREATURE_KINDS] = { 0.9f, 1.5f, 1.3f, 0.7f, 1.9f, 0.6f, 0.9f, 0.85f, 0.7f, 1.9f,
                                                1.9f * BOSS_SCALE, 1.6f, 0.5f, 0.3f };

float creature_half(int kind)
{
    return kind >= 0 && kind < CREATURE_KINDS ? k_half[kind] : 0.5f;
}

float creature_height(int kind)
{
    return kind >= 0 && kind < CREATURE_KINDS ? k_height[kind] : 1.0f;
}

float creature_fall_max(int kind)
{
    return kind == CREATURE_CHICKEN ? CREATURE_CHICKEN_FALL_MAX : CREATURE_FALL_MAX;
}

void creatures_init(Creatures *cs)
{
    memset(cs, 0, sizeof *cs);
}

int creatures_live(const Creatures *cs)
{
    int k, n = 0;

    for (k = 0; k < CREATURE_MAX; k++)
        n += cs->c[k].live;
    return n;
}

static int cell(float v)
{
    return (int)floorf(v);
}

/* fxs-: c's body from height y to y + high at (x, z) against the blocks
 * as the player's meets them (body.h: a shaped block's own boxes); with
 * edge, as body_box_hits(). */
static bool box_hits(const Creature *c, const World *w, float x, float y, float z, float high, int dir,
                     float *edge)
{
    float h = creature_half(c->kind);
    float lo[3] = { x - h, y, z - h }, hi[3] = { x + h, y + high, z + h };

    return body_box_hits(w, lo, hi, 1, dir, edge);
}

bool creature_hits(const Creature *c, const World *w, float x, float y, float z)
{
    return box_hits(c, w, x, y, z, creature_height(c->kind), 0, NULL);
}

/* One short move of c: x, then z, then y, each stopped by a block. */
static void move(Creature *c, const World *w, float dt)
{
    float nx, nz, ny, top = 0.0f;

    if (!(creature_swims(c->kind) && c->afloat)) /* sq-: a squid in water floats (WORLD-5: a fish too) */
        c->vy -= CREATURE_GRAVITY * dt;
    c->vy = c->vy < -creature_fall_max(c->kind) ? -creature_fall_max(c->kind) : c->vy;
    nx = c->x + c->vx * dt;
    if (creature_hits(c, w, nx, c->y, c->z))
        c->vx = 0.0f;
    else
        c->x = nx;
    nz = c->z + c->vz * dt;
    if (creature_hits(c, w, c->x, c->y, nz))
        c->vz = 0.0f;
    else
        c->z = nz;
    ny = c->y + c->vy * dt;
    if (!box_hits(c, w, c->x, ny, c->z, creature_height(c->kind), -1, &top)) {
        c->y = ny;
    } else {
        if (c->vy < 0.0f) /* landed on the top of a block (fxs-: or a slab's); else its head hit a ceiling */
            c->y = top;
        c->vy = 0.0f;
    }
}

static bool stale(const Creature *c, const World *w)
{
    return c->lit_age >= CREATURE_LIGHT_REFRESH || c->lit_edits != w->torch_edits ||
           c->lit_at[0] != cell(c->x) || c->lit_at[1] != cell(c->y) || c->lit_at[2] != cell(c->z);
}

/* Work out again the torch light of CREATURE_LIGHTS_A_STEP stale animals at
 * most, going round from where the last step stopped so none waits for
 * ever (as dropped.c). */
static void relight(Creatures *cs, const World *w)
{
    int i, done = 0, start = cs->lit_next;

    for (i = 0; i < CREATURE_MAX && done < CREATURE_LIGHTS_A_STEP; i++) {
        int k = (start + i) % CREATURE_MAX;
        Creature *c = &cs->c[k];

        if (!c->live || !stale(c, w) ||
            !world_chunk(w, block_to_chunk(cell(c->x)), block_to_chunk(cell(c->z))))
            continue;
        c->lit_at[0] = cell(c->x);
        c->lit_at[1] = cell(c->y);
        c->lit_at[2] = cell(c->z);
        c->t = light_world_t(w, c->lit_at[0], c->lit_at[1], c->lit_at[2]); /* overnight 11-30: torch and sky */
        c->lit_edits = w->torch_edits;
        c->lit_age = 0.0f;
        done++;
        cs->lit_next = (k + 1) % CREATURE_MAX;
    }
}

void creatures_step(Creatures *cs, const World *w, float dt)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];
        float fast, sub, top = 0.0f;
        int n, s;

        if (!c->live)
            continue;
        c->hurt = c->hurt > dt ? c->hurt - dt : 0.0f; /* row 6-01d: the red flash wears off */
        if (!world_chunk(w, block_to_chunk(cell(c->x)), block_to_chunk(cell(c->z))))
            continue; /* its chunk is not loaded: it waits */
        c->lit_age += dt;
        if (box_hits(c, w, c->x, c->y, c->z, FEET, -1, &top)) { /* a block put on it: up out of it */
            c->y = top; /* fxs-: onto the top of what its feet are in */
            c->vy = 0.0f;
        }
        /* Short enough moves that none passes through a block. */
        fast = fabsf(c->vx);
        fast = fabsf(c->vz) > fast ? fabsf(c->vz) : fast;
        fast = fabsf(c->vy) + CREATURE_GRAVITY * dt > fast ? fabsf(c->vy) + CREATURE_GRAVITY * dt : fast;
        n = (int)ceilf(fast * dt / STEP_MAX);
        n = n < 1 ? 1 : n;
        sub = dt / (float)n;
        for (s = 0; s < n; s++)
            move(c, w, sub);
    }
    relight(cs, w);
}
