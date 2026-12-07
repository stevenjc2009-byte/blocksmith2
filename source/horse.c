#include <math.h>

#include "item.h"
#include "wild.h"

/* WORLD-5: a saddled horse ridden (wild.h). The 3DS glue is
 * survive_horse.c. */

#define TWO_PI 6.2831853f
#define PI_F 3.14159265f

bool horse_saddle(Creature *c, int item)
{
    if (!c->live || c->kind != CREATURE_HORSE || c->saddled || item != ITEM_SADDLE)
        return false;
    c->saddled = true;
    return true;
}

bool horse_rideable(const Creature *c)
{
    return c->live && c->kind == CREATURE_HORSE && c->saddled && !c->ridden;
}

void horse_ride(Creature *c, const World *w, float up, float right, float dt)
{
    float fx, fz, grip = CREATURE_GRIP * dt;

    c->yaw = fmodf(c->yaw + right * WILD_HORSE_TURN * dt, TWO_PI); /* the yaw grows to the right */
    if (c->yaw > PI_F)
        c->yaw -= TWO_PI;
    else if (c->yaw < -PI_F)
        c->yaw += TWO_PI;
    c->aim = c->yaw;
    c->walking = up != 0.0f;
    fx = cosf(c->yaw);
    fz = sinf(c->yaw);
    grip = grip > 1.0f ? 1.0f : grip;
    c->vx += (fx * up * WILD_HORSE_SPEED - c->vx) * grip;
    c->vz += (fz * up * WILD_HORSE_SPEED - c->vz) * grip;
    if (up > 0.0f && creature_hits(c, w, c->x, c->y - 0.01f, c->z) &&
        creature_hits(c, w, c->x + fx * 0.1f, c->y, c->z + fz * 0.1f) &&
        !creature_hits(c, w, c->x + fx * 0.1f, c->y + 1.05f, c->z + fz * 0.1f))
        c->vy = WILD_HORSE_JUMP; /* a block in its way, room over it: over it */
}

float horse_view_yaw(const Creature *c)
{
    return c->yaw + PI_F * 0.5f; /* the camera's ahead is (sin yaw, -cos yaw), a creature's (cos yaw, sin yaw) */
}

void horse_seat(const Creature *c, Player *p)
{
    p->x = c->x;
    p->y = c->y + WILD_HORSE_SEAT;
    p->z = c->z;
    p->vy = 0.0f;
    p->on_ground = true;
}

void horse_get_off(Creature *c, const World *w, Player *p)
{
    /* Right, left, in front, behind: (along the way it faces, to its right). */
    static const signed char k_spot[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };
    float fx = cosf(c->yaw), fz = sinf(c->yaw), gap = creature_half(c->kind) + PLAYER_HALF + 0.05f;
    int k, up;

    c->ridden = false;
    for (up = 0; up <= 1; up++) /* level with it, then a step up */
        for (k = 0; k < 4; k++) {
            float a = (float)k_spot[k][0] * gap, s = (float)k_spot[k][1] * gap;
            float x = c->x + a * fx - s * fz, z = c->z + a * fz + s * fx, y = c->y + (float)up;

            if (player_fits(w, x, y, z)) {
                p->x = x;
                p->y = y;
                p->z = z;
                p->vy = 0.0f;
                p->on_ground = false;
                return;
            }
        }
    horse_seat(c, p); /* nowhere beside it: where it sits, to fall from there */
    p->on_ground = false;
}

int horse_saddle_drop(const Creature *c)
{
    return c->kind == CREATURE_HORSE && c->saddled ? ITEM_SADDLE : BLOCK_AIR;
}
