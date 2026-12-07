#include "save.h"

#include <math.h>
#include <string.h>

#include "block.h"
#include "item.h"
#include "mech_rules.h"
#include "save_internal.h"
#include "sky.h"
#include "survival.h"
#include "xp.h"

/* world.dat's packing (save.h): the seed, where the player stands and
 * looks, the hotbar, the time of day, the weather, the game mode and death
 * rule, the bag, health and food, the stack counts. Moved out of save.c whole (400-line rule, row 5-01). */

#define INFO_VERSION 12u /* world.dat, difficulty and rules (MECH-1/27); 11 experience (sto-); 10 slot ids in 16 bits (overnight 11-30: ids) */
#define BAG_AT (48 + HOTBAR_SLOTS) /* the bag's first byte */
#define LIFE_AT (BAG_AT + BAG_SLOTS) /* health, food, the hunger clock */
#define COUNT_AT (LIFE_AT + 6) /* the hotbar's counts, then the bag's */
#define BED_AT (COUNT_AT + HOTBAR_SLOTS + BAG_SLOTS) /* the bed's flag, then x, y, z */
#define HIGH_AT (BED_AT + 13) /* version 10: the high bytes of the hotbar's ids, then the bag's */
#define XP_AT (HIGH_AT + HOTBAR_SLOTS + BAG_SLOTS) /* version 11: the level, then the points, 16 bits each */
#define MECH_AT (XP_AT + 4) /* version 12: the difficulty, then the rules switched off */

_Static_assert(MECH_AT + 2 + 4 == SAVE_INFO_SIZE, "save.h's size");
_Static_assert(XP_AT + 4 + 4 == SAVE_INFO_SIZE_V11, "version 11 ends where the difficulty starts");
_Static_assert(XP_AT + 4 == SAVE_INFO_SIZE_V10, "version 10 ends where the experience starts");
_Static_assert(HIGH_AT + 4 == SAVE_INFO_SIZE_V9, "version 9 ends where the high bytes start");

/* Slot id k of a version-v file (n bytes) as this game numbers it, its
 * low byte at lo. Version 10 keeps its high byte at HIGH_AT + k (overnight
 * 11-30: ids); older ones kept a byte, the items from ITEM_FIRST_V9
 * (versions 8 and 9) or ITEM_FIRST_V7 (item.h), and anything past them
 * reads as ITEM_ID_BAD, which no slot may hold. */
static uint16_t slot_id(const uint8_t *in, int lo, int k, int v)
{
    if (v >= 10)
        return (uint16_t)(in[lo] | in[HIGH_AT + k] << 8);
    if (v >= 8)
        return (uint16_t)item_slot_from_byte(in[lo], ITEM_FIRST_V9, ITEM_END_V9);
    return (uint16_t)item_slot_from_byte(in[lo], ITEM_FIRST_V7, ITEM_END_V7);
}

/* Every slot's count fits its block: 0 for an empty slot, 1 to
 * item_count_max() (STACK_MAX, or a tool's uses: row 5-08) for one that
 * holds something. */
static bool counts_ok(const uint16_t *block, const uint8_t *count, int n)
{
    int k;

    for (k = 0; k < n; k++)
        if (count[k] > item_count_max(block[k]) || (block[k] == BLOCK_AIR) != (count[k] == 0))
            return false;
    return true;
}

/* A full stack (or a new tool) in every slot that holds something, 0 in an
 * empty one. */
static void full_counts(const uint16_t *block, uint8_t *count, int n)
{
    int k;

    for (k = 0; k < n; k++)
        count[k] = block[k] == BLOCK_AIR ? 0 : (uint8_t)item_count_max(block[k]);
}

