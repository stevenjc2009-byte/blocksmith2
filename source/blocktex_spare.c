#include "blocktex_internal.h"

/* Row 9-02: a spare tile (blocktex.h): slate blue, a pale border and diagonal. */
static uint32_t spare_texel(int x, int y)
{
    if (x == 0 || y == 0 || x == BLOCKTEX_TILE - 1 || y == BLOCKTEX_TILE - 1 || x == y)
        return 0xA0B4D0FFu;
    return 0x46566EFFu;
}

/* LIGHT-12: a black disc, the heart of it darker than its rim; nothing outside. */
static uint32_t blob_texel(int x, int y)
{
    int dx = 2 * x - (BLOCKTEX_TILE - 1), dy = 2 * y - (BLOCKTEX_TILE - 1), d2 = dx * dx + dy * dy;

    if (d2 <= 7 * 7)
        return BLOB_SHADOW_ALPHA_IN;
    if (d2 <= 13 * 13)
        return BLOB_SHADOW_ALPHA_OUT;
    return 0u;
}

uint32_t blocktex_spare_texel(int tile, int x, int y)
{
    if (tile == TILE_BLOB_SHADOW)
        return blob_texel(x, y);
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
    if (tile >= TILE_MORE_FIRST && tile < TILE_MORE_END) /* the v0.4.0 blocks */
        return blocktex_more_texel(tile, x, y);
    if (tile >= TILE_IM_FIRST && tile < TILE_IM_END) /* the v0.4.0 item picks */
        return blocktex_item_more_texel(tile, x, y);
    if (tile >= TILE_ARMOR_FIRST && tile < TILE_ARMOR_END) /* PLAY-1 */
        return blocktex_armor_texel(tile, x, y);
    if (tile >= TILE_BOW_FIRST && tile < TILE_BOW_END) /* PLAY-2 */
        return blocktex_bow_texel(tile, x, y);
    if (tile >= TILE_FIRE_FIRST && tile < TILE_FIRE_END) /* PLAY-3 */
        return blocktex_fire_texel(tile, x, y);
    if (tile >= TILE_CROP_FIRST && tile < TILE_CROP_END) /* PLAY-7 */
        return blocktex_crop_texel(tile, x, y);
    if (tile >= TILE_KIT_FIRST && tile < TILE_KIT_END) /* ITM-1 */
        return blocktex_kit_texel(tile, x, y);
    if (tile >= TILE_BUILD_FIRST && tile < TILE_BUILD_END) /* BUILD-5 */
        return blocktex_build_texel(tile, x, y);
    if (tile >= TILE_BREW_FIRST && tile < TILE_BREW_END) /* PLAY-8 */
        return blocktex_brew_texel(tile, x, y);
    if (tile >= TILE_W1_FIRST && tile < TILE_W1_END) /* WORLD-1 .. 5 */
        return blocktex_world1_texel(tile, x, y);
    if (tile >= TILE_DIM_FIRST && tile < TILE_DIM_END) /* DIM-17 */
        return blocktex_dim_texel(tile, x, y);
    return spare_texel(x, y);
}
