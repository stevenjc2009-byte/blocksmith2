#include "blocktex_internal.h"

/* vil- group: the emerald, a villager's skin, face and hair, and the pale
 * cloth of its outfit (tinted per job where it is drawn,
 * creature_mesh_vill.c): the spare tiles TILE_EMERALD .. TILE_VILL_CLOTH,
 * drawn in code, my own pixel art. Only the emerald is cut out (every
 * texel solid or clear). */

#define CLEAR 0x00000000u

/* The emerald: o outline, W its glint, L light, g green, G shade, d deep.
 * A tall cut gem, lit from the top left. */
static const char k_gem[16][17] = {
    "................",
    "......oooo......",
    ".....oWLLgo.....",
    "....oWLgggGo....",
    "...oLLggggGGo...",
    "...oLgggggGGo...",
    "..oLggggggGGdo..",
    "..oLgggggGGGdo..",
    "..oLggggGGGddo..",
    "..oLgggGGGdddo..",
    "...oggGGGdddo...",
    "...oggGGddddo...",
    "....ogGdddo.....",
    ".....oGddo......",
    "......oooo......",
    "................",
};

static uint32_t gem_texel(int x, int y)
{
    switch (k_gem[y][x]) {
    case 'o': return rgb(16, 64, 36);
    case 'W': return rgb(226, 255, 234);
    case 'L': return rgb(120, 232, 150);
    case 'g': return rgb(44, 194, 92);
    case 'G': return rgb(30, 152, 70);
    case 'd': return rgb(20, 108, 52);
    default: return CLEAR;
    }
}

/* Skin: a warm tan, a little different texel to texel. */
static uint32_t skin(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 71u), 6);

    return rgb(196 + d, 146 + d, 108 + d);
}

/* Hair: dark brown, strands running down. */
static uint32_t hair(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, 0u, 73u), 14) + wobble(hash3((uint32_t)x, (uint32_t)y, 79u), 4);

    return rgb(84 + d, 56 + d, 34 + d / 2);
}

/* The face: hair across the top, two brows, eyes with green irises, rosy
 * cheeks and a small mouth (the nose is a box of its own). */
static uint32_t face(int x, int y)
{
    int ax = x < 8 ? x : 15 - x; /* texels from the side */
    int cx = x < 8 ? 7 - x : x - 8; /* texels from the middle */

    if (y <= 2 || (y == 3 && ax <= 1))
        return hair(x, y);
    if (y == 5 && ax >= 3 && ax <= 5) /* brows */
        return rgb(70, 44, 28);
    if (y >= 7 && y <= 8 && ax >= 3 && ax <= 5) /* eyes: white, the iris inside */
        return ax == 5 ? rgb(40, 120, 60) : ax == 4 ? rgb(24, 40, 30) : rgb(240, 240, 236);
    if (y == 10 && ax >= 2 && ax <= 3)
        return rgb(214, 128, 110); /* cheeks */
    if (y == 12 && cx <= 2)
        return rgb(120, 62, 52); /* mouth */
    return skin(x, y);
}

/* The cloth: pale, a faint weave and a darker hem, so the job's tint shows. */
static uint32_t cloth(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 83u), 5);
    int weave = ((x + y) & 1) ? 6 : 0;
    int hem = (y >= 14) ? -40 : 0;

    return rgb(226 + d - weave + hem, 226 + d - weave + hem, 226 + d - weave + hem);
}

/* Emerald ore: stone with five small green clumps, lit on their upper left, as
 * lapis ore's blue ones are (blocktex_dye.c). */
static uint32_t emerald_ore(int x, int y)
{
    int k, d = wobble(hash3((uint32_t)x, (uint32_t)y, 89), 10);

    for (k = 0; k < 5; k++) {
        uint32_t h = hash3((uint32_t)k, 87, 67);
        int dx = x - (2 + (int)(h % 12)), dy = y - (2 + (int)((h >> 8) % 12));

        if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 && (dx == 0 || dy == 0 || (h >> 16) % 3 == 0))
            return dx + dy < 0 ? rgb(110 + d, 236 + d, 150 + d) : rgb(24 + d, 150 + d, 64 + d);
    }
    return blocktex_ore_stone(x, y);
}

uint32_t blocktex_vill_texel(int tile, int x, int y)
{
    if (x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    switch (tile) {
    case TILE_EMERALD: return gem_texel(x, y);
    case TILE_VILL_SKIN: return skin(x, y);
    case TILE_VILL_FACE: return face(x, y);
    case TILE_VILL_HAIR: return hair(x, y);
    case TILE_VILL_CLOTH: return cloth(x, y);
    case TILE_EMERALD_ORE: return emerald_ore(x, y);
    default: return CLEAR;
    }
}
