#include "blocktex_internal.h"

/* The v0.4.0 item picks' icons (item_more_tiles.h), drawn in code, my own
 * pixel art in the existing icons' style: a dark outline, two or three
 * tones, a shine. Cut out: every texel is solid or clear. Each picture is a
 * palette (entries of a letter and six hex digits) and 16 rows, row 0 at the
 * top; '.' is clear. */

#define CLEAR 0x00000000u

typedef struct {
    const char *pal;
    const char px[16][17];
} ItemArt;

static int hex(char c)
{
    return c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0';
}

/* What letter ch is in pal: its colour, or clear if pal has no such entry. */
uint32_t blocktex_item_pal(const char *pal, char ch)
{
    const char *p;

    for (p = pal; *p != '\0'; p += 7)
        if (*p == ch)
            return rgb(hex(p[1]) * 16 + hex(p[2]), hex(p[3]) * 16 + hex(p[4]), hex(p[5]) * 16 + hex(p[6]));
    return CLEAR;
}

static const ItemArt k_art[TILE_IM_END - TILE_IM_FIRST] = {
    [TILE_GOLD_NUGGET - TILE_IM_FIRST] = { /* ITM-23: a small lump of gold */
      "o6a4a00ne8b820Nfff0a0",
      { "................",
        "................",
        "................",
        "................",
        "................",
        "......ooo.......",
        ".....oNnno......",
        "....oNnnnnoo....",
        "....onnnnnnno...",
        "....onnnnnnno...",
        ".....onnnnno....",
        "......ooooo.....",
        "................",
        "................",
        "................",
        "................" } },
};

uint32_t blocktex_item_more_texel(int tile, int x, int y)
{
    if (tile < TILE_IM_FIRST || tile >= TILE_IM_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (k_art[tile - TILE_IM_FIRST].pal == NULL)
        return CLEAR;
    return blocktex_item_pal(k_art[tile - TILE_IM_FIRST].pal, k_art[tile - TILE_IM_FIRST].px[y][x]);
}
