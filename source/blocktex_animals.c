#include "blocktex_internal.h"

/* The animals' tiles (row 6-01), drawn in code like the rest, wholly
 * solid. Each covers one face of one of an animal's boxes
 * (creature_mesh.c), stretched to it. */

/* Pig skin: pale pink, a little uneven, with a few faint darker patches. */
static uint32_t pig_skin(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 601), 6);
    int patch = wobble(hash3((uint32_t)(x / 3), (uint32_t)(y / 3), 602), 5) < -3;

    if (patch)
        d -= 14;
    return rgb(238 + d, 166 + d, 164 + d);
}

/* The pig's face: skin, with two eyes on row 5-6, each a white texel on
 * the outside (columns 3 and 12) and a black one inside it (4 and 11), so
 * the two mirror each other. */
static uint32_t pig_face(int x, int y)
{
    if (y == 5 || y == 6) {
        if (x == 4 || x == 11)
            return rgb(28, 22, 26);
        if (x == 3 || x == 12)
            return rgb(244, 240, 236);
    }
    return pig_skin(x, y);
}

/* The snout: a lighter pink, a darker rim one texel round its edge, and
 * two nostrils (columns 4-5 and 10-11, rows 6-9). */
static uint32_t pig_snout(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 603), 4);

    if (y >= 6 && y <= 9 && (x == 4 || x == 5 || x == 10 || x == 11))
        return rgb(150 + d, 82 + d, 92 + d);
    if (x == 0 || y == 0 || x == 15 || y == 15)
        return rgb(222 + d, 140 + d, 142 + d);
    return rgb(248 + d, 182 + d, 180 + d);
}

/* A leg: skin, with a dark brown hoof over the bottom four rows. */
static uint32_t pig_leg(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 604), 5);

    if (y >= 12)
        return rgb(104 + d, 70 + d, 62 + d);
    return pig_skin(x, y);
}

/* Row 6-01f. Cow hide: dark brown, a little uneven, with big white
 * patches where a coarse hash says so. */
static uint32_t cow_skin(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 611), 6);
    int patch = wobble(hash3((uint32_t)((x + 1) / 5), (uint32_t)((y + 2) / 5), 612), 8) > 3;

    if (patch)
        return rgb(232 + d, 228 + d, 220 + d);
    return rgb(92 + d, 62 + d, 42 + d);
}

/* The cow's face: brown, a white blaze down the middle (columns 6-9),
 * eyes on rows 5-6 as the pig's (white outside at 3 and 12, black inside
 * at 4 and 11), a pale muzzle over the bottom four rows with two dark
 * nostrils. */
static uint32_t cow_face(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 613), 5);

    if (y == 5 || y == 6) {
        if (x == 4 || x == 11)
            return rgb(24, 20, 22);
        if (x == 3 || x == 12)
            return rgb(244, 240, 236);
    }
    if (y >= 12) {
        if (y == 13 && (x == 5 || x == 10))
            return rgb(60 + d, 44 + d, 40 + d);
        return rgb(206 + d, 178 + d, 160 + d);
    }
    if (x >= 6 && x <= 9)
        return rgb(232 + d, 228 + d, 220 + d);
    return rgb(92 + d, 62 + d, 42 + d);
}

/* A cow's leg: hide, with a dark grey hoof over the bottom three rows. */
static uint32_t cow_leg(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 614), 5);

    if (y >= 13)
        return rgb(58 + d, 54 + d, 52 + d);
    return cow_skin(x, y);
}

/* A horn: pale cream, a little darker at its tip (the top four rows). */
static uint32_t cow_horn(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 615), 5);

    if (y < 4)
        return rgb(170 + d, 156 + d, 128 + d);
    return rgb(226 + d, 216 + d, 186 + d);
}

/* Row 6-01g's sheep. Wool: off-white, in small curls (a shadow on the
 * lower right of each 3x3 cell, a little uneven). */