void save_info_pack(const SaveInfo *info, uint8_t out[SAVE_INFO_SIZE])
{
    int k;

    put32(out + 8, info->seed);
    put_float(out + 12, info->x);
    put_float(out + 16, info->y);
    put_float(out + 20, info->z);
    put_float(out + 24, info->yaw);
    put_float(out + 28, info->pitch);
    for (k = 0; k < HOTBAR_SLOTS; k++) { /* each id's low byte, then its high one (overnight 11-30) */
        out[32 + k] = (uint8_t)info->hotbar[k];
        out[HIGH_AT + k] = (uint8_t)(info->hotbar[k] >> 8);
    }
    out[32 + HOTBAR_SLOTS] = info->chosen;
    put_float(out + 33 + HOTBAR_SLOTS, info->daytime);
    out[37 + HOTBAR_SLOTS] = info->weather.raining ? 1 : 0;
    put_float(out + 38 + HOTBAR_SLOTS, info->weather.left);
    put32(out + 42 + HOTBAR_SLOTS, info->weather.rng);
    out[46 + HOTBAR_SLOTS] = (uint8_t)info->rules.mode;
    out[47 + HOTBAR_SLOTS] = (uint8_t)info->rules.death;
    for (k = 0; k < BAG_SLOTS; k++) {
        out[BAG_AT + k] = (uint8_t)info->bag[k];
        out[HIGH_AT + HOTBAR_SLOTS + k] = (uint8_t)(info->bag[k] >> 8);
    }
    out[LIFE_AT] = info->health;
    out[LIFE_AT + 1] = info->food;
    put_float(out + LIFE_AT + 2, info->hunger);
    memcpy(out + COUNT_AT, info->hotbar_count, HOTBAR_SLOTS);
    memcpy(out + COUNT_AT + HOTBAR_SLOTS, info->bag_count, BAG_SLOTS);
    out[BED_AT] = info->bed;
    put32(out + BED_AT + 1, (uint32_t)info->bed_x);
    put32(out + BED_AT + 5, (uint32_t)info->bed_y);
    put32(out + BED_AT + 9, (uint32_t)info->bed_z);
    out[XP_AT] = (uint8_t)info->xp_level; /* sto- */
    out[XP_AT + 1] = (uint8_t)(info->xp_level >> 8);
    out[XP_AT + 2] = (uint8_t)info->xp_points;
    out[XP_AT + 3] = (uint8_t)(info->xp_points >> 8);
    out[MECH_AT] = info->diff < MECH_DIFF_COUNT ? info->diff : (uint8_t)MECH_NORMAL; /* MECH-1/27: a file it writes reads back */
    out[MECH_AT + 1] = info->rules_off & MECH_RULES_ALL;
    seal_as(out, SAVE_INFO_SIZE, "BS2W", INFO_VERSION);
}

