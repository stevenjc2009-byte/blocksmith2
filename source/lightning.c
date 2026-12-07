#include "lightning.h"

/* LIGHT-5 (lightning.h). */

static Lightning s_live = { LIGHTNING_WAIT_MIN, 0.0f, -1.0f, 1u };

Lightning *lightning_live(void)
{
    return &s_live;
}

/* 0 up to 1 (xorshift). */
static float unit(Lightning *l)
{
    uint32_t x = l->rng ? l->rng : 1u;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    l->rng = x;
    return (float)(x >> 8) * (1.0f / 16777216.0f);
}

void lightning_init(Lightning *l, uint32_t seed)
{
    l->rng = seed * 2654435761u + 0x7F4A7C15u;
    l->flash = 0.0f;
    l->thunder = -1.0f;
    l->wait = LIGHTNING_WAIT_MIN + unit(l) * (LIGHTNING_WAIT_MAX - LIGHTNING_WAIT_MIN);
}

bool lightning_step(Lightning *l, float strength, bool outside, float dt)
{
    bool due = false;

    l->flash = l->flash > dt ? l->flash - dt : 0.0f;
    if (l->thunder >= 0.0f) {
        l->thunder -= dt;
        if (l->thunder < 0.0f)
            due = true;
    }
    if (outside && strength >= LIGHTNING_RAIN) {
        l->wait -= dt;
        if (l->wait <= 0.0f) {
            l->flash = LIGHTNING_FLASH;
            l->thunder = LIGHTNING_THUNDER_MIN + unit(l) * (LIGHTNING_THUNDER_MAX - LIGHTNING_THUNDER_MIN);
            l->wait = LIGHTNING_WAIT_MIN + unit(l) * (LIGHTNING_WAIT_MAX - LIGHTNING_WAIT_MIN);
        }
    }
    return due;
}

float lightning_level(const Lightning *l)
{
    return l->flash > 0.0f ? l->flash / LIGHTNING_FLASH : 0.0f;
}

float lightning_lift(float v, float level)
{
    if (level <= 0.0f)
        return v;
    if (level > 1.0f)
        level = 1.0f;
    return v + (1.0f - v) * LIGHTNING_LIFT * level;
}

uint32_t lightning_lift_rgba(uint32_t rgba, float level)
{
    uint32_t out = rgba & 0xFFu;
    int shift;

    for (shift = 8; shift < 32; shift += 8) {
        float v = lightning_lift((float)((rgba >> shift) & 0xFFu) / 255.0f, level);
        out |= (uint32_t)(v * 255.0f + 0.5f) << shift;
    }
    return out;
}
