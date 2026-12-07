#include "potion.h"

#include "item.h"

/* PLAY-8: potions (potion.h). */

static PotionFx s_live;

PotionFx *potion_live(void)
{
    return &s_live;
}

void potion_clear(PotionFx *fx)
{
    fx->speed = fx->night = 0.0f;
}

bool potion_is(int id)
{
    return id == ITEM_POTION_HEAL || id == ITEM_POTION_SPEED || id == ITEM_POTION_NIGHT;
}

int potion_brew(int ingredient)
{
    switch (ingredient) {
    case ITEM_MELON_SLICE: return ITEM_POTION_HEAL;
    case BLOCK_SUGAR_CANE: return ITEM_POTION_SPEED;
    case ITEM_CARROT:      return ITEM_POTION_NIGHT;
    default:               return BLOCK_AIR;
    }
}

bool potion_drink(PotionFx *fx, Survival *s, Hotbar *hb, const GameRules *r)
{
    int id = hotbar_block(hb);
    bool survival = r->mode == GAMEMODE_SURVIVAL;

    if (!potion_is(id))
        return false;
    if (survival && survival_dead(s))
        return true;
    if (id == ITEM_POTION_HEAL && survival)
        s->health = s->health + POTION_HEAL_HALF < SURVIVAL_MAX ? s->health + POTION_HEAL_HALF : SURVIVAL_MAX;
    else if (id == ITEM_POTION_SPEED)
        fx->speed = POTION_SECONDS;
    else if (id == ITEM_POTION_NIGHT)
        fx->night = POTION_SECONDS;
    if (survival) { /* the glass is left */
        hotbar_take(hb);
        if (hb->count[hb->chosen] <= 0) {
            hb->block[hb->chosen] = ITEM_GLASS_BOTTLE;
            hb->count[hb->chosen] = 1;
        }
    }
    return true;
}

void potion_step(PotionFx *fx, float dt)
{
    fx->speed = fx->speed > dt ? fx->speed - dt : 0.0f;
    fx->night = fx->night > dt ? fx->night - dt : 0.0f;
}

float potion_speed(const PotionFx *fx)
{
    return fx->speed > 0.0f ? POTION_SPEED_X : 1.0f;
}

float potion_night(const PotionFx *fx)
{
    return fx->night >= POTION_NIGHT_FADE_S ? 1.0f : fx->night > 0.0f ? fx->night / POTION_NIGHT_FADE_S : 0.0f;
}
