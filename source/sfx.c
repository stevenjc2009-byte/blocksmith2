#include "sfx.h"

#include <math.h>

#include "blk.h"
#include "more_blk.h"
#include "build_blk.h"
#include "under_blk.h"
#include "block.h"
#include "circ.h"
#include "shape.h"

/* How each clip is made: white noise through a one-pole low-pass (lp near
 * 1 bright, near 0 dull) plus a sine swept from hz0 to hz1, under an
 * envelope that rises over attack ms and dies away over the rest, repeated
 * bursts times across the clip (the crunches of eating). The loudest
 * sample is scaled to gain of full scale. */
typedef struct {
    int ms;
    float noise, lp;
    float tone, hz0, hz1;
    int attack_ms;
    int bursts;
    float gain;
} SfxShape;

static const SfxShape k_shapes[SFX_COUNT] = {
    [SFX_BREAK_STONE] = { 180, 1.0f, 0.60f, 0.0f, 0, 0, 2, 1, 0.80f },
    [SFX_BREAK_WOOD] = { 160, 0.6f, 0.25f, 0.5f, 190, 120, 2, 1, 0.80f },
    [SFX_BREAK_SOFT] = { 170, 1.0f, 0.10f, 0.0f, 0, 0, 3, 1, 0.75f },
    [SFX_PLACE] = { 90, 0.5f, 0.20f, 0.6f, 150, 90, 1, 1, 0.70f },
    [SFX_STEP_STONE] = { 60, 1.0f, 0.45f, 0.0f, 0, 0, 1, 1, 0.35f },
    [SFX_STEP_WOOD] = { 60, 0.5f, 0.20f, 0.5f, 210, 150, 1, 1, 0.35f },
    [SFX_STEP_SOFT] = { 70, 1.0f, 0.08f, 0.0f, 0, 0, 2, 1, 0.30f },
    [SFX_HURT] = { 250, 0.15f, 0.30f, 1.0f, 520, 240, 5, 1, 0.85f },
    [SFX_EAT] = { 420, 1.0f, 0.30f, 0.0f, 0, 0, 2, 3, 0.60f },
    [SFX_HIT] = { 120, 0.7f, 0.40f, 0.6f, 130, 60, 1, 1, 0.80f },
    [SFX_SPLASH] = { 450, 1.0f, 0.35f, 0.0f, 0, 0, 40, 1, 0.70f },
    [SFX_DOOR] = { 220, 0.4f, 0.15f, 0.7f, 95, 70, 2, 2, 0.70f },
    [SFX_POP] = { 80, 0.0f, 0.0f, 1.0f, 600, 1200, 2, 1, 0.60f },
    [SFX_GROWL] = { 600, 0.4f, 0.10f, 0.8f, 85, 58, 80, 1, 0.75f },
    [SFX_SQUID_HURT] = { 180, 0.5f, 0.12f, 0.5f, 340, 180, 10, 1, 0.50f },
    [SFX_SQUID_DIE] = { 420, 0.5f, 0.10f, 0.5f, 260, 70, 25, 1, 0.50f },
    [SFX_NOTE] = { 500, 0.0f, 0.0f, 1.0f, 370, 370, 3, 1, 0.70f },
    [SFX_THUNDER] = { 900, 1.0f, 0.03f, 0.4f, 60, 35, 30, 2, 0.90f }, /* LIGHT-5 */
    [SFX_DRIP] = { 140, 0.0f, 0.0f, 1.0f, 1500, 700, 2, 1, 0.55f },  /* FEAT-9 */
    [SFX_WIND] = { 850, 1.0f, 0.02f, 0.0f, 0, 0, 350, 1, 0.45f },
    [SFX_BIRD] = { 360, 0.0f, 0.0f, 1.0f, 2600, 3800, 4, 3, 0.45f },
    [SFX_CRICKET] = { 480, 0.05f, 0.5f, 1.0f, 4400, 4400, 2, 6, 0.35f },
};

#define SFX_FADE_MS 5 /* every clip ends at silence: no click */

