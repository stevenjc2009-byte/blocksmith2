#include <stdbool.h>

#include "blocktex_internal.h"

/* PLAY-7: the carrots' and potatoes' three stages and the carrot, potato,
 * baked potato and bone meal icons (TILE_CROP_FIRST ..), my own pixel art
 * drawn in code. A crop is four sprouts in a row, taller each stage, the
 * ripe one's roots showing at the bottom (orange carrots, tan potatoes).
 * An icon is letters: a letter is a colour, a dot is clear (cut out). */

#define CLEAR 0x00000000u

static const char *const k_art[4][16] = {
    { /* a carrot, lying corner to corner, its leaves at the top right */
        "................", "............g.g.", "...........gGg..", "............gGg.", "..........oog...",
        ".........ooOo...", "........ooOoo...", ".......ooOoo....", "......oOooo.....", ".....ooOoo......",
        "....oOooo.......", "...oOoo.........", "..ooo...........", "..o.............", "................",
        "................" },
    { /* a potato: a lumpy tan oval, its eyes darker */
        "................", "................", "................", ".....ttttt......", "...ttTTttttt....",
        "..ttTTttettt....", "..tTtttttttte...", ".ttttettttttt...", ".tttttttteittt..", ".ttittttttttte..",
        "..tttttettttte..", "..ettttttttte...", "...eetttttee....", ".....eeeee......", "................",
        "................" },
    { /* a baked potato: golden brown, split along the top */
        "................", "................", "................", ".....bbbbb......", "...bbyyyybbb....",
        "..bbyywwyyybb...", "..byywwwwyyyb...", ".bbyyywwyyybbb..", ".bbbyyyyyybbbb..", ".bbbbbbbbbbbbbd.",
        "..bbbbbbbbbbbd..", "..dbbbbbbbbbd...", "...ddbbbbbdd....", ".....ddddd......", "................",
        "................" },
    { /* bone meal: a little heap of white powder */
        "................", "................", "................", "................", "................",
        "................", "................", ".......w........", "......wWw.......", ".....wWwww..w...",
        "....wwwWwwwwWw..", "...wWwwwwWwwww..", "..wwwwWwwwwwWww.", "..sssssssssssss.", "................",
        "................" },
};

/* The colours of a letter. */
static uint32_t colour(char c)
{
    switch (c) {
    case 'g': return rgb(70, 150, 44);   /* a carrot's leaves */
    case 'G': return rgb(46, 110, 30);
    case 'o': return rgb(236, 128, 30);  /* carrot orange */
    case 'O': return rgb(196, 92, 18);   /* its rings */
    case 't': return rgb(204, 164, 96);  /* potato tan */
    case 'T': return rgb(228, 196, 130); /* its lit side */
    case 'e': return rgb(150, 112, 58);  /* its shade and eyes */
    case 'i': return rgb(124, 90, 46);
    case 'b': return rgb(176, 112, 44);  /* baked brown */
    case 'd': return rgb(120, 72, 28);
    case 'y': return rgb(238, 204, 108); /* the split's golden inside */
    case 'w': return rgb(244, 242, 232); /* bone meal */
    case 'W': return rgb(214, 210, 196);
    case 's': return rgb(170, 166, 152);
    default: return CLEAR;
    }
}

/* Stage (0 .. 2) of a crop of four sprouts; potatoes darker-leaved than carrots. */
static uint32_t crop(bool potato, int stage, int x, int y)
{
    static const int k_at[4] = { 2, 6, 10, 13 };
    int h = 5 + 4 * stage, top = 16 - h, k;

    for (k = 0; k < 4; k++) {
        int c = k_at[k] + (k & 1 ? 0 : stage == 2), dx = x - c;

        if (stage == 2 && y >= 13 && dx >= -1 && dx <= (potato ? 1 : 0)) { /* the ripe roots */
            if (potato)
                return (x + y) & 1 ? rgb(204, 164, 96) : rgb(160, 120, 64);
            return y == 15 && dx < 0 ? CLEAR : rgb(236, 128, 30);
        }
        if (y < top + (k & 1)) /* the two inner sprouts a pixel shorter */
            continue;
        if (dx == 0)
            return potato ? rgb(52, 110, 34) : rgb(70, 150, 44);
        if ((dx == -1 || dx == 1) && (y - top + k + (dx > 0)) % 3 == 0) /* leaves off the stem */
            return potato ? rgb(40, 92, 28) : rgb(92, 172, 56);
    }
    return CLEAR;
}

uint32_t blocktex_crop_texel(int tile, int x, int y)
{
    int t = tile - TILE_CROP_FIRST;

    if (tile < TILE_CROP_FIRST || tile >= TILE_CROP_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (t < 6)
        return crop(t >= 3, t % 3, x, y);
    return colour(k_art[t - 6][y][x]);
}

/* Every row of every icon is 16 wide. */
int blocktex_crop_rows_ok(void)
{
    int t, y, x, ok = 1;

    for (t = 0; t < 4; t++)
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16 && k_art[t][y][x] != 0; x++)
                ;
            ok &= x == 16 && k_art[t][y][16] == 0;
        }
    return ok;
}
