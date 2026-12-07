#include "mech_rules.h"

#include <string.h>

#include "block.h"

static MechDiff s_diff = MECH_NORMAL;
static unsigned s_off;

MechDiff mech_diff(void)
{
    return s_diff;
}

void mech_set_diff(MechDiff d)
{
    if ((int)d >= 0 && d < MECH_DIFF_COUNT)
        s_diff = d;
}

void mech_diff_next(void)
{
    s_diff = (MechDiff)((s_diff + 1) % MECH_DIFF_COUNT);
}

const char *mech_diff_word(MechDiff d)
{
    static const char *const words[MECH_DIFF_COUNT] = { "PEACEFUL", "EASY", "NORMAL", "HARD" };

    return (int)d >= 0 && d < MECH_DIFF_COUNT ? words[d] : "NORMAL";
}

MechDiff mech_diff_parse(const char *word)
{
    return !strcmp(word, "peaceful") ? MECH_PEACEFUL
           : !strcmp(word, "easy")   ? MECH_EASY
           : !strcmp(word, "hard")   ? MECH_HARD
                                     : MECH_NORMAL;
}

unsigned mech_rules_off(void)
{
    return s_off;
}

void mech_set_rules_off(unsigned off)
{
    s_off = off & MECH_RULES_ALL;
}

bool mech_rule_on(unsigned rule)
{
    return (s_off & rule) == 0;
}

void mech_rule_set(unsigned rule, bool on)
{
    s_off = on ? s_off & ~rule : s_off | (rule & MECH_RULES_ALL);
}

void mech_rules_next(void)
{
    s_off = (s_off + 1u) & MECH_RULES_ALL;
}

void mech_rules_code(char out[4])
{
    out[0] = mech_rule_on(MECH_RULE_MONSTERS) ? 'M' : '-';
    out[1] = mech_rule_on(MECH_RULE_WEATHER) ? 'W' : '-';
    out[2] = mech_rule_on(MECH_RULE_DAYCYCLE) ? 'D' : '-';
    out[3] = 0;
}

unsigned mech_rule_cfg(unsigned off, const char *key, const char *value)
{
    unsigned bit = !strcmp(key, "monsters")  ? MECH_RULE_MONSTERS
                   : !strcmp(key, "weather") ? MECH_RULE_WEATHER
                   : !strcmp(key, "daycycle") ? MECH_RULE_DAYCYCLE
                                              : 0u;

    return !strcmp(value, "off") ? off | bit : off & ~bit;
}

void mech_rules_reset(void)
{
    s_diff = MECH_NORMAL;
    s_off = 0;
}

void mech_rules_settle(GameRules *r)
{
    gamerules_settle(r);
    if (r->mode != GAMEMODE_SURVIVAL)
        mech_rules_reset();
}

bool mech_near_bed(const World *w, int x, int y, int z)
{
    int dx, dy, dz;

    for (dy = -MECH_BED_SAFE_UP; dy <= MECH_BED_SAFE_UP; dy++)
        for (dz = -MECH_BED_SAFE; dz <= MECH_BED_SAFE; dz++)
            for (dx = -MECH_BED_SAFE; dx <= MECH_BED_SAFE; dx++) {
                int b = world_get(w, x + dx, y + dy, z + dz);

                if (b >= BLOCK_BED && b <= BLOCK_BED_END)
                    return true;
            }
    return false;
}

bool mech_monsters_on(void)
{
    return s_diff != MECH_PEACEFUL && mech_rule_on(MECH_RULE_MONSTERS);
}

int mech_scale_hit(int halves)
{
    if (halves <= 0)
        return 0;
    if (s_diff == MECH_EASY)
        return (halves + 1) / 2;
    if (s_diff == MECH_HARD)
        return halves + (halves + 1) / 2;
    return halves;
}

int mech_monster_cap(int cap)
{
    if (!mech_monsters_on())
        return 0;
    if (s_diff == MECH_EASY)
        return cap > 1 ? cap / 2 : cap;
    return cap;
}

float mech_hunger_extra(void)
{
    return s_diff == MECH_HARD ? 0.5f : 0.0f;
}

float mech_time(float dt)
{
    return mech_rule_on(MECH_RULE_DAYCYCLE) ? dt : 0.0f;
}

void mech_weather(Weather *w, float dt)
{
    if (mech_rule_on(MECH_RULE_WEATHER)) {
        weather_step(w, dt);
        return;
    }
    w->raining = false;
    w->strength = 0.0f;
}
