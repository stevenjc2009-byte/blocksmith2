#include "blocktex_internal.h"
#include "item_art.h"

/* The v0.4.0 item picks' icons (item_more_tiles.h), drawn in code, my own
 * pixel art in the existing icons' style: a dark outline, two or three
 * tones, a shine. Cut out: every texel is solid or clear. The pictures are
 * item_art.h's, in three files for the 400-line rule. */

#define CLEAR 0x00000000u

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

uint32_t blocktex_item_more_texel(int tile, int x, int y)
{
    const ItemArt *a;

    if (tile < TILE_IM_FIRST || tile >= TILE_IM_END || x < 0 || x > 15 || y < 0 || y > 15)
        return CLEAR;
    if (tile >= TILE_IRON_AXE && tile <= TILE_DIAMOND_HOE) /* ITM-13: the metal tools, drawn as the older ones */
        return blocktex_tool_texel((tile - TILE_IRON_AXE) / 3, 2 + (tile - TILE_IRON_AXE) % 3, x, y);
    a = item_art_a(tile);
    if (a == NULL)
        a = item_art_b(tile);
    if (a == NULL)
        a = item_art_c(tile);
    return a == NULL ? CLEAR : blocktex_item_pal(a->pal, a->px[y][x]);
}
