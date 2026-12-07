/* Row 6-01d: R hits an animal (creature.h). Pure C, no 3DS calls, so the
 * PC tests run it. */
#include <math.h>

#include "block.h"
#include "boss.h"
#include "creature.h"
#include "creature_squid.h"
#include "enchant.h"
#include "item.h"
#include "pet.h"
#include "tool.h"
#include "vill.h"
#include "wild.h"

int creature_health(int kind)
{
    switch (kind) {
    case CREATURE_PIG: return CREATURE_PIG_HEALTH;
    case CREATURE_COW: return CREATURE_COW_HEALTH; /* row 6-01f */
    case CREATURE_SHEEP: return CREATURE_SHEEP_HEALTH; /* row 6-01g */
    case CREATURE_CHICKEN: return CREATURE_CHICKEN_HEALTH; /* row 6-01h */
    case CREATURE_GHOUL: return CREATURE_GHOUL_HEALTH; /* row 6-02 */
    case CREATURE_CRAWLER: return CREATURE_CRAWLER_HEALTH;
    case CREATURE_SQUID: return CREATURE_SQUID_HEALTH; /* sq- */
    case CREATURE_WOLF: return PET_WOLF_HEALTH; /* pets- */
    case CREATURE_CAT: return PET_CAT_HEALTH;
    case CREATURE_VILLAGER: return VILL_HEALTH; /* vil- */
    case CREATURE_BRUTE: return BOSS_HEALTH; /* PLAY-10 */
    case CREATURE_HORSE: return WILD_HORSE_HEALTH; /* WORLD-5 */
    case CREATURE_RABBIT: return WILD_RABBIT_HEALTH;
    case CREATURE_FISH: return WILD_FISH_HEALTH;
    default:           return 0;
    }
}

/* swd-: a plain sword's attack points (row 9-08: iron, gold, diamond too). */
static int sword_damage(int sword)
{
    switch (sword) {
    case ITEM_STONE_SWORD:   return CREATURE_STONE_SWORD_DAMAGE;
    case ITEM_IRON_SWORD:    return CREATURE_IRON_SWORD_DAMAGE;
    case ITEM_GOLD_SWORD:    return CREATURE_GOLD_SWORD_DAMAGE;
    case ITEM_DIAMOND_SWORD: return CREATURE_DIAMOND_SWORD_DAMAGE;
    default:                 return CREATURE_WOOD_SWORD_DAMAGE;
    }
}

int creature_damage_half(int id)
{
    if (!tool_is(id) || tool_kind(id) == TOOL_NONE) /* sto-: a fishing rod hits as a hand */
        return CREATURE_HAND_DAMAGE * 2;
    if (tool_kind(id) == TOOL_SWORD) /* swd-: not upgraded; Sharpness as the other tools' */
        return sword_damage(tool_base(id)) * 2 + ench_damage_half(id);
    /* Stone or wood by the plain tool, one harder a level (row 6-07), and
     * Sharpness's (sto-, enchant.h). */
    return (tool_speed(tool_base(id)) >= TOOL_STONE_SPEED ? CREATURE_STONE_DAMAGE : CREATURE_WOOD_DAMAGE) * 2 +
           tool_level(id) * 2 + ench_damage_half(id);
}

int creature_damage(int id)
{
    return creature_damage_half(id) / 2;
}

/* Where along the ray (o + d * s) it enters the slab lo..hi of one axis:
 * narrows *in and *out; false once they cross. */
static bool slab(float o, float d, float lo, float hi, float *in, float *out)
{
    float a, b;

    if (fabsf(d) < 1e-6f)
        return o >= lo && o <= hi;
    a = (lo - o) / d;
    b = (hi - o) / d;
    if (a > b) {
        float t = a;
        a = b;
        b = t;
    }
    *in = a > *in ? a : *in;
    *out = b < *out ? b : *out;
    return *in <= *out;
}

