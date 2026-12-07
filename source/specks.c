#include <math.h>
#include <string.h>

#include "blocktex.h"
#include "brew_tiles.h"
#include "light.h"
#include "specks.h"

/* LIGHT-17 (specks.h). */

static float rnd(Specks *s)
{
    uint32_t r = s->ps.rng ? s->ps.rng : 0x6D2B79F5u;

    r ^= r << 13;
    r ^= r >> 17;
    r ^= r << 5;
    s->ps.rng = r;
    return (float)(r >> 8) / 16777216.0f;
}

void specks_init(Specks *s)
{
    particles_init(&s->ps);
    s->clock = 0.0f;
}

bool specks_here(bool underworld, float eye_sky)
{
    return underworld || eye_sky < SPECKS_DARK;
}

static void spawn(Specks *s, Particle *p, bool underworld, float x, float y, float z, float t)
{
    float torch = light_t_torch(t);
    int px = 4 * (int)(rnd(s) * 4.0f), py = (underworld ? 8 : 0) + 4 * (int)(rnd(s) * 2.0f);

    p->x = x + (rnd(s) * 2.0f - 1.0f) * SPECKS_REACH;
    p->y = y + (rnd(s) * 2.0f - 1.0f) * SPECKS_REACH;
    p->z = z + (rnd(s) * 2.0f - 1.0f) * SPECKS_REACH;
    p->vx = (rnd(s) * 2.0f - 1.0f) * SPECKS_DRIFT;
    p->vy = (rnd(s) * 2.0f - 1.0f) * SPECKS_DRIFT + (underworld ? SPECKS_RISE : 0.0f);
    p->vz = (rnd(s) * 2.0f - 1.0f) * SPECKS_DRIFT;
    blocktex_sub_uv(TILE_SPECK, px, py, px + PARTICLES_TEXELS, py + PARTICLES_TEXELS, p->uv);
    p->t = light_vertex_t(torch > SPECKS_GLOW ? torch : SPECKS_GLOW, light_t_sky(t));
    p->life = SPECKS_LIFE_MIN + rnd(s) * (SPECKS_LIFE_MAX - SPECKS_LIFE_MIN);
}

void specks_step(Specks *s, bool here, bool underworld, float x, float y, float z, float t, float dt)
{
    float far = 2.0f * SPECKS_REACH;
    Particle *free_one = NULL;
    int i;

    for (i = 0; i < SPECKS_MAX; i++) {
        Particle *p = &s->ps.p[i];

        if (p->life > 0.0f) {
            p->x += p->vx * dt;
            p->y += p->vy * dt;
            p->z += p->vz * dt;
            p->life -= dt;
            if (fabsf(p->x - x) > far || fabsf(p->y - y) > far || fabsf(p->z - z) > far)
                p->life = 0.0f;
        }
        if (p->life <= 0.0f && !free_one)
            free_one = p;
    }
    s->clock -= dt;
    if (!here) {
        s->clock = 0.0f;
        return;
    }
    if (s->clock <= 0.0f) {
        s->clock = SPECKS_EVERY;
        if (free_one)
            spawn(s, free_one, underworld, x, y, z, t);
    }
}

int specks_live(const Specks *s)
{
    int i, n = 0;

    for (i = 0; i < SPECKS_MAX; i++)
        n += s->ps.p[i].life > 0.0f;
    return n;
}
