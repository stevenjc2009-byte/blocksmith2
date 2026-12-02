#include <math.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "creature.h"
#include "creature_squid.h"
#include "particles.h"
#include "sfx.h"
#include "sfxcue.h"
#include "terrain.h"
#include "test.h"
#include "world.h"

/* sq- extras: a squid still spawns in water under ice, a hit squid squirts
 * a puff of dark ink and makes its own soft sounds. */

static World s_w;
static Particles s_ps;
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static void fill(int x, int y0, int y1, int block)
{
    int y;

    for (y = y0; y <= y1; y++)
        world_set(&s_w, x, y, 0, block);
}

static void under_ice(void)
{
    float feet = 0.0f;

    test_world_cleared(&s_w);
    fill(0, 40, 40, BLOCK_STONE); /* x 0: a frozen sea, deep, one ice block */
    fill(0, 41, TERRAIN_SEA - 1, BLOCK_WATER);
    fill(0, TERRAIN_SEA, TERRAIN_SEA, BLOCK_ICE);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 0, 0, &feet), 1);
    fill(1, 40, 40, BLOCK_STONE); /* x 1: two ice blocks thick */
    fill(1, 41, TERRAIN_SEA - 2, BLOCK_WATER);
    fill(1, TERRAIN_SEA - 1, TERRAIN_SEA, BLOCK_ICE);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 1, 0, &feet), 1);
    fill(2, TERRAIN_SEA - 2, TERRAIN_SEA - 2, BLOCK_STONE); /* x 2: ice over one block of water */
    fill(2, TERRAIN_SEA - 1, TERRAIN_SEA - 1, BLOCK_WATER);
    fill(2, TERRAIN_SEA, TERRAIN_SEA, BLOCK_ICE);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 2, 0, &feet), 0);
    fill(3, 40, TERRAIN_SEA - 1, BLOCK_STONE); /* x 3: ice on land */
    fill(3, TERRAIN_SEA, TERRAIN_SEA, BLOCK_ICE);
    CHECK_EQ_INT(creature_squid_spot(&s_w, 3, 0, &feet), 0);
    fill(4, TERRAIN_SEA, TERRAIN_SEA, BLOCK_ICE); /* x 4: ice alone */
    CHECK_EQ_INT(creature_squid_spot(&s_w, 4, 0, &feet), 0);
}

static void cues(void)
{
    int sq = CREATURE_SQUID, pig = CREATURE_PIG;

    CHECK_EQ_INT(sfxcue_hit(sq, CREATURE_HIT_HURT), SFX_SQUID_HURT);
    CHECK_EQ_INT(sfxcue_hit(sq, CREATURE_HIT_KILLED), SFX_SQUID_DIE);
    CHECK_EQ_INT(sfxcue_hit(sq, CREATURE_HIT_NONE), -1);
    CHECK_EQ_INT(sfxcue_hit(pig, CREATURE_HIT_HURT) == SFX_HIT && sfxcue_hit(pig, CREATURE_HIT_KILLED) == SFX_HIT, 1);
    CHECK_EQ_INT(sfxcue_hit_ink(sq, CREATURE_HIT_HURT) && sfxcue_hit_ink(sq, CREATURE_HIT_KILLED), 1);
    CHECK_EQ_INT(sfxcue_hit_ink(sq, CREATURE_HIT_NONE) || sfxcue_hit_ink(pig, CREATURE_HIT_HURT) ||
                     sfxcue_hit_ink(pig, CREATURE_HIT_KILLED), 0);
    CHECK_EQ_INT(SFX_SQUID_HURT != SFX_SQUID_DIE && SFX_SQUID_DIE < SFX_COUNT, 1);
    CHECK_EQ_INT(sfx_length(SFX_SQUID_DIE) > sfx_length(SFX_SQUID_HURT), 1); /* the dying one is longer */
}

/* The puff: PARTICLES_INK bits at the squid, each showing dark solid texels
 * of the ink sac, gone within two seconds. */
static void ink(void)
{
    int k, n = 0, dark = 0, near = 0;

    test_world_cleared(&s_w);
    blocktex_build(s_atlas);
    particles_init(&s_ps);
    CHECK_EQ_INT(particles_live(&s_ps), 0);
    particles_ink(&s_ps, 5.5f, 70.5f, 5.5f, 0.0f);
    CHECK_EQ_INT(particles_live(&s_ps), PARTICLES_INK);
    for (k = 0; k < PARTICLES_MAX; k++) {
        const Particle *p = &s_ps.p[k];
        int tx, ty;
        uint32_t c;

        if (p->life <= 0.0f)
            continue;
        n++;
        near += fabsf(p->x - 5.5f) < 0.5f && fabsf(p->y - 70.5f) < 0.5f && fabsf(p->z - 5.5f) < 0.5f;
        tx = (int)(((p->uv[0] + p->uv[2]) * 0.5f) * BLOCKTEX_SIZE);
        ty = (int)((1.0f - (p->uv[1] + p->uv[3]) * 0.5f) * BLOCKTEX_HEIGHT);
        c = s_atlas[ty * BLOCKTEX_SIZE + tx];
        dark += (c & 0xFF) == 0xFF && ((c >> 24) & 0xFF) < 90 && ((c >> 16) & 0xFF) < 90 && ((c >> 8) & 0xFF) < 90;
    }
    CHECK_EQ_INT(n, PARTICLES_INK);
    CHECK_EQ_INT(near, PARTICLES_INK);
    CHECK_EQ_INT(dark, PARTICLES_INK);
    for (k = 0; k < 15; k++)
        particles_step(&s_ps, &s_w, 1.0f / 30.0f);
    CHECK_EQ_INT(particles_live(&s_ps) > 0, 1); /* half a second on, still there */
    for (k = 0; k < 60; k++)
        particles_step(&s_ps, &s_w, 1.0f / 30.0f);
    CHECK_EQ_INT(particles_live(&s_ps), 0);
}

void test_squid_extras(void)
{
    under_ice();
    cues();
    ink();
}
