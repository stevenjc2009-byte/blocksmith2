#include "armor.h"

#include "item.h"

/* PLAY-1: armor (armor.h). */

/* Defence points: [kind][place], Minecraft's. */
static const int k_points[ARMOR_KINDS][ARMOR_PLACES] = {
    { 1, 3, 2, 1 }, /* leather */
    { 2, 6, 5, 2 }, /* iron */
    { 3, 8, 6, 3 }, /* diamond */
};

static Armor s_live;

bool armor_is(int id)
{
    return id >= ITEM_ARMOR && id < ITEM_ARMOR_END;
}

int armor_place(int id)
{
    return armor_is(id) ? (id - ITEM_ARMOR) % ARMOR_PLACES : -1;
}

int armor_kind(int id)
{
    return armor_is(id) ? (id - ITEM_ARMOR) / ARMOR_PLACES : -1;
}

int armor_item(int kind, int place)
{
    return ITEM_ARMOR + kind * ARMOR_PLACES + place;
}

int armor_points(int id)
{
    return armor_is(id) ? k_points[armor_kind(id)][armor_place(id)] : 0;
}

void armor_init(Armor *a)
{
    int p;

    for (p = 0; p < ARMOR_PLACES; p++)
        a->worn[p] = 0;
}

int armor_total(const Armor *a)
{
    int p, n = 0;

    for (p = 0; p < ARMOR_PLACES; p++)
        n += armor_points(a->worn[p]);
    return n;
}

int armor_reduce(const Armor *a, int damage)
{
    int left;

    if (damage <= 0)
        return 0;
    left = (damage * (100 - ARMOR_POINT_PCT * armor_total(a)) + 50) / 100;
    if (left < 1)
        left = 1;
    return left < damage ? left : damage;
}

bool armor_wear(Armor *a, Hotbar *hb, const GameRules *r)
{
    int id = hotbar_block(hb), place = armor_place(id);

    if (place < 0)
        return false;
    if (r->mode != GAMEMODE_SURVIVAL)
        return true; /* nothing to wear it for; not placed either */
    hb->block[hb->chosen] = a->worn[place] != 0 ? a->worn[place] : 0;
    hb->count[hb->chosen] = a->worn[place] != 0 ? 1 : 0;
    a->worn[place] = id;
    return true;
}

void armor_spill(Armor *a, Dropped *d, const GameRules *r, float x, float y, float z)
{
    int p;

    if (r->mode != GAMEMODE_SURVIVAL || r->death != DEATH_NORMAL)
        return;
    for (p = 0; p < ARMOR_PLACES; p++)
        if (a->worn[p] != 0) {
            dropped_pop(d, x, y, z, a->worn[p], 1);
            a->worn[p] = 0;
        }
}

Armor *armor_live(void)
{
    return &s_live;
}

int armor_hit(int damage)
{
    return armor_reduce(&s_live, damage);
}
