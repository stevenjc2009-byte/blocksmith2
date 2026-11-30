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

uint32_t blocktex_animal_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_PIG_FACE:  return pig_face(x, y);
    case TILE_PIG_SNOUT: return pig_snout(x, y);
    case TILE_PIG_LEG:   return pig_leg(x, y);
    default:             return pig_skin(x, y);
    }
}
