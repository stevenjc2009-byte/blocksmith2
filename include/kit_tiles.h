#ifndef KIT_TILES_H
#define KIT_TILES_H
/* ITM-1: the shears' icon, a spare tile of page 2 straight after the crops'
 * (crop_tiles.h) and before the cocoa tiles, drawn in code (blocktex_kit.c).
 * Included by blocktex_spare.h. */
#define TILE_KIT_FIRST TILE_CROP_END
enum {
    TILE_SHEARS = TILE_KIT_FIRST,
    TILE_KIT_END
};
_Static_assert(TILE_KIT_END <= TILE_COCOA_SMALL, "the kit's tiles run into the cocoa's");
#endif
