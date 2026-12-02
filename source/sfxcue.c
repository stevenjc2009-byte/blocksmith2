#include "sfxcue.h"

#include <math.h>

#include "block.h"
#include "monster.h"
#include "sfx.h"

static uint32_t next(SfxCue *c)
{
    c->rng ^= c->rng << 13;
    c->rng ^= c->rng >> 17;
    c->rng ^= c->rng << 5;
    return c->rng;
}

/* Seconds to the next growl: SFXCUE_GROWL_MIN .. SFXCUE_GROWL_MAX. */
static float wait(SfxCue *c)
{
    return SFXCUE_GROWL_MIN + (SFXCUE_GROWL_MAX - SFXCUE_GROWL_MIN) * (float)(next(c) % 1001u) / 1000.0f;
}

int sfxcue_hit(int kind, int result)
{
    if (kind != CREATURE_SQUID)
        return SFX_HIT;
    return result == CREATURE_HIT_KILLED ? SFX_SQUID_DIE : result == CREATURE_HIT_HURT ? SFX_SQUID_HURT : -1;
}

bool sfxcue_hit_ink(int kind, int result)
{
    return kind == CREATURE_SQUID && result != CREATURE_HIT_NONE;
}

void sfxcue_init(SfxCue *c, uint32_t seed)
{
    c->have = false;
    c->x = c->z = 0.0f;
    c->wet = false;
    c->walked = 0.0f;
    c->rng = seed ? seed : 0x5F3759DFu;
    c->growl = wait(c);
}

int sfxcue_walk(SfxCue *c, float x, float z, bool on_ground, bool in_water, int below,
                SfxPlay out[2])
{
    float dx = x - c->x, dz = z - c->z, d = sqrtf(dx * dx + dz * dz);
    bool moved = c->have && d <= SFXCUE_JUMP;
    int n = 0;

    if (!moved) /* a respawn or a load: count the stride afresh */
        c->walked = 0.0f;
    if (moved && in_water && !c->wet) {
        out[n].id = SFX_SPLASH;
        out[n++].volume = 1.0f;
    }
    if (moved && on_ground && !in_water && below != BLOCK_AIR) {
        c->walked += d;
        if (c->walked >= SFXCUE_STRIDE) {
            c->walked -= SFXCUE_STRIDE;
            if (c->walked >= SFXCUE_STRIDE) /* one frame, one step */
                c->walked = 0.0f;
            out[n].id = SFX_STEP_STONE + sfx_material(below);
            out[n++].volume = 1.0f;
        }
    }
    c->have = true;
    c->x = x;
    c->z = z;
    c->wet = in_water;
    return n;
}

bool sfxcue_growl(SfxCue *c, const Creatures *cs, float px, float py, float pz, float dt,
                  SfxPlay *out)
{
    float best = SFXCUE_GROWL_NEAR * SFXCUE_GROWL_NEAR;
    int i;
    bool any = false;

    c->growl -= dt;
    if (c->growl > 0.0f)
        return false;
    for (i = 0; i < CREATURE_MAX; i++) {
        const Creature *m = &cs->c[i];
        float dx = m->x - px, dy = m->y - py, dz = m->z - pz, d2 = dx * dx + dy * dy + dz * dz;

        if (m->live && monster_is(m->kind) && d2 < best) {
            best = d2;
            any = true;
        }
    }
    if (!any) {
        c->growl = 1.0f; /* listen again in a second */
        return false;
    }
    c->growl = wait(c);
    out->id = SFX_GROWL;
    out->volume = 1.0f - sqrtf(best) / SFXCUE_GROWL_NEAR;
    if (out->volume < 0.15f)
        out->volume = 0.15f;
    return true;
}
