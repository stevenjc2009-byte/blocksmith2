#include "blocktex.h"
#include "blocktex_internal.h"
#include "item_more_tiles.h"
#include "test.h"
#include "test_build2.h"

/* Each group of spare tiles owns its range: the atlas draws a tile with the
 * first drawer whose range holds it (blocktex_spare_texel), so two groups
 * sharing a tile give one of them the other's picture. */

/* Every texel of tile t drawn by the atlas is the group's own drawer's. */
static int same_as(int t, uint32_t (*own)(int, int, int))
{
    int x, y, bad = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            bad += blocktex_spare_texel(t, x, y) != own(t, x, y);
    return bad;
}

static void ranges_apart(void)
{
    static const int k_range[][2] = {
        { TILE_IRON_SWORD, TILE_SWORDS_END }, { TILE_COCOA_SMALL, TILE_COCOA_MID + 1 },
        { TILE_MORE_FIRST, TILE_MORE_END }, { TILE_ARMOR_FIRST, TILE_ARMOR_END },
        { TILE_BOW_FIRST, TILE_BOW_END }, { TILE_FIRE_FIRST, TILE_FIRE_END },
        { TILE_PET_FIRST, TILE_PET_END }, { TILE_IM_FIRST, TILE_IM_END },
        { TILE_CIRC_FIRST, TILE_CIRC_END }, { TILE_RIFT, TILE_EMBERGLOW + 1 },
        { TILE_MELON_FIRST, TILE_MELON_END }, { TILE_VILL_FIRST, TILE_VILL_END },
        { TILE_REMOTE_SKIN_FIRST, TILE_REMOTE_SKIN_FIRST + 3 * TILE_REMOTE_SKINS },
        { TILE_BLOB_SHADOW, TILE_BLOB_SHADOW + 1 },
    };
    int n = (int)(sizeof k_range / sizeof k_range[0]), i, j, clash = 0;

    for (i = 0; i < n; i++) {
        CHECK_EQ_INT(k_range[i][0] >= TILE_SPARE_FIRST && k_range[i][1] <= TILE_SPARE_FIRST + 256, 1);
        for (j = i + 1; j < n; j++)
            clash += k_range[i][0] < k_range[j][1] && k_range[j][0] < k_range[i][1];
    }
    CHECK_EQ_INT(clash, 0);
}

void test_build2_tiles(void)
{
    int t, bad = 0;

    ranges_apart();
    for (t = TILE_ARMOR_FIRST; t < TILE_ARMOR_END; t++)
        bad += same_as(t, blocktex_armor_texel) != 0;
    CHECK_EQ_INT(bad, 0); /* the armor icons are armor, not v0.4.0 blocks */
    bad = 0;
    for (t = TILE_BOW_FIRST; t < TILE_BOW_END; t++)
        bad += same_as(t, blocktex_bow_texel) != 0;
    CHECK_EQ_INT(bad, 0);
    bad = 0;
    for (t = TILE_FIRE_FIRST; t < TILE_FIRE_END; t++)
        bad += same_as(t, blocktex_fire_texel) != 0;
    CHECK_EQ_INT(bad, 0);
}
