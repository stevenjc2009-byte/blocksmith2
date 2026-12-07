#ifndef FIRE_TILES_H
#define FIRE_TILES_H
/* PLAY-3: flint and steel's icon and the two flame pictures (fire.h), spare
 * tiles of page 2 from TILE_SPARE_FIRST + 20, straight after the bow's and
 * before the cocoa's (+ 40), drawn in code (blocktex_fire.c). Included by
 * blocktex_spare.h. */
#define TILE_FIRE_FIRST (TILE_SPARE_FIRST + 20)
enum {
    TILE_FLINT_STEEL = TILE_FIRE_FIRST,
    TILE_FLAME_A, /* the flames flicker between these two */
    TILE_FLAME_B,
    TILE_FIRE_END
};
_Static_assert(TILE_FIRE_FIRST >= TILE_BOW_END && TILE_FIRE_END <= TILE_COCOA_SMALL,
               "the fire's tiles run into the bow's or the cocoa's");
#endif
