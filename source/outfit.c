#include "outfit.h"

#include <stddef.h>

#include "save.h"

/* The look's choices (outfit.h), row 7-09. Each list's order is kept in
 * settings.dat: add at the ends only. */

_Static_assert(OUTFIT_PARTS == SAVE_OUTFIT_PARTS, "settings.dat keeps a byte for each part");

static const uint32_t k_skin[] = { 0xF3D3BDu, 0xE4B896u, 0xC69070u, 0xAD7A55u,
                                   0x8D5A3Bu, 0x6A4027u, 0x4A2C1Au };
static const uint32_t k_hair[] = { 0x1F1A17u, 0x4A3020u, 0x7A5230u, 0xB07A40u, 0xE0C070u,
                                   0xA0401Cu, 0x9A9A9Au, 0xEDEDEDu, 0x3060C0u, 0xC040A0u };
static const uint32_t k_eyes[] = { 0x3050C0u, 0x5A3A20u, 0x3A8040u, 0x708090u, 0x202020u,
                                   0x8A40B0u };
static const uint32_t k_shirt[] = { 0x2A9A9Au, 0xC03030u, 0xE07820u, 0xE0C030u, 0x40A040u,
                                    0x3050C0u, 0x7040B0u, 0xD060A0u, 0xE8E8E8u, 0x303030u };
static const uint32_t k_trousers[] = { 0x3040A0u, 0x202838u, 0x303030u, 0x707070u,
                                       0x6A4A2Au, 0xB8A070u, 0x3A6A30u, 0xA03030u };
static const uint32_t k_shoes[] = { 0x505050u, 0x202020u, 0x6A4020u, 0xE8E8E8u, 0xB03030u,
                                    0x3050C0u };

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* Each part's list (the style's: none, its count SKIN_STYLES) and the
 * choice out of the box, which gives skin_default. */
static const struct {
    const uint32_t *list;
    int count;
    uint8_t first;
    const char *name;
} k_part[OUTFIT_PARTS] = {
    [OUTFIT_SKIN] = { k_skin, N(k_skin), 2, "SKIN" },
    [OUTFIT_HAIR] = { k_hair, N(k_hair), 1, "HAIR" },
    [OUTFIT_STYLE] = { NULL, SKIN_STYLES, SKIN_STYLE_SHORT, "STYLE" },
    [OUTFIT_EYES] = { k_eyes, N(k_eyes), 0, "EYES" },
    [OUTFIT_SHIRT] = { k_shirt, N(k_shirt), 0, "SHIRT" },
    [OUTFIT_TROUSERS] = { k_trousers, N(k_trousers), 0, "TROUSERS" },
    [OUTFIT_SHOES] = { k_shoes, N(k_shoes), 0, "SHOES" },
};

void outfit_default(uint8_t choice[OUTFIT_PARTS])
{
    int p;

    for (p = 0; p < OUTFIT_PARTS; p++)
        choice[p] = k_part[p].first;
}

int outfit_count(int part)
{
    return part >= 0 && part < OUTFIT_PARTS ? k_part[part].count : 0;
}

bool outfit_valid(const uint8_t choice[OUTFIT_PARTS])
{
    int p;

    for (p = 0; p < OUTFIT_PARTS; p++)
        if (choice[p] >= k_part[p].count)
            return false;
    return true;
}

void outfit_step(uint8_t choice[OUTFIT_PARTS], int part, int by)
{
    int n = outfit_count(part), c;

    if (n == 0)
        return;
    c = choice[part] < n ? choice[part] : 0;
    c = ((c + by) % n + n) % n;
    choice[part] = (uint8_t)c;
}

/* Part's choice, or its default when out of range. */
static int pick(const uint8_t choice[OUTFIT_PARTS], int part)
{
    return choice[part] < k_part[part].count ? choice[part] : k_part[part].first;
}

uint32_t outfit_colour(const uint8_t choice[OUTFIT_PARTS], int part)
{
    if (part == OUTFIT_STYLE)
        part = OUTFIT_HAIR;
    if (part < 0 || part >= OUTFIT_PARTS)
        return 0;
    return k_part[part].list[pick(choice, part)];
}

void outfit_look(const uint8_t choice[OUTFIT_PARTS], SkinLook *look)
{
    look->skin = outfit_colour(choice, OUTFIT_SKIN);
    look->hair = outfit_colour(choice, OUTFIT_HAIR);
    look->eyes = outfit_colour(choice, OUTFIT_EYES);
    look->shirt = outfit_colour(choice, OUTFIT_SHIRT);
    look->trousers = outfit_colour(choice, OUTFIT_TROUSERS);
    look->shoes = outfit_colour(choice, OUTFIT_SHOES);
    look->style = pick(choice, OUTFIT_STYLE);
}

const char *outfit_part_name(int part)
{
    return part >= 0 && part < OUTFIT_PARTS ? k_part[part].name : "";
}

const char *outfit_style_name(int style)
{
    static const char *const NAMES[SKIN_STYLES] = { "SHORT", "LONG", "BUZZ", "FRINGE", "BALD" };

    return style >= 0 && style < SKIN_STYLES ? NAMES[style] : "";
}
