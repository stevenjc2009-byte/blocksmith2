#include "blocktex_internal.h"

/* PLAY-2: the bow, arrow, feather and flint item pictures, and the arrow's
 * flight picture (TILE_BOW_FIRST ..), my own pixel art drawn in code. A
 * letter is a colour, a dot is clear (cut out). The flight picture stands
 * upright: its tip at the top, which arrows_build() turns along the way. */

#define CLEAR 0x00000000u

static const char *const k_art[5][16] = {
    { /* the bow: its arc on the left, the string straight */
        "................", "......dww.......", "....dww..s......", "...dw.....s.....", "..dw......s.....",
        "..dw.......s....", ".dw........s....", ".dw........s....", ".dw........s....", ".dw........s....",
        "..dw.......s....", "..dw......s.....", "...dw.....s.....", "....dww..s......", "......dww.......",
        "................" },
    { /* the arrow: a flint tip at the top right, a feather at the bottom left */
        "................", "............g...", "...........gg...", "..........ggg...", ".........w......",
        "........w.......", ".......w........", "......w.........", ".....w..........", "....wf..........",
        "...wff..........", "..fff...........", "..ff............", "................", "................",
        "................" },
    { /* the feather */
        "................", ".............ee.", "...........eeff.", "..........eefff.", ".........eefff..",
        "........eefff...", ".......eefff....", "......eefff.....", ".....eefff......", "....eefff.......",
        "...eeff.........", "..eef...........", ".ee.............", "e...............", "................",
        "................" },
    { /* the flint */
        "................", "................", "................", "................", ".......hh.......",
        "......hhgg......", ".....hhgggg.....", "....hhgggggg....", "...hhggggggdd...", "...hgggggggdd...",
        "...ggggggggd....", "....gggggdd.....", ".....ggddd......", "......ddd.......", "................",
        "................" },
    { /* the arrow in flight */
        ".......gg.......", "......gggg......", ".......gg.......", ".......ww.......", ".......ww.......",
        ".......ww.......", ".......ww.......", ".......ww.......", ".......ww.......", ".......ww.......",
        ".......ww.......", ".......ww.......", ".......ww.......", "......fwwf......", ".....ff..ff.....",
        "......f..f......" },
};

/* The colours of a letter, r g b. */
static uint32_t colour(char c)
{
    switch (c) {
    case 'd': return rgb(70, 44, 22);    /* the bow's dark wood */
    case 'w': return rgb(150, 100, 58);  /* wood */
    case 's': return rgb(224, 224, 218); /* string */
    case 'g': return rgb(104, 106, 112); /* flint grey */
    case 'h': return rgb(150, 152, 158); /* its lit edge */
    case 'f': return rgb(238, 238, 236); /* feather white */
    case 'e': return rgb(168, 170, 176); /* its quill */
    default: return CLEAR;
    }
}

uint32_t blocktex_bow_texel(int tile, int x, int y)
{
    int t = tile - TILE_BOW_FIRST;
    char c;

    if (t < 0 || t >= 5 || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    c = k_art[t][y][x];
    if (t == 3 && c == 'd')
        return rgb(62, 64, 70); /* the flint's shade */
    return colour(c);
}

/* Every row of every picture is 16 wide. */
int blocktex_bow_rows_ok(void)
{
    int t, y, x, ok = 1;

    for (t = 0; t < 5; t++)
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16 && k_art[t][y][x] != 0; x++)
                ;
            ok &= x == 16 && k_art[t][y][16] == 0;
        }
    return ok;
}
