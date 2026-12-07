#include <math.h>

#include "block.h"
#include "creature.h"
#include "creature_squid.h"
#include "player.h"
#include "wild.h"
#include "world_coords.h"

/* Animals wandering (row 6-01b, creature.h): standing a while, walking a
 * while, turning to their way first; hopping up a block in the way,
 * turning from a higher one, a deep drop, water and land not loaded;
 * floating in water. creatures_step() then moves them. */

#define PI_F 3.14159265f
#define TWO_PI 6.2831853f

/* The next of c's own random numbers, 0 to 65535. */
static unsigned next(Creature *c)
{
    c->rng = c->rng * 1664525u + 1013904223u;
    return (c->rng >> 16) & 0xFFFFu;
}

/* One from 0 up to (not) 1. */
static float frac(Creature *c)
{
    return (float)next(c) / 65536.0f;
}

static int cell(float v)
{
    return (int)floorf(v);
}

/* a - b, -pi to pi: how far to turn from b to a, the short way. */
static float apart(float a, float b)
{
    float d = fmodf(a - b, TWO_PI);

    if (d > PI_F)
        d -= TWO_PI;
    else if (d < -PI_F)
        d += TWO_PI;
    return d;
}

/* Is the middle of c's body in water? */
static bool in_water(const Creature *c, const World *w)
{
    return block_is_water(world_get(w, cell(c->x), cell(c->y + creature_height(c->kind) * 0.5f), cell(c->z)));
}

/* Should c stop rather than go on to the column just ahead of it along
 * (fx, fz)? Land not loaded; and, unless it swims, water or no ground
 * within CREATURE_DROP_MAX blocks below its feet. */
static bool edge_ahead(const Creature *c, const World *w, float fx, float fz, bool swims)
{
    float reach = creature_half(c->kind) + CREATURE_LOOK_AHEAD;
    int x = cell(c->x + fx * reach), z = cell(c->z + fz * reach), y = cell(c->y + 0.001f), k;

    if (world_chunk(w, block_to_chunk(x), block_to_chunk(z)) == NULL)
        return true;
    if (swims)
        return false;
    for (k = 0; k <= CREATURE_DROP_MAX + 1; k++) { /* down from its feet's height */
        if (block_is_water(world_get(w, x, y - k, z)))
            return true;
        if (player_solid(w, x, y - k, z))
            return false;
    }
    return true;
}

/* A new way, turned away from the one it faces. */
static void turn_away(Creature *c)
{
    c->aim = apart(c->yaw + PI_F * 0.5f + frac(c) * PI_F, 0.0f);
}

static void choose(Creature *c)
{
    c->think = CREATURE_THINK_MIN + frac(c) * (CREATURE_THINK_MAX - CREATURE_THINK_MIN);
    c->walking = next(c) % 2 == 0;
    if (c->walking)
        c->aim = frac(c) * TWO_PI - PI_F;
}

static void think_one(Creature *c, const World *w, float dt)
{
    bool water = in_water(c, w), ground = creature_hits(c, w, c->x, c->y - 0.01f, c->z);
    /* Swimming: its middle in water, or its feet while it bobs at the top
     * with its middle just out. Only the middle floats it up. */
    bool wet = water || block_is_water(world_get(w, cell(c->x), cell(c->y + 0.1f), cell(c->z)));
    float want_x = 0.0f, want_z = 0.0f, grip;

    c->think -= dt;
    if (c->think <= 0.0f)
        choose(c);
    if (c->walking) {
        float d = apart(c->aim, c->yaw), step = CREATURE_TURN_SPEED * dt, fx, fz;

        c->yaw = apart(c->yaw + (d > step ? step : d < -step ? -step : d), 0.0f);
        fx = cosf(c->yaw);
        fz = sinf(c->yaw);
        /* Looks ahead only once it faces its way, so a new way stays
         * chosen while it turns to it. */
        if (fabsf(apart(c->aim, c->yaw)) >= CREATURE_WALK_TURNED) {
            /* still turning */
        } else if (edge_ahead(c, w, fx, fz, wet)) {
            if (c->speed <= 0.0f)
                turn_away(c); /* (one chasing, row 6-02c, waits at the edge) */
        } else {
            float speed = wet ? CREATURE_SWIM_SPEED : c->speed > 0.0f ? c->speed : CREATURE_WALK_SPEED;

            want_x = fx * speed;
            want_z = fz * speed;
            if ((ground || wet) && creature_hits(c, w, c->x + fx * 0.1f, c->y, c->z + fz * 0.1f)) {
                if (!creature_hits(c, w, c->x + fx * 0.1f, c->y + 1.05f, c->z + fz * 0.1f))
                    c->vy = CREATURE_HOP_SPEED; /* one block: up onto it */
                else if (c->speed <= 0.0f)
                    turn_away(c);
            }
        }
    }
    grip = (ground || wet ? CREATURE_GRIP : CREATURE_AIR_GRIP) * dt;
    grip = grip > 1.0f ? 1.0f : grip;
    c->vx += (want_x - c->vx) * grip;
    c->vz += (want_z - c->vz) * grip;
    if (water) {
        if (c->vy < -CREATURE_SINK_MAX)
            c->vy = -CREATURE_SINK_MAX;
        if (c->vy < CREATURE_FLOAT_RISE) { /* never slows a hop */
            c->vy += CREATURE_FLOAT_UP * dt;
            c->vy = c->vy > CREATURE_FLOAT_RISE ? CREATURE_FLOAT_RISE : c->vy;
        }
    }
}

void creatures_think(Creatures *cs, const World *w, float dt)
{
    int k;

    for (k = 0; k < CREATURE_MAX; k++) {
        Creature *c = &cs->c[k];

        if (!c->live || c->ridden || !world_chunk(w, block_to_chunk(cell(c->x)), block_to_chunk(cell(c->z))))
            continue; /* WORLD-5: a ridden horse goes where its rider says (horse_ride()) */
        if (creature_swims(c->kind)) /* sq-: swims, floats, dries (WORLD-5: a fish too) */
            creature_squid_think(c, w, dt);
        else
            think_one(c, w, dt);
        if (c->kind == CREATURE_RABBIT) /* WORLD-5: hops as it goes */
            wild_rabbit_hop(c, w);
    }
}
