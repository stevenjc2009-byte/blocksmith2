#include "save.h"

#include <math.h>
#include <string.h>

#include "block.h"
#include "item.h"
#include "save_internal.h"
#include "sky.h"
#include "survival.h"

/* world.dat's packing (save.h): the seed, where the player stands and
 * looks, the hotbar, the time of day, the weather, the game mode and death
 * rule, the bag, health and food, the stack counts. Moved out of save.c whole (400-line rule, row 5-01). */

#define INFO_VERSION 9u /* world.dat, the bed to come back to (row 5-10) */
#define BAG_AT (48 + HOTBAR_SLOTS) /* the bag's first byte */
#define LIFE_AT (BAG_AT + BAG_SLOTS) /* health, food, the hunger clock */
#define COUNT_AT (LIFE_AT + 6) /* the hotbar's counts, then the bag's */
#define BED_AT (COUNT_AT + HOTBAR_SLOTS + BAG_SLOTS) /* the bed's flag, then x, y, z */

/* A slot byte of a version-v file as this game numbers it: before
 * version 8 the items were ITEM_FIRST_V7 up to ITEM_END_V7 (item.h), and
 * nothing past them was a slot's (255: refused). */
static uint8_t slot_id(uint8_t id, int v)
{
    if (v >= 8 || id < ITEM_FIRST_V7)
        return id;
    return id < ITEM_END_V7 ? (uint8_t)(id - ITEM_FIRST_V7 + ITEM_FIRST) : 255;
}

/* Every slot's count fits its block: 0 for an empty slot, 1 to
 * item_count_max() (STACK_MAX, or a tool's uses: row 5-08) for one that
 * holds something. */
static bool counts_ok(const uint8_t *block, const uint8_t *count, int n)
{
    int k;

    for (k = 0; k < n; k++)
        if (count[k] > item_count_max(block[k]) || (block[k] == BLOCK_AIR) != (count[k] == 0))
            return false;
    return true;
}

/* A full stack (or a new tool) in every slot that holds something, 0 in an
 * empty one. */
static void full_counts(const uint8_t *block, uint8_t *count, int n)
{
    int k;

    for (k = 0; k < n; k++)
        count[k] = block[k] == BLOCK_AIR ? 0 : (uint8_t)item_count_max(block[k]);
}

void save_info_pack(const SaveInfo *info, uint8_t out[SAVE_INFO_SIZE])
{
    put32(out + 8, info->seed);
    put_float(out + 12, info->x);
    put_float(out + 16, info->y);
    put_float(out + 20, info->z);
    put_float(out + 24, info->yaw);
    put_float(out + 28, info->pitch);
    memcpy(out + 32, info->hotbar, HOTBAR_SLOTS);
    out[32 + HOTBAR_SLOTS] = info->chosen;
    put_float(out + 33 + HOTBAR_SLOTS, info->daytime);
    out[37 + HOTBAR_SLOTS] = info->weather.raining ? 1 : 0;
    put_float(out + 38 + HOTBAR_SLOTS, info->weather.left);
    put32(out + 42 + HOTBAR_SLOTS, info->weather.rng);
    out[46 + HOTBAR_SLOTS] = (uint8_t)info->rules.mode;
    out[47 + HOTBAR_SLOTS] = (uint8_t)info->rules.death;
    memcpy(out + BAG_AT, info->bag, BAG_SLOTS);
    out[LIFE_AT] = info->health;
    out[LIFE_AT + 1] = info->food;
    put_float(out + LIFE_AT + 2, info->hunger);
    memcpy(out + COUNT_AT, info->hotbar_count, HOTBAR_SLOTS);
    memcpy(out + COUNT_AT + HOTBAR_SLOTS, info->bag_count, BAG_SLOTS);
    out[BED_AT] = info->bed;
    put32(out + BED_AT + 1, (uint32_t)info->bed_x);
    put32(out + BED_AT + 5, (uint32_t)info->bed_y);
    put32(out + BED_AT + 9, (uint32_t)info->bed_z);
    seal_as(out, SAVE_INFO_SIZE, "BS2W", INFO_VERSION);
}

bool save_info_unpack(const uint8_t *in, size_t n, SaveInfo *info)
{
    SaveInfo t;
    int k;

    if (!(n == SAVE_INFO_SIZE && sealed_as(in, n, "BS2W", INFO_VERSION)) &&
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
        t.hotbar[k] = slot_id(in[32 + k], t.version);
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
    memset(t.bag, BLOCK_AIR, sizeof t.bag); /* saved before row 5-02: empty */
    if (n >= SAVE_INFO_SIZE_V5) {
        for (k = 0; k < BAG_SLOTS; k++)
            t.bag[k] = slot_id(in[BAG_AT + k], t.version);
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
        !(t.daytime >= 0.0f && t.daytime < 1.0f))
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
    if (n == SAVE_INFO_SIZE && in[BED_AT] != 0) {
        if (in[BED_AT] > 1)
            return false;
        t.bed = 1;
        t.bed_x = (int32_t)get32(in + BED_AT + 1);
        t.bed_y = (int32_t)get32(in + BED_AT + 5);
        t.bed_z = (int32_t)get32(in + BED_AT + 9);
        if (t.bed_y < 0 || t.bed_y >= WORLD_HEIGHT)
            return false;
    }
    *info = t;
    return true;
}
