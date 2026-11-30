#include "blocktex_internal.h"

/* The monsters' tiles (row 6-02), drawn in code like the animals', wholly
 * solid. Each covers one face of one of a monster's boxes
 * (creature_mesh.c), stretched to it. Two monsters of this game's own: the
 * ghoul, tall and grey-green in a dark torn tunic, and the crawler, a low
 * six-legged thing with a dark purple shell and a cluster of red eyes. */

/* Ghoul skin: grey-green, mottled with darker blotches. */
static uint32_t ghoul_skin(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 641), 7);
    int blotch = wobble(hash3((uint32_t)(x / 3), (uint32_t)(y / 2), 642), 6) < -3;

    if (blotch)
        d -= 18;
    return rgb(112 + d, 134 + d, 106 + d);
}

/* The ghoul's face: skin, two pale yellow eyes three texels wide on rows
 * 5-6 (columns 3-5 and 10-12), a dark mouth on rows 11-12 (columns 4-11)
 * with a jagged row of pale teeth along its top. */
static uint32_t ghoul_face(int x, int y)
{
    if ((y == 5 || y == 6) && ((x >= 3 && x <= 5) || (x >= 10 && x <= 12)))
        return (x == 4 || x == 11) && y == 6 ? rgb(255, 250, 190) : rgb(236, 226, 120);
    if ((y == 11 || y == 12) && x >= 4 && x <= 11) {
        if (y == 11 && x % 2 == 0)
            return rgb(196, 190, 168);
        return rgb(38, 24, 26);
    }
    return ghoul_skin(x, y);
}

/* The tunic: a dark grey-brown cloth, a little uneven, with a few rips
 * (where a coarse hash says so) showing the skin through it. */
static uint32_t ghoul_cloth(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 643), 5);
    int rip = wobble(hash3((uint32_t)(x / 2), (uint32_t)(y / 3), 644), 8) > 6;

    if (rip)
        return ghoul_skin(x, y);
    if (y % 5 == 4)
        d -= 10; /* the weave's darker rows */
    return rgb(66 + d, 58 + d, 56 + d);
}

/* Crawler shell: dark purple-black plates, a lighter sheen along each
 * plate's top row (every fourth row), a little uneven. */
static uint32_t crawler_shell(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 651), 5);

    if (y % 4 == 0)
        return rgb(92 + d, 66 + d, 112 + d);
    return rgb(46 + d, 32 + d, 58 + d);
}

/* The crawler's face: shell, two big red eyes (2 by 2 at columns 4-5 and
 * 10-11, rows 5-6), each with a bright texel, and four small ones round
 * them (columns 2, 7, 8 and 13). */
static uint32_t crawler_face(int x, int y)
{
    if ((y == 5 || y == 6) && (x == 4 || x == 5 || x == 10 || x == 11))
        return (x == 5 || x == 10) && y == 5 ? rgb(255, 110, 100) : rgb(216, 28, 36);
    if ((y == 3 && (x == 7 || x == 8)) || (y == 8 && (x == 2 || x == 13)))
        return rgb(196, 24, 32);
    return crawler_shell(x, y);
}

/* A crawler's leg: very dark, a lighter purple joint band on rows 7-8. */
static uint32_t crawler_leg(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 652), 4);

    if (y == 7 || y == 8)
        return rgb(104 + d, 74 + d, 122 + d);
    return rgb(34 + d, 24 + d, 42 + d);
}

uint32_t blocktex_monster_texel(int tile, int x, int y)
{
    switch (tile) {
    case TILE_GHOUL_FACE:    return ghoul_face(x, y);
    case TILE_GHOUL_CLOTH:   return ghoul_cloth(x, y);
    case TILE_CRAWLER_SHELL: return crawler_shell(x, y);
    case TILE_CRAWLER_FACE:  return crawler_face(x, y);
    case TILE_CRAWLER_LEG:   return crawler_leg(x, y);
    default:                 return ghoul_skin(x, y);
    }
}
