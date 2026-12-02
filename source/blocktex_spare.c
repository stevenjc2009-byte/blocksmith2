#include "blocktex_internal.h"

/* Row 9-02: a spare tile (blocktex.h): slate blue, a pale border and diagonal. */
static uint32_t spare_texel(int x, int y)
{
    if (x == 0 || y == 0 || x == BLOCKTEX_TILE - 1 || y == BLOCKTEX_TILE - 1 || x == y)
        return 0xA0B4D0FFu;
    return 0x46566EFFu;
}

uint32_t blocktex_spare_texel(int tile, int x, int y)
{
    if (tile >= TILE_IRON_SWORD && tile < TILE_SWORDS_END) /* row 9-08 */
        return blocktex_item_texel(tile, x, y);
    if (tile == TILE_COCOA_SMALL || tile == TILE_COCOA_MID) /* cocoa- */
        return blocktex_cocoa_texel(tile, x, y);
    if (tile >= TILE_PET_FIRST && tile < TILE_PET_END) /* pets- */
        return blocktex_pet_texel(tile, x, y);
    if (tile >= TILE_CIRC_FIRST && tile < TILE_CIRC_END) /* circ- */
        return blocktex_circ_texel(tile, x, y);
    if (tile >= TILE_RIFT && tile <= TILE_EMBERGLOW) /* und- */
        return blocktex_under_texel(tile, x, y);
    if (tile >= TILE_MELON_FIRST && tile < TILE_MELON_END) /* mel- */
        return blocktex_melon_texel(tile, x, y);
    if (tile >= TILE_VILL_FIRST && tile < TILE_VILL_END) /* vil- */
        return blocktex_vill_texel(tile, x, y);
    return spare_texel(x, y);
}
