#include "item_more.h"

#include "blocktex.h"
#include "creature.h"
#include "crops.h"
#include "tool_more.h"

bool item_more_is(int id)
{
    return id >= ITEM_GOLD_NUGGET && id < ITEM_END;
}

int item_more_tile(int id)
{
    switch (id) {
    case ITEM_GOLD_NUGGET: return TILE_GOLD_NUGGET; /* ITM-23 */
    case ITEM_FEATHER:     return TILE_FEATHER;     /* ITM-22 */
    case ITEM_EGG:         return TILE_EGG;         /* ITM-10 */
    case ITEM_GOLDEN_APPLE: return TILE_GOLDEN_APPLE; /* ITM-7 */
    case ITEM_COOKIE:       return TILE_COOKIE;       /* ITM-9 */
    case ITEM_RAW_SALMON:    return TILE_RAW_SALMON;    /* ITM-12 */
    case ITEM_COOKED_SALMON: return TILE_COOKED_SALMON;
    case ITEM_PUFFERFISH:    return TILE_PUFFERFISH;
    case ITEM_MILK_BUCKET:   return TILE_MILK_BUCKET;   /* ITM-6 */
    case ITEM_CLOCK:         return TILE_CLOCK;         /* ITM-3 */
    case ITEM_ZOOM_LENS:     return TILE_ZOOM_LENS;     /* ITM-14 */
    case ITEM_GLASS_BOTTLE:  return TILE_GLASS_BOTTLE;  /* ITM-20 */
    case ITEM_WATER_BOTTLE:  return TILE_WATER_BOTTLE;
    case ITEM_POTION_HEAL:   return TILE_POTION_HEAL;   /* PLAY-8 */
    case ITEM_POTION_SPEED:  return TILE_POTION_SPEED;
    case ITEM_POTION_NIGHT:  return TILE_POTION_NIGHT;
    case ITEM_DARK_HEART:    return TILE_DARK_HEART;    /* PLAY-10 */
    case ITEM_SNOWBALL:      return TILE_SNOWBALL;      /* WORLD-3 */
    case ITEM_SADDLE:        return TILE_SADDLE;        /* WORLD-5 */
    case ITEM_RAW_RABBIT:    return TILE_RAW_RABBIT;
    case ITEM_COOKED_RABBIT: return TILE_COOKED_RABBIT;
    default:               return crop_item_tile(id) >= 0 ? crop_item_tile(id) : tool_more_tile(id); /* PLAY-7; ITM-13; -1 for the rest */
    }
}

int item_more_food(int id)
{
    switch (id) {
    case ITEM_GOLDEN_APPLE: return ITEM_GOLDEN_APPLE_FOOD; /* ITM-7 */
    case ITEM_COOKIE:       return ITEM_COOKIE_FOOD;       /* ITM-9 */
    case ITEM_RAW_SALMON:    return ITEM_RAW_SALMON_FOOD;    /* ITM-12 */
    case ITEM_COOKED_SALMON: return ITEM_COOKED_SALMON_FOOD;
    case ITEM_PUFFERFISH:    return ITEM_PUFFERFISH_FOOD;
    case ITEM_RAW_RABBIT:    return ITEM_RAW_RABBIT_FOOD;    /* WORLD-5 */
    case ITEM_COOKED_RABBIT: return ITEM_COOKED_RABBIT_FOOD;
    case ITEM_MILK_BUCKET:   return ITEM_MILK_FOOD;      /* ITM-6 */
    case ITEM_WATER_BOTTLE:  return ITEM_WATER_BOTTLE_FOOD; /* ITM-20 */
    default:                return crop_item_food(id); /* PLAY-7; 0 for the rest */
    }
}

int item_more_heal(int id)
{
    return id == ITEM_GOLDEN_APPLE ? ITEM_GOLDEN_APPLE_HEAL : 0;
}

int item_more_drop(int kind, uint32_t roll, int *count)
{
    *count = 0;
    if (kind == CREATURE_CHICKEN) { /* ITM-10: an egg, half the time, not the meat's roll */
        *count = (int)(((roll * 0xC2B2AE3Du) >> 16) % 2u);
        return ITEM_EGG;
    }
    return BLOCK_AIR;
}

int item_more_fish(uint32_t pick)
{
    uint32_t k = pick % 20u;

    return k < 14u ? ITEM_RAW_FISH : k < 18u ? ITEM_RAW_SALMON : ITEM_PUFFERFISH; /* ITM-12 */
}

bool item_more_is_fish(int id)
{
    return id == ITEM_RAW_FISH || id == ITEM_RAW_SALMON || id == ITEM_PUFFERFISH;
}

int item_more_cook(int id)
{
    if (id == ITEM_RAW_RABBIT) /* WORLD-5 */
        return ITEM_COOKED_RABBIT;
    return id == ITEM_RAW_SALMON ? ITEM_COOKED_SALMON : crop_cook(id); /* ITM-12; PLAY-7: a baked potato */
}

int item_more_eaten(int id)
{
    if (id == ITEM_WATER_BOTTLE) /* ITM-20: the glass stays */
        return ITEM_GLASS_BOTTLE;
    return id == ITEM_MILK_BUCKET ? ITEM_BUCKET : BLOCK_AIR; /* ITM-6: the pail stays */
}
