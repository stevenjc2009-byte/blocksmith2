#ifndef BREW_TILES_H
#define BREW_TILES_H
/* PLAY-8: the brewing stand's faces and the three potions' icons, spare
 * tiles of page 2 from +234 (clear of every other group, blocktex_spare.h;
 * world1: from +230 the 7th and 8th other players' skins painted over the
 * stand and the healing potion), drawn in code (blocktex_brew.c). Included
 * by blocktex_spare.h. */
#define TILE_BREW_FIRST (TILE_SPARE_FIRST + 234)
enum {
    TILE_BREW_TOP = TILE_BREW_FIRST,
    TILE_BREW_SIDE,
    TILE_BREW_BOTTOM,
    TILE_POTION_HEAL,
    TILE_POTION_SPEED,
    TILE_POTION_NIGHT,
    TILE_DARK_HEART, /* PLAY-10: the brute's drop (boss.h) */
    TILE_SPECK,      /* LIGHT-17: dust on top, embers below (specks.h) */
    TILE_BREW_END
};
_Static_assert(TILE_BREW_END <= TILE_SPARE_FIRST + 250, "the brewing tiles run off the spare page");
#endif