bool save_info_unpack(const uint8_t *in, size_t n, SaveInfo *info)
{
    SaveInfo t;
    int k;

    if (!(n == SAVE_INFO_SIZE && sealed_as(in, n, "BS2W", INFO_VERSION)) &&
        !(n == SAVE_INFO_SIZE_V11 && sealed_as(in, n, "BS2W", 11u)) &&
        !(n == SAVE_INFO_SIZE_V10 && sealed_as(in, n, "BS2W", 10u)) &&
        !(n == SAVE_INFO_SIZE_V9 && sealed_as(in, n, "BS2W", 9u)) &&
        !(n == SAVE_INFO_SIZE_V8 && sealed_as(in, n, "BS2W", 8u)) &&
        !(n == SAVE_INFO_SIZE_V8 && sealed_as(in, n, "BS2W", 7u)) &&
        !(n == SAVE_INFO_SIZE_V6 && sealed_as(in, n, "BS2W", 6u)) &&
        !(n == SAVE_INFO_SIZE_V5 && sealed_as(in, n, "BS2W", 5u)) &&
        !(n == SAVE_INFO_SIZE_V4 && sealed_as(in, n, "BS2W", 4u)) &&
        !(n == SAVE_INFO_SIZE_V3 && sealed_as(in, n, "BS2W", 3u)) &&
        !(n == SAVE_INFO_SIZE_V2 && sealed_as(in, n, "BS2W", 2u)) &&
        !(n == SAVE_INFO_SIZE_V1 && sealed_as(in, n, "BS2W", 1u)))
        return false;
    t.version = in[4];
    t.seed = get32(in + 8);
    t.x = get_float(in + 12);
    t.y = get_float(in + 16);
    t.z = get_float(in + 20);
    t.yaw = get_float(in + 24);
    t.pitch = get_float(in + 28);
    for (k = 0; k < HOTBAR_SLOTS; k++)
        t.hotbar[k] = slot_id(in, 32 + k, k, t.version);
    t.chosen = in[32 + HOTBAR_SLOTS];
    t.daytime = n == SAVE_INFO_SIZE_V1 ? SKY_NEW_WORLD : get_float(in + 33 + HOTBAR_SLOTS);
    weather_init(&t.weather, t.seed);
    if (n >= SAVE_INFO_SIZE_V3) { /* n is one of the sizes above */
        if (in[37 + HOTBAR_SLOTS] > 1)
            return false;
        t.weather.raining = in[37 + HOTBAR_SLOTS] == 1;
        t.weather.left = get_float(in + 38 + HOTBAR_SLOTS);
        t.weather.rng = get32(in + 42 + HOTBAR_SLOTS);
        t.weather.strength = t.weather.raining ? 1.0f : 0.0f;
        t.weather.clock = 0.0f;
        if (!(t.weather.left > 0.0f &&
              t.weather.left <= (t.weather.raining ? WEATHER_RAIN_MAX : WEATHER_CLEAR_MAX)))
            return false;
    }
    gamerules_new(&t.rules); /* saved before row 5-01: survival, NORMAL */
    if (n >= SAVE_INFO_SIZE_V4) {
        if (in[46 + HOTBAR_SLOTS] >= GAMEMODE_COUNT || in[47 + HOTBAR_SLOTS] >= DEATH_COUNT)
            return false;
        t.rules.mode = (GameMode)in[46 + HOTBAR_SLOTS];
        t.rules.death = (DeathRule)in[47 + HOTBAR_SLOTS];
        gamerules_settle(&t.rules);
    }
    for (k = 0; k < BAG_SLOTS; k++) /* saved before row 5-02: empty */
        t.bag[k] = BLOCK_AIR;
    if (n >= SAVE_INFO_SIZE_V5) {
        for (k = 0; k < BAG_SLOTS; k++)
            t.bag[k] = slot_id(in, BAG_AT + k, HOTBAR_SLOTS + k, t.version);
        for (k = 0; k < BAG_SLOTS; k++)
            if (!item_slot_ok(t.bag[k]))
                return false;
    }
    t.health = SURVIVAL_MAX; /* saved before row 5-04: full, the clock at 0 */
    t.food = SURVIVAL_MAX;
    t.hunger = 0.0f;
    if (n >= SAVE_INFO_SIZE_V6) {
        t.health = in[LIFE_AT];
        t.food = in[LIFE_AT + 1];
        t.hunger = get_float(in + LIFE_AT + 2);
        if (t.health > SURVIVAL_MAX || t.food > SURVIVAL_MAX ||
            !(t.hunger >= 0.0f && t.hunger < SURVIVAL_HUNGER_S))
            return false;
    }
    if (!isfinite(t.x) || !isfinite(t.y) || !isfinite(t.z) || !isfinite(t.yaw) ||
        !isfinite(t.pitch) || t.chosen >= HOTBAR_SLOTS ||
        !(t.daytime >= 0.0f && t.daytime < (float)SKY_MOON_DAYS))
        return false;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        if (!item_slot_ok(t.hotbar[k]))
            return false;
    if (n >= SAVE_INFO_SIZE_V8) {
        memcpy(t.hotbar_count, in + COUNT_AT, HOTBAR_SLOTS);
        memcpy(t.bag_count, in + COUNT_AT + HOTBAR_SLOTS, BAG_SLOTS);
        if (!counts_ok(t.hotbar, t.hotbar_count, HOTBAR_SLOTS) ||
            !counts_ok(t.bag, t.bag_count, BAG_SLOTS))
            return false;
    } else { /* saved before row 5-05: every filled slot a full stack */
        full_counts(t.hotbar, t.hotbar_count, HOTBAR_SLOTS);
        full_counts(t.bag, t.bag_count, BAG_SLOTS);
    }
    t.bed = 0; /* saved before row 5-10: no bed */
    t.bed_x = t.bed_y = t.bed_z = 0;
    if (n >= SAVE_INFO_SIZE_V9 && in[BED_AT] != 0) {
        if (in[BED_AT] > 1)
            return false;
        t.bed = 1;
        t.bed_x = (int32_t)get32(in + BED_AT + 1);
        t.bed_y = (int32_t)get32(in + BED_AT + 5);
        t.bed_z = (int32_t)get32(in + BED_AT + 9);
        if (t.bed_y < 0 || t.bed_y >= WORLD_HEIGHT)
            return false;
    }
    t.xp_level = t.xp_points = 0; /* saved before sto-: none */
    if (n >= SAVE_INFO_SIZE_V11) {
        t.xp_level = (uint16_t)(in[XP_AT] | in[XP_AT + 1] << 8);
        t.xp_points = (uint16_t)(in[XP_AT + 2] | in[XP_AT + 3] << 8);
        if (!xp_ok(t.xp_level, t.xp_points))
            return false;
    }
    t.diff = MECH_NORMAL; /* saved before MECH-1: NORMAL, every rule on */
    t.rules_off = 0;
    if (n >= SAVE_INFO_SIZE) {
        t.diff = in[MECH_AT];
        t.rules_off = in[MECH_AT + 1];
        if (t.diff >= MECH_DIFF_COUNT || t.rules_off > MECH_RULES_ALL)
            return false;
    }
    *info = t;
    return true;
}
