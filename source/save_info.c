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
 * rule, the bag, health and food. Moved out of save.c whole (400-line rule, row 5-01). */

#define INFO_VERSION 6u /* world.dat, with health and food (row 5-04) */
#define BAG_AT (48 + HOTBAR_SLOTS) /* the bag's first byte */
#define LIFE_AT (BAG_AT + BAG_SLOTS) /* health, food, the hunger clock */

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
    seal_as(out, SAVE_INFO_SIZE, "BS2W", INFO_VERSION);
}

bool save_info_unpack(const uint8_t *in, size_t n, SaveInfo *info)
{
    SaveInfo t;
    int k;

    if (!(n == SAVE_INFO_SIZE && sealed_as(in, n, "BS2W", INFO_VERSION)) &&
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
    memcpy(t.hotbar, in + 32, HOTBAR_SLOTS);
    t.chosen = in[32 + HOTBAR_SLOTS];
    t.daytime = n == SAVE_INFO_SIZE_V1 ? SKY_NEW_WORLD : get_float(in + 33 + HOTBAR_SLOTS);
    weather_init(&t.weather, t.seed);
    if (n == SAVE_INFO_SIZE || n == SAVE_INFO_SIZE_V5 || n == SAVE_INFO_SIZE_V4 ||
        n == SAVE_INFO_SIZE_V3) {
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
    if (n == SAVE_INFO_SIZE || n == SAVE_INFO_SIZE_V5 || n == SAVE_INFO_SIZE_V4) {
        if (in[46 + HOTBAR_SLOTS] >= GAMEMODE_COUNT || in[47 + HOTBAR_SLOTS] >= DEATH_COUNT)
            return false;
        t.rules.mode = (GameMode)in[46 + HOTBAR_SLOTS];
        t.rules.death = (DeathRule)in[47 + HOTBAR_SLOTS];
        gamerules_settle(&t.rules);
    }
    memset(t.bag, BLOCK_AIR, sizeof t.bag); /* saved before row 5-02: empty */
    if (n == SAVE_INFO_SIZE || n == SAVE_INFO_SIZE_V5) {
        memcpy(t.bag, in + BAG_AT, BAG_SLOTS);
        for (k = 0; k < BAG_SLOTS; k++)
            if (!item_slot_ok(t.bag[k]))
                return false;
    }
    t.health = SURVIVAL_MAX; /* saved before row 5-04: full, the clock at 0 */
    t.food = SURVIVAL_MAX;
    t.hunger = 0.0f;
    if (n == SAVE_INFO_SIZE) {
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
    *info = t;
    return true;
}
