#include "playsave.h"

#include "block.h"
#include "mech_rules.h"

/* How many slot s holds once loaded: none when empty (water cannot be
 * held, so a saved water slot loads empty), one in a creative world
 * (it never runs out), else what was saved, or a full stack for a slot
 * the load filled that was saved empty (a torch or sand added to a world
 * from before rows 3-03 and 4-01). */
static int loaded_count(int block, int saved, const GameRules *r)
{
    if (block == BLOCK_AIR)
        return 0;
    if (r->mode == GAMEMODE_CREATIVE)
        return 1;
    return saved > 0 ? saved : STACK_MAX;
}

void playsave_gather(const PlayParts *pp, uint32_t seed, SaveInfo *info)
{
    Hotbar hb = *pp->hotbar;
    Bag bag = *pp->bag;
    int k;

    if (pp->craft)
        craft_fold(pp->craft, &hb, &bag);

    info->seed = seed;
    info->x = pp->player->x;
    info->y = pp->player->y;
    info->z = pp->player->z;
    info->yaw = pp->cam->yaw;
    info->pitch = pp->cam->pitch;
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar[k] = (uint16_t)hb.block[k]; /* overnight 11-30: items past 255 */
    for (k = 0; k < HOTBAR_SLOTS; k++)
        info->hotbar_count[k] = (uint8_t)hb.count[k];
    info->chosen = (uint8_t)pp->hotbar->chosen;
    info->daytime = *pp->daytime;
    info->weather = *pp->weather;
    info->rules = *pp->rules;
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag[k] = (uint16_t)bag.block[k];
    for (k = 0; k < BAG_SLOTS; k++)
        info->bag_count[k] = (uint8_t)bag.count[k];
    info->health = (uint8_t)pp->survival->health;
    info->food = (uint8_t)pp->survival->food;
    info->hunger = pp->survival->hunger;
    info->bed = pp->survival->bed ? 1 : 0; /* row 5-10 */
    info->bed_x = pp->survival->bed ? pp->survival->bed_x : 0;
    info->bed_y = pp->survival->bed ? pp->survival->bed_y : 0;
    info->bed_z = pp->survival->bed ? pp->survival->bed_z : 0;
    info->xp_level = (uint16_t)pp->survival->xp_level; /* sto- */
    info->xp_points = (uint16_t)pp->survival->xp_points;
    info->diff = (uint8_t)mech_diff(); /* MECH-1/27 */
    info->rules_off = (uint8_t)mech_rules_off();
    info->version = 0; /* not packed */
}

void playsave_restore(const PlayParts *pp, const SaveInfo *info)
{
    int k;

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
    for (k = 0; k < HOTBAR_SLOTS; k++)
        pp->hotbar->count[k] =
            loaded_count(pp->hotbar->block[k], info->hotbar_count[k], &info->rules);
    for (k = 0; k < BAG_SLOTS; k++)
        pp->bag->count[k] = loaded_count(pp->bag->block[k], info->bag_count[k], &info->rules);
    *pp->daytime = info->daytime;
    *pp->weather = info->weather;
    survival_init(pp->survival, info->y);
    pp->survival->health = info->health;
    pp->survival->food = info->food;
    pp->survival->hunger = info->hunger;
    pp->survival->bed = info->bed != 0;
    pp->survival->bed_x = info->bed_x;
    pp->survival->bed_y = info->bed_y;
    pp->survival->bed_z = info->bed_z;
    pp->survival->xp_level = info->xp_level; /* sto- */
    pp->survival->xp_points = info->xp_points;
    mech_set_diff((MechDiff)info->diff); /* MECH-1/27 */
    mech_set_rules_off(info->rules_off);
}
