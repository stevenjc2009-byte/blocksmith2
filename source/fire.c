#include "fire.h"

#include "block.h"
#include "chunk.h"
#include "weather.h"

/* PLAY-3: the burning blocks (fire.h): lighting, spreading, burning away
 * and going out. The player and the creatures are fire_hurt.c's. */

static const int k_side[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 0, 1, 0 }, { 0, -1, 0 } };

void fires_init(Fires *f)
{
    f->n = 0;
    f->rng = 0x5EEDF1E5u;
    f->clock = 0.0f;
    f->mob_tick = 0.0f;
    f->changed_n = 0;
}

bool fire_flammable(int b)
{
    return (b >= BLOCK_BIRCH_LOG && b <= BLOCK_ACACIA_LEAVES) || /* the five other logs, then the six leaves */
           (b >= BLOCK_BIRCH_PLANKS && b <= BLOCK_ACACIA_PLANKS) || (b >= BLOCK_WOOL_WHITE && b <= BLOCK_WOOL_BLACK) ||
           b == BLOCK_LOG || b == BLOCK_PLANKS || b == BLOCK_BOOKSHELF || b == BLOCK_HAY_BALE;
}

bool fire_at(const Fires *f, int x, int y, int z)
{
    int i;

    for (i = 0; i < f->n; i++)
        if (f->c[i].x == x && f->c[i].y == y && f->c[i].z == z)
            return true;
    return false;
}

/* Water (any) in one of the six cells beside (x, y, z)? */
static bool wet_near(const World *w, int x, int y, int z)
{
    int k;

    for (k = 0; k < 6; k++)
        if (block_is_water(world_get(w, x + k_side[k][0], y + k_side[k][1], z + k_side[k][2])))
            return true;
    return false;
}

/* Does rain fall on (x, y, z): a place it rains, nothing over it? */
static bool rained_on(const World *w, int x, int y, int z)
{
    if (weather_dry(w->seed, x, z))
        return false;
    for (y++; y < WORLD_HEIGHT; y++)
        if (world_get(w, x, y, z) != BLOCK_AIR)
            return false;
    return true;
}

bool fire_light(Fires *f, const World *w, int x, int y, int z)
{
    FireCell *c;

    if (f->n >= FIRE_MAX || !fire_flammable(world_get(w, x, y, z)) || fire_at(f, x, y, z) || wet_near(w, x, y, z))
        return false;
    c = &f->c[f->n++];
    c->x = x;
    c->y = (int16_t)y;
    c->z = z;
    c->left = FIRE_BURN_S;
    c->spread = FIRE_SPREAD_S;
    return true;
}

static uint32_t next(Fires *f)
{
    f->rng ^= f->rng << 13;
    f->rng ^= f->rng >> 17;
    f->rng ^= f->rng << 5;
    return f->rng;
}

/* Cell i tries to spread: false if water or rain put it out instead. */
static bool spread(Fires *f, World *w, bool raining, int i)
{
    int x = f->c[i].x, y = f->c[i].y, z = f->c[i].z, k;

    if (wet_near(w, x, y, z) || (raining && rained_on(w, x, y, z)))
        return false;
    for (k = 0; k < 6; k++) {
        int nx = x + k_side[k][0], ny = y + k_side[k][1], nz = z + k_side[k][2];

        if (fire_flammable(world_get(w, nx, ny, nz)) && next(f) % FIRE_SPREAD_ONE_IN == 0)
            fire_light(f, w, nx, ny, nz);
    }
    return true;
}

int fire_update(Fires *f, World *w, bool raining, float dt)
{
    int i = 0, burned = 0;

    f->changed_n = 0;
    f->clock += dt;
    while (i < f->n) {
        FireCell *c = &f->c[i];
        bool out = !fire_flammable(world_get(w, c->x, c->y, c->z)); /* dug out or changed: stops */

        if (!out && (c->left -= dt) <= 0.0f) {
            WaterFlowChange *ch = &f->changed[f->changed_n++];

            world_break(w, c->x, c->y, c->z); /* burned away: nothing drops */
            ch->x = c->x;
            ch->y = c->y;
            ch->z = c->z;
            ch->torch = ch->plant = ch->sky = true; /* the meshes built whole and the light again, as a washed-out torch */
            burned++;
            out = true;
        } else if (!out && (c->spread -= dt) <= 0.0f) {
            c->spread += FIRE_SPREAD_S;
            out = !spread(f, w, raining, i);
        }
        if (out)
            f->c[i] = f->c[--f->n];
        else
            i++;
    }
    return burned;
}

bool fire_touching(const Fires *f, float x0, float y0, float z0, float x1, float y1, float z1)
{
    int i;

    for (i = 0; i < f->n; i++) {
        const FireCell *c = &f->c[i];

        if (x0 < c->x + 1 + FIRE_REACH && x1 > c->x - FIRE_REACH && y0 < c->y + 1 + FIRE_REACH &&
            y1 > c->y - FIRE_REACH && z0 < c->z + 1 + FIRE_REACH && z1 > c->z - FIRE_REACH)
            return true;
    }
    return false;
}
