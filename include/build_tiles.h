#ifndef BUILD_TILES_H
#define BUILD_TILES_H
/* The build picks' tiles (build_blk.h), spare tiles of page 2 from
 * TILE_SPARE_FIRST + 128, after the circ- group's and before the und-
 * group's (+ 160), drawn in code (blocktex_build.c). Included by
 * blocktex_spare.h. */
#define TILE_BUILD_FIRST (TILE_SPARE_FIRST + 128)
enum {
    TILE_PISTON_SIDE = TILE_BUILD_FIRST, /* BUILD-5: stone, its wooden front end at the top */
    TILE_PISTON_BACK,
    TILE_PISTON_FRONT, /* planks: the head's face, and a piston's front */
    TILE_STICKY_FRONT, /* the same with a green sticky middle */
    TILE_PISTON_INNER, /* a pushed-out piston's front: the arm's end in a dark hole */
    TILE_PISTON_ARM,   /* the head's arm and the plate's back and edges */
    TILE_HOPPER_TOP,   /* BUILD-6: an iron rim round a dark funnel */
    TILE_HOPPER_SIDE,  /* iron, narrowing to its spout */
    TILE_DROPPER_FRONT, /* cobble round a dark mouth */
    TILE_NOTE_SIDE,    /* planks with a dark grille */
    TILE_BANNER,       /* BUILD-4: white cloth, a pale border and stripes (tinted by its dye) */
    TILE_ITEM_FRAME,   /* a wooden rim round leather */
    TILE_BUILD_END
};
_Static_assert(TILE_BUILD_END <= TILE_SPARE_FIRST + 160, "the build tiles run into the und- group's");
#endif
