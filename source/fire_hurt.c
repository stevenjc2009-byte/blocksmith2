#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "fire.h"
#include "item.h"
#include "use.h"

/* PLAY-3: what fire does to the player and the creatures, flint and
 * steel, and the flames' pictures (fire.h). */

int fire_player_burn(float *burning, float *wait, bool touch, bool wet, float dt)
{
    if (wet) { /* water puts it out */
        *burning = *wait = 0.0f;
        return 0;
    }
    if (touch)
        *burning = FIRE_CATCH_S;
    else if ((*burning -= dt) <= 0.0f) {
        *burning = *wait = 0.0f;
        return 0;
    }
    if ((*wait -= dt) > 0.0f)
        return 0;
    *wait = FIRE_HURT_EVERY; /* the first burn at once, then one a FIRE_HURT_EVERY */
    return FIRE_HURT_HALF;
}

/* Is creature c in water (at its feet or its middle)? */
static bool mob_wet(const World *w, const Creature *c)
{
    int x = (int)floorf(c->x), z = (int)floorf(c->z);

    return block_is_water(world_get(w, x, (int)floorf(c->y), z)) ||
           block_is_water(world_get(w, x, (int)floorf(c->y + creature_height(c->kind) * 0.5f), z));
}

int fire_mobs(Fires *f, const World *w, Creatures *cs, Dropped *d, const GameRules *r, float dt)
{
    bool tick = (f->mob_tick -= dt) <= 0.0f;
    int i, burned = 0;

    if (tick)
        f->mob_tick = FIRE_HURT_EVERY;
    for (i = 0; i < CREATURE_MAX; i++) {
        Creature *c = &cs->c[i];
        float h;

        if (!c->live)
            continue;
        if (c->burn > 0.0f)
            c->burn -= dt;
        if (!tick)
            continue;
        if (mob_wet(w, c)) {
            c->burn = 0.0f;
            continue;
        }
        h = creature_half(c->kind);
        if (f->n > 0 && fire_touching(f, c->x - h, c->y, c->z - h, c->x + h, c->y + creature_height(c->kind), c->z + h))
            c->burn = FIRE_CATCH_S;
        if (c->burn > 0.0f && use_shot(d, cs, r, i, FIRE_MOB_HALF, 0.0f, 0.0f) != CREATURE_HIT_NONE)
            burned++;
    }
    return burned;
}

bool fire_strike(Fires *f, const World *w, Hotbar *hb, const GameRules *r, int x, int y, int z)
{
    if (hotbar_block(hb) != ITEM_FLINT_STEEL || !fire_light(f, w, x, y, z))
        return false;
    if (r->mode == GAMEMODE_SURVIVAL)
        hotbar_take(hb); /* one use worn */
    return true;
}

/* The corner k (0 .. 3) of a flame from a (its foot) to b (its top), across s. */
static void corner(MeshVertex *o, const float a[3], const float b[3], const float s[3], int k, const float uv[4])
{
    const float *p = k < 2 ? a : b;
    float side = k == 0 || k == 3 ? -0.5f * FIRE_SIZE : 0.5f * FIRE_SIZE;

    o->x = p[0] + s[0] * side;
    o->y = p[1];
    o->z = p[2] + s[2] * side;
    o->u = side < 0.0f ? uv[0] : uv[2];
    o->v = k < 2 ? uv[1] : uv[3];
    o->r = o->g = o->b = 1.0f;
    o->t = 1.0f; /* fire is its own light */
}

int fire_build(const Fires *f, const Camera *cam, MeshVertex out[FIRE_VERTS_MAX])
{
    static const unsigned char k_order[MESH_FACE_VERTS] = { 0, 1, 2, 0, 2, 3 };
    float fw[3], s[3], l;
    int i, v, n = 0;

    camera_forward(cam, fw);
    s[0] = -fw[2]; /* across: fw x up, as an arrow's (arrow.c), so the picture faces the camera */
    s[1] = 0.0f;
    s[2] = fw[0];
    l = sqrtf(s[0] * s[0] + s[2] * s[2]);
    if (l < 1e-3f) {
        s[0] = 1.0f; /* looking straight up or down */
        l = 1.0f;
    }
    s[0] /= l;
    s[2] /= l;
    for (i = 0; i < f->n; i++) {
        const FireCell *c = &f->c[i];
        float a[3] = { c->x + 0.5f, c->y + 0.5f - FIRE_SIZE * 0.5f, c->z + 0.5f }, b[3], dx = cam->x - a[0],
              dz = cam->z - a[2], d = sqrtf(dx * dx + dz * dz), uv[4];

        if (d > 1e-3f) { /* brought out of the block, towards the camera */
            a[0] += dx / d * 0.75f;
            a[2] += dz / d * 0.75f;
        }
        b[0] = a[0];
        b[1] = a[1] + FIRE_SIZE;
        b[2] = a[2];
        blocktex_tile_uv(((int)(f->clock * 6.0f) + c->x + c->z) & 1 ? TILE_FLAME_B : TILE_FLAME_A, uv); /* flicker */
        for (v = 0; v < MESH_FACE_VERTS; v++)
            corner(&out[n + v], a, b, s, k_order[v], uv);
        n += MESH_FACE_VERTS;
    }
    return n;
}
