#ifndef ITEM_MORE_TILES_H
#define ITEM_MORE_TILES_H
/* The v0.4.0 item picks' icons (item_more.h): spare tiles of page 2 from
 * TILE_SPARE_FIRST + 88, drawn in code (blocktex_item_more.c and
 * blocktex_item_more2.c). Included by blocktex_spare.h. The room is up to
 * TILE_CIRC_FIRST (the circ- group's tiles start there). */
#define TILE_IM_FIRST (TILE_SPARE_FIRST + 88)
enum {
    TILE_GOLD_NUGGET = TILE_IM_FIRST, /* ITM-23 */
    TILE_FEATHER,                     /* ITM-22 */
    TILE_EGG,                         /* ITM-10 */
    TILE_GOLDEN_APPLE,                /* ITM-7 */
    TILE_COOKIE,                      /* ITM-9 */
    TILE_RAW_SALMON,                  /* ITM-12 */
    TILE_COOKED_SALMON,
    TILE_PUFFERFISH,
    TILE_MILK_BUCKET,                 /* ITM-6 */
    TILE_CLOCK,                       /* ITM-3 */
    TILE_IRON_AXE,                    /* ITM-13: nine in a row, as item.h's ids */
    TILE_GOLD_AXE, TILE_DIAMOND_AXE,
    TILE_IRON_SHOVEL, TILE_GOLD_SHOVEL, TILE_DIAMOND_SHOVEL,
    TILE_IRON_HOE, TILE_GOLD_HOE, TILE_DIAMOND_HOE,
    TILE_ZOOM_LENS,                   /* ITM-14 */
    TILE_GLASS_BOTTLE,                /* ITM-20 */
    TILE_WATER_BOTTLE,
    TILE_IM_END
};
_Static_assert(TILE_IM_END <= TILE_SPARE_FIRST + 120, "the item picks' tiles run into the circ- group's");
#endif