int sfx_material(int block)
{
    block = shape_base(block); /* shp-: a shaped block sounds as what it is cut from */
    if (block_is_circ(block)) /* circ- group: its table (circ.c) */
        return circ_sfx(block);
    if (blk_is(block)) /* the blk- group: its table (blk.c) */
        return blk_sfx(block);
    if (und_is(block)) /* und- group: its table (under_blk.c) */
        return und_sfx(block);
    if (mor_is(block)) /* the v0.4.0 blocks: their table (more_blk.c) */
        return mor_sfx(block);
    if (bld_is(block)) /* BUILD-5 and on: their table (build_blk.c) */
        return bld_sfx(block);
    if (block == BLOCK_PLANKS || block == BLOCK_LOG || block == BLOCK_BIRCH_LOG ||
        block == BLOCK_SPRUCE_LOG || block == BLOCK_JUNGLE_LOG || block == BLOCK_ACACIA_LOG ||
        block == BLOCK_DARK_OAK_LOG || block == BLOCK_CRAFTING_TABLE || block_is_chest(block) ||
        block_is_door(block) || block_is_ladder(block) || block_is_bed(block) ||
        block_is_sign(block) || /* row 7-10 */
        block == BLOCK_BARREL || block_is_cocoa(block)) /* sto-; dye-: a cocoa pod */
        return SFX_WOOD;
    if (block == BLOCK_STONE || block == BLOCK_COBBLESTONE || block == BLOCK_MOSSY_COBBLESTONE ||
        block == BLOCK_SANDSTONE || block == BLOCK_GLASS || block == BLOCK_ICE ||
        block_is_furnace(block) || (block >= BLOCK_TERRACOTTA && block <= BLOCK_TERRACOTTA_BROWN) ||
        block == BLOCK_ENCHANT_TABLE || /* sto- */
        block_is_ore(block) || block_is_lava(block)) /* cav- group */
        return SFX_STONE;
    return SFX_SOFT;
}

int sfx_length(int id)
{
    if (id < 0 || id >= SFX_COUNT)
        return 0;
    return k_shapes[id].ms * SFX_RATE / 1000;
}

/* Sample i of clip s (n long), before scaling; *rng and *low carry the
 * noise and its filter from sample to sample, *phase the tone. */
static float sample(const SfxShape *s, int i, int n, uint32_t *rng, float *low, float *phase)
{
    int burst = n / s->bursts, t = i % burst, attack = s->attack_ms * SFX_RATE / 1000;
    int fade = SFX_FADE_MS * SFX_RATE / 1000;
    float env, white, hz, v;

    *rng ^= *rng << 13;
    *rng ^= *rng >> 17;
    *rng ^= *rng << 5;
    white = (float)(*rng >> 8) / 8388608.0f - 1.0f; /* -1 .. 1 */
    *low += s->lp * (white - *low);
    hz = s->hz0 + (s->hz1 - s->hz0) * (float)i / (float)n;
    *phase += 6.2831853f * hz / SFX_RATE;
    if (*phase > 6.2831853f)
        *phase -= 6.2831853f;
    if (attack < 1)
        attack = 1;
    env = t < attack ? (float)t / attack : expf(-4.0f * (float)(t - attack) / (float)(burst - attack));
    if (burst - t < fade) /* down to silence at each burst's end */
        env *= (float)(burst - t) / fade;
    v = s->noise * *low * (s->lp > 0.0f ? 1.0f / sqrtf(s->lp) : 0.0f) + s->tone * sinf(*phase);
    return v * env;
}

void sfx_render(int id, int16_t *out)
{
    const SfxShape *s;
    int n = sfx_length(id), i, pass;
    float peak = 0.0f, scale = 0.0f;

    if (n <= 0)
        return;
    s = &k_shapes[id];
    for (pass = 0; pass < 2; pass++) { /* find the peak, then write */
        uint32_t rng = 0x9e3779b9u ^ (uint32_t)id * 0x85ebca6bu;
        float low = 0.0f, phase = 0.0f;

        for (i = 0; i < n; i++) {
            float v = sample(s, i, n, &rng, &low, &phase);

            if (pass == 0) {
                if (fabsf(v) > peak)
                    peak = fabsf(v);
            } else {
                out[i] = (int16_t)lrintf(v * scale);
            }
        }
        if (pass == 0)
            scale = peak > 0.0f ? s->gain * 32767.0f / peak : 0.0f;
    }
}
