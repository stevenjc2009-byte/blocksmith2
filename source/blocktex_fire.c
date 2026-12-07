#include "blocktex_internal.h"

/* PLAY-3: flint and steel's icon and the two flame pictures
 * (TILE_FIRE_FIRST ..), my own pixel art drawn in code. A letter is a
 * colour, a dot is clear (cut out). The flames stand upright, their base
 * along the bottom row. */

#define CLEAR 0x00000000u

static const char *const k_art[3][16] = {
    { /* flint and steel: the steel's ring at the top left, the flint at the bottom right */
        "................", "...sssss........", "..sdddds........", ".sd....ds.......", ".sd.....s.......",
        ".sd.....s.......", ".sd....ds.......", "..sddds.........", "...sss..........", ".........hh.....",
        "........hhgg....", ".......hggggg...", ".......gggggd...", "........gggdd...", ".........ddd....",
        "................" },
    { /* flames, the first */
        "................", "......y.........", ".....yy.....y...", ".....yo....yy...", "....yoo....yo...",
        "...yoor...yoo...", "...yorr..yoor...", "..yoorr..yorr...", "..yorrr.yoorr...", ".yoorrryyorrry..",
        ".yorrrrrorrrrry.", "yoorrrrrrrrrrroy", "yorrrrrrrrrrrroy", "yorrrrrrrrrrrrry", "yoorrrrrrrrrrooy",
        ".yyoooooooooooy." },
    { /* flames, the second: the tongues the other way */
        "................", ".........y......", "...y.....yy.....", "...yy....oy.....", "...oy....ooy....",
        "...ooy...rooy...", "...rooy..rroy...", "...rroy..rrooy..", "...rrooy.rrroy..", "..yrrrooyyrrroy.",
        ".yrrrrrorrrrroy.", "yoorrrrrrrrrrroy", "yorrrrrrrrrrrroy", "yrrrrrrrrrrrrroy", "yoorrrrrrrrrrooy",
        ".yooooooooooooy." },
};

/* The colours of a letter, r g b. */
static uint32_t colour(char c)
{
    switch (c) {
    case 's': return rgb(150, 150, 156); /* the steel */
    case 'd': return rgb(84, 84, 90);    /* its shade */
    case 'g': return rgb(104, 106, 112); /* flint grey */
    case 'h': return rgb(150, 152, 158); /* its lit edge */
    case 'y': return rgb(255, 226, 92);  /* the flames' yellow edge */
    case 'o': return rgb(250, 150, 34);  /* orange */
    case 'r': return rgb(214, 72, 18);   /* the red heart */
    default: return CLEAR;
    }
}

uint32_t blocktex_fire_texel(int tile, int x, int y)
{
    int t = tile - TILE_FIRE_FIRST;

    if (t < 0 || t >= 3 || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (t == 0 && k_art[t][y][x] == 'd' && y >= 9)
        return rgb(62, 64, 70); /* the flint's shade */
    return colour(k_art[t][y][x]);
}

/* Every row of every picture is 16 wide. */
int blocktex_fire_rows_ok(void)
{
    int t, y, x, ok = 1;

    for (t = 0; t < 3; t++)
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16 && k_art[t][y][x] != 0; x++)
                ;
            ok &= x == 16 && k_art[t][y][16] == 0;
        }
    return ok;
}
