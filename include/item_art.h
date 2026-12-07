#ifndef ITEM_ART_H
#define ITEM_ART_H

#include <stddef.h>

/* The v0.4.0 item picks' icons (item_more_tiles.h) as pictures: a palette
 * (entries of a letter and six hex digits) and 16 rows, row 0 at the top,
 * '.' (or any letter the palette lacks) clear. One table per file
 * (blocktex_item_a.c, _b.c, _c.c); each gives the picture of a tile it
 * draws, NULL for the others. */
typedef struct {
    const char *pal;
    const char px[16][17];
} ItemArt;

const ItemArt *item_art_a(int tile);
const ItemArt *item_art_b(int tile);
const ItemArt *item_art_c(int tile);

#endif
