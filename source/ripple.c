#include <math.h>

#include "block.h"
#include "blocktex.h"
#include "light.h"
#include "ripple.h"
#include "weather.h"

/* LIGHT-14 (ripple.h). */

static float rnd(Ripples *r)
{
    uint32_t x = r->rng ? r->rng : 0x1B873593u;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    r->rng = x;
    return (float)(x >> 8) / 16777216.0f;
}

void ripples_init(Ripples *r, uint32_t seed)
{
    r->rng = seed * 2654435761u + 0x3C6EF372u;
    r->clock = 0.0f;
}

/* The highest block's y + 1 in column (x, z), or -1: not loaded, or none. */
static int top_of(const World *w, int x, int z)
{
    int cx = block_to_chunk(x), cz = block_to_chunk(z), y;
    const Chunk *c = world_chunk(w, cx, cz);
    int lx = x - cx * CHUNK_SIZE, lz = z - cz * CHUNK_SIZE;

    if (c == NULL)
        return -1;
    for (y = WORLD_HEIGHT - 1; y >= 0; y--)
        if (c->blocks[y][lz][lx] != BLOCK_AIR)
            return y + 1;
    return -1;
}

static int ripple(Ripples *r, Particles *ps, const World *w, float ex, float ez)
{
    int x = (int)floorf(ex) + (int)(rnd(r) * (2 * WEATHER_RADIUS + 1)) - WEATHER_RADIUS;
    int z = (int)floorf(ez) + (int)(rnd(r) * (2 * WEATHER_RADIUS + 1)) - WEATHER_RADIUS;
    int top = top_of(w, x, z), i;
    float cx, cz, t;

    if (top < 0 || weather_dry(w->seed, x, z) || weather_snows(w->seed, x, z, top))
        return 0;
    cx = (float)x + 0.2f + 0.6f * rnd(r);
    cz = (float)z + 0.2f + 0.6f * rnd(r);
    t = light_vertex_t(0.0f, 1.0f); /* a column's top sees the sky: no costly light_world_t() */
    for (i = 0; i < RIPPLE_BITS; i++) {
        Particle *p = &ps->p[ps->next];
        float a = 6.2831853f * ((float)i + rnd(r)) / RIPPLE_BITS;
        int px = (int)(rnd(r) * (float)(BLOCKTEX_TILE - PARTICLES_TEXELS + 1));

        p->x = cx;
        p->y = (float)top + PARTICLES_SIZE * 0.5f;
        p->z = cz;
        p->vx = RIPPLE_OUT * cosf(a);
        p->vy = RIPPLE_HOP;
        p->vz = RIPPLE_OUT * sinf(a);
        blocktex_sub_uv(TILE_WATER, px, 0, px + PARTICLES_TEXELS, PARTICLES_TEXELS, p->uv);
        p->t = t;
        p->life = RIPPLE_LIFE;
        ps->next = (ps->next + 1) % PARTICLES_MAX;
    }
    return 1;
}

int ripples_step(Ripples *r, Particles *ps, const World *w, float strength, float x, float z, float dt)
{
    int made = 0;

    if (strength < RIPPLE_RAIN) {
        r->clock = 0.0f;
        return 0;
    }
    r->clock -= dt;
    while (r->clock <= 0.0f) {
        made += ripple(r, ps, w, x, z);
        r->clock += 1.0f / (RIPPLE_RATE * (strength > 1.0f ? 1.0f : strength));
    }
    return made;
}
