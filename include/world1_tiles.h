#ifndef WORLD1_TILES_H
#define WORLD1_TILES_H
/* The opt/world1 picks' (WORLD-1 .. 5) item icons, spare tiles of page 2
 * from +180, between the melon group's and the village group's (free:
 * blocktex_spare.h), drawn in code (blocktex_world1.c). Included by
 * blocktex_spare.h. */
#define TILE_W1_FIRST (TILE_SPARE_FIRST + 180)
enum {
    TILE_SNOWBALL = TILE_W1_FIRST, /* WORLD-3 (snow.h): held, and in flight */
    TILE_SADDLE,        /* WORLD-5 (wild.h) */
    TILE_RAW_RABBIT,
    TILE_COOKED_RABBIT,
    TILE_W1_END
};
_Static_assert(TILE_W1_FIRST >= TILE_MELON_END && TILE_W1_END <= TILE_VILL_FIRST,
               "the world1 tiles keep to the free run between the melon and village groups");
#endif
