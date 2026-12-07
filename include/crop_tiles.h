#ifndef CROP_TILES_H
#define CROP_TILES_H
/* PLAY-7: the carrots' and potatoes' three stages, then the carrot, potato,
 * baked potato and bone meal icons: spare tiles of page 2 from
 * TILE_SPARE_FIRST + 23, straight after the fire's and before the cocoa
 * tiles, drawn in code (blocktex_crop.c). Included by blocktex_spare.h. */
#define TILE_CROP_FIRST (TILE_SPARE_FIRST + 23)
enum {
    TILE_CARROTS_0 = TILE_CROP_FIRST, /* young .. ripe: BLOCK_CARROTS .. BLOCK_CARROTS_RIPE */
    TILE_POTATOES_0 = TILE_CARROTS_0 + 3,
    TILE_CARROT = TILE_POTATOES_0 + 3,
    TILE_POTATO,
    TILE_BAKED_POTATO,
    TILE_BONE_MEAL,
    TILE_CROP_END
};
_Static_assert(TILE_CROP_FIRST >= TILE_FIRE_END && TILE_CROP_END <= TILE_COCOA_SMALL,
               "the crops' tiles run into the fire's or the cocoa's");
#endif