int creature_ray(const Creatures *cs, float ox, float oy, float oz, float dx, float dy, float dz,
                 float reach, float *dist)
{
    float len = sqrtf(dx * dx + dy * dy + dz * dz), best = reach;
    int i, found = -1;

    if (len <= 0.0f)
        return -1;
    dx /= len;
    dy /= len;
    dz /= len;
    for (i = 0; i < CREATURE_MAX; i++) {
        const Creature *c = &cs->c[i];
        float h, in = 0.0f, out = best;

        if (!c->live)
            continue;
        h = creature_half(c->kind);
        if (slab(ox, dx, c->x - h, c->x + h, &in, &out) &&
            slab(oy, dy, c->y, c->y + creature_height(c->kind), &in, &out) &&
            slab(oz, dz, c->z - h, c->z + h, &in, &out) && in <= best) {
            best = in;
            found = i;
        }
    }
    if (found >= 0 && dist)
        *dist = best;
    return found;
}

int creature_hit(Creatures *cs, int i, int damage, float dx, float dz)
{
    return creature_hit_half(cs, i, damage * 2, dx, dz);
}

int creature_hit_half(Creatures *cs, int i, int half, float dx, float dz)
{
    Creature *c;
    float len = sqrtf(dx * dx + dz * dz);

    if (i < 0 || i >= CREATURE_MAX)
        return CREATURE_HIT_NONE;
    c = &cs->c[i];
    if (!c->live || c->hurt > 0.0f)
        return CREATURE_HIT_NONE;
    half += c->half; /* the half point left from its last hit */
    c->harm += half / 2;
    c->half = half % 2;
    if (c->harm >= creature_health(c->kind)) {
        c->live = false;
        return CREATURE_HIT_KILLED;
    }
    c->hurt = CREATURE_HURT_TIME;
    if (len > 0.0f) {
        c->vx = dx / len * CREATURE_KNOCK_SPEED;
        c->vz = dz / len * CREATURE_KNOCK_SPEED;
    }
    c->vy = CREATURE_KNOCK_UP;
    return CREATURE_HIT_HURT;
}

int creature_meat(int kind)
{
    switch (kind) {
    case CREATURE_PIG: return ITEM_RAW_PORK;
    case CREATURE_COW: return ITEM_RAW_BEEF; /* row 6-01f */
    case CREATURE_SHEEP: return ITEM_RAW_MUTTON; /* row 6-01g: its wool is creature_extra()'s */
    case CREATURE_CHICKEN: return ITEM_RAW_CHICKEN; /* row 6-01h; its feathers are creature_extra()'s since ITM-22 */
    case CREATURE_SQUID: return ITEM_INK_SAC; /* sq-: 1 to CREATURE_MEAT_MAX, as Minecraft's */
    case CREATURE_HORSE: return ITEM_LEATHER; /* WORLD-5: its hide; its saddle is horse_saddle_drop()'s */
    case CREATURE_RABBIT: return ITEM_RAW_RABBIT;
    case CREATURE_FISH: return ITEM_RAW_FISH;
    default:           return BLOCK_AIR;
    }
}

int creature_meat_count(uint32_t roll)
{
    roll *= 2654435761u; /* spread the low bits */
    return 1 + (int)((roll >> 16) % CREATURE_MEAT_MAX);
}

int creature_extra(int kind)
{
    switch (kind) {
    case CREATURE_SHEEP: return BLOCK_WOOL_WHITE; /* itm- group, as Minecraft's */
    case CREATURE_COW:   return ITEM_LEATHER;
    case CREATURE_GHOUL: return ITEM_BONE; /* pets-: the wolf's taming bone */
    case CREATURE_CHICKEN: return ITEM_FEATHER; /* ITM-22: feathers after all (v0.4.0 pick; row 6-01h said none) */
    default:             return BLOCK_AIR;
    }
}

int creature_extra_count(int kind, uint32_t roll)
{
    if (kind == CREATURE_SHEEP)
        return 1;
    if (kind == CREATURE_GHOUL || kind == CREATURE_CHICKEN) /* pets-: 0 to 2; ITM-22: a chicken's feathers the same */
        return (int)(((roll * 0x85EBCA77u) >> 16) % 3);
    if (kind == CREATURE_COW) /* 0 to CREATURE_LEATHER_MAX, not the meat's roll */
        return (int)(((roll * 0x85EBCA77u) >> 16) % (CREATURE_LEATHER_MAX + 1));
    return 0;
}
