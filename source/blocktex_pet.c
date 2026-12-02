#include "blocktex_internal.h"

/* pets- group: the bone, the wolf's and the cat's fur and faces, the grey
 * collar (tinted per dye where it is drawn, creature_mesh_pet.c) and the
 * little hearts and smoke the taming throws (particles_pet()): the spare
 * tiles TILE_BONE .. TILE_PET_FX, drawn in code, my own pixel art. Only
 * the bone is cut out (every texel solid or clear). */

#define CLEAR 0x00000000u

/* The bone: o outline, w bone, W its lit edge, s shade. Slanted, a knob
 * at each end. */
static const char k_bone[16][17] = {
    "................",
    "................",
    "............oo..",
    "..........ooWWo.",
    ".........oWwwwo.",
    "........oWwwwo..",
    ".......owwwso...",
    "......owwwso....",
    ".....owwwso.....",
    "....owwwso......",
    "...owwwso.......",
    ".oowwwso........",
    ".oWwwso.........",
    ".owwsoo.........",
    "..ooo...........",
    "................",
};

static uint32_t bone_texel(int x, int y)
{
    switch (k_bone[y][x]) {
    case 'o': return rgb(88, 84, 72);
    case 'w': return rgb(232, 228, 210);
    case 'W': return rgb(252, 250, 240);
    case 's': return rgb(190, 184, 164);
    default: return CLEAR;
    }
}

/* Fur: base grey a little different texel to texel, darker on the back rows. */
static uint32_t wolf_fur(int x, int y, int tile)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, (uint32_t)tile * 17u + 3u), 10);
    int base = 164 - (y < 3 ? 22 : 0);

    return rgb(base + d, base + d, base + 6 + d);
}

static uint32_t wolf_face(int x, int y)
{
    int ax = x < 8 ? x : 15 - x; /* texels from the side */
    int cx = x < 8 ? 7 - x : x - 8; /* texels from the middle */

    if (y >= 5 && y <= 6 && ax >= 2 && ax <= 4) /* eyes: amber, the pupil inside */
        return ax == 4 ? rgb(30, 24, 20) : rgb(214, 170, 60);
    if (y >= 8 && y <= 9 && cx <= 1)
        return rgb(26, 24, 26); /* nose */
    if (y == 12 && cx <= 3)
        return rgb(70, 60, 60); /* mouth */
    if (y >= 8 && y <= 14 && cx <= 3) /* the pale snout */
        return rgb(214 + wobble(hash3((uint32_t)x, (uint32_t)y, 7u), 6), 208, 200);
    return wolf_fur(x, y, 1);
}

/* A cat's fur: ginger with dark stripes four texels apart down the back. */
static uint32_t cat_fur(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 41u), 8);
    int stripe = (x + (y >> 2)) % 4 == 0;

    return stripe ? rgb(150 + d, 80 + d, 30) : rgb(214 + d, 140 + d, 64);
}

static uint32_t cat_face(int x, int y)
{
    int ax = x < 8 ? x : 15 - x;
    int cx = x < 8 ? 7 - x : x - 8;

    if (y >= 5 && y <= 6 && ax >= 2 && ax <= 4) /* eyes: green, the pupil inside */
        return ax == 4 ? rgb(24, 22, 20) : rgb(110, 190, 70);
    if (y == 9 && cx <= 1) /* pink nose */
        return rgb(230, 130, 140);
    if (y >= 10 && y <= 13 && cx <= 3) /* pale muzzle */
        return rgb(240, 226, 204);
    if ((y == 9 || y == 11) && cx >= 5) /* whiskers */
        return rgb(248, 240, 224);
    if (y <= 1 && cx <= 1)
        return rgb(140, 74, 28);
    return cat_fur(x, y);
}

/* The collar: pale grey, a faint weave, so dye_tint() shows the colour. */
static uint32_t collar_texel(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 53u), 4);
    int band = (y == 0 || y == 15) ? -26 : 0;

    return rgb(226 + d + band, 226 + d + band, 226 + d + band);
}

/* The taming's bits: the top half (rows 0..7) a warm red, a heart's;
 * the bottom half (rows 8..15) smoke grey. Every 4 x 4 piece is solid. */
static uint32_t fx_texel(int x, int y)
{
    int d = wobble(hash3((uint32_t)x, (uint32_t)y, 61u), 12);

    if (y < 8)
        return ((x + y) & 3) == 0 ? rgb(255, 120, 130) : rgb(214 + d, 36 + d / 2, 52 + d / 2);
    return rgb(150 + d, 150 + d, 154 + d);
}

uint32_t blocktex_pet_texel(int tile, int x, int y)
{
    if (x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    switch (tile) {
    case TILE_BONE: return bone_texel(x, y);
    case TILE_WOLF_FUR: return wolf_fur(x, y, 0);
    case TILE_WOLF_FACE: return wolf_face(x, y);
    case TILE_CAT_FUR: return cat_fur(x, y);
    case TILE_CAT_FACE: return cat_face(x, y);
    case TILE_COLLAR: return collar_texel(x, y);
    case TILE_PET_FX: return fx_texel(x, y);
    default: return CLEAR;
    }
}