static uint32_t sheep_wool(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 621), 6);
    int cx = (x + (y / 3) % 2) % 3, cy = y % 3;

    if (cx == 2 && cy == 2)
        return rgb(184 + d, 178 + d, 166 + d);
    if (cx == 2 || cy == 2)
        return rgb(208 + d, 202 + d, 190 + d);
    return rgb(234 + d / 2, 230 + d / 2, 220 + d);
}

/* The face: pale tan skin under a fringe of wool (the top three rows),
 * eyes as on the pig and cow, a pink nose low in the middle. */
static uint32_t sheep_face(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 622), 5);

    if (y < 3)
        return sheep_wool(x, y);
    if (y == 6 || y == 7) {
        if (x == 4 || x == 11)
            return rgb(24, 20, 22);
        if (x == 3 || x == 12)
            return rgb(244, 240, 236);
    }
    if ((y == 11 || y == 12) && (x == 7 || x == 8))
        return rgb(200 + d, 120 + d, 124 + d);
    return rgb(206 + d, 186 + d, 160 + d);
}

/* A leg: wool at the top (where it meets the body), tan skin, a dark
 * hoof at the bottom. */
static uint32_t sheep_leg(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 623), 5);

    if (y < 5)
        return sheep_wool(x, y);
    if (y >= 13)
        return rgb(64 + d, 58 + d, 54 + d);
    return rgb(196 + d, 176 + d, 150 + d);
}

/* Row 6-01h's chicken. Feathers: white, faint grey feather edges in rows
 * offset like scales. */
static uint32_t chicken_feather(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 631), 5);

    if (y % 4 == 3 && (x + (y / 4) * 2) % 4 != 0)
        return rgb(206 + d, 204 + d, 198 + d);
    return rgb(242 + d / 2, 240 + d / 2, 234 + d / 2);
}

/* The face: white, a red comb in the top two rows' middle, eyes. */
static uint32_t chicken_face(int x, int y)
{
    if (y < 2 && x >= 5 && x <= 10)
        return rgb(206, 36, 32);
    if (y == 6 || y == 7) {
        if (x == 4 || x == 11)
            return rgb(24, 20, 22);
        if (x == 3 || x == 12)
            return rgb(200, 196, 190);
    }
    return chicken_feather(x, y);
}

/* The beak (and legs): yellow-orange, darker in the bottom rows. */
static uint32_t chicken_beak(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 632), 6);

    if (y >= 12)
        return rgb(204 + d, 134 + d, 30 + d);
    return rgb(240 + d / 2, 178 + d, 46 + d);
}

/* The wattle: red. */
static uint32_t chicken_wattle(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 633), 8);

    return rgb(196 + d, 30 + d, 30 + d);
}

uint32_t blocktex_animal_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_COW_SKIN:  return cow_skin(x, y); /* row 6-01f */
    case TILE_COW_FACE:  return cow_face(x, y);
    case TILE_COW_LEG:   return cow_leg(x, y);
    case TILE_COW_HORN:  return cow_horn(x, y);
    case TILE_SHEEP_WOOL: return sheep_wool(x, y); /* row 6-01g */
    case TILE_SHEEP_FACE: return sheep_face(x, y);
    case TILE_SHEEP_LEG:  return sheep_leg(x, y);
    case TILE_CHICKEN_FEATHER: return chicken_feather(x, y); /* row 6-01h */
    case TILE_CHICKEN_FACE:    return chicken_face(x, y);
    case TILE_CHICKEN_BEAK:    return chicken_beak(x, y);
    case TILE_CHICKEN_WATTLE:  return chicken_wattle(x, y);
    case TILE_PIG_FACE:  return pig_face(x, y);
    case TILE_PIG_SNOUT: return pig_snout(x, y);
    case TILE_PIG_LEG:   return pig_leg(x, y);
    default:             return pig_skin(x, y);
    }
}
