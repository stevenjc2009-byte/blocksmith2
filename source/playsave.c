#include "playsave.h"

void playsave_gather(const PlayParts *pp, uint32_t seed, SaveInfo *info)
{
    int k;

    info->seed = seed;
    info->x = pp->player->x;
    info->y = pp->player->y;
    info->z = pp->player->z;
    info->yaw = pp->cam->yaw;
    info->pitch = pp->cam->pitch;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = (uint8_t)pp->hotbar->block[k];
    info->chosen = (uint8_t)pp->hotbar->chosen;
    info->daytime = *pp->daytime;
    info->weather = *pp->weather;
    info->rules = *pp->rules;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = (uint8_t)pp->bag->block[k];
    info->health = (uint8_t)pp->survival->health;
    info->food = (uint8_t)pp->survival->food;
    info->hunger = pp->survival->hunger;
    info->version = 0; /* not packed */
}

void playsave_restore(const PlayParts *pp, const SaveInfo *info)
{
    pp->player->x = info->x;
    pp->player->y = info->y;
    pp->player->z = info->z;
    pp->player->vy = 0.0f;
    pp->player->on_ground = false;
    pp->cam->yaw = info->yaw;
    pp->cam->pitch = info->pitch;
    camera_turn(pp->cam, 0.0f, 0.0f); /* keeps them in range */
    if (info->version >= 5)
        hotbar_set(pp->hotbar, info->hotbar, info->chosen);
    else
        hotbar_load(pp->hotbar, info->hotbar, info->chosen);
    bag_load(pp->bag, info->bag);
    *pp->daytime = info->daytime;
    *pp->weather = info->weather;
    survival_init(pp->survival, info->y);
    pp->survival->health = info->health;
    pp->survival->food = info->food;
    pp->survival->hunger = info->hunger;
}
