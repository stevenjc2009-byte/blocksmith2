#ifndef DIM_TILES_H
#define DIM_TILES_H
/* DIM-17's item icons: spare tiles of page 2 from +186, after the world1
 * group's and before the village group's, drawn in code (blocktex_dim.c).
 * Included by blocktex_spare.h. */
#define TILE_DIM_FIRST (TILE_SPARE_FIRST + 186)
enum {
    TILE_EMBER_SEEDS = TILE_DIM_FIRST, /* DIM-17 (dim_crop.h) */
    TILE_EMBER_WHEAT,
    TILE_DIM_END
};
_Static_assert(TILE_DIM_FIRST >= TILE_W1_END && TILE_DIM_END <= TILE_VILL_FIRST,
               "the dimension tiles keep to the free run between the world1 and village groups");
#endif
