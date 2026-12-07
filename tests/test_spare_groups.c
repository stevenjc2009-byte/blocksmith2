#include "blocktex.h"
#include "blocktex_internal.h"
#include "test.h"
#include "test_v040.h"

/* The spare tiles of page 2 are cut into groups, each drawn by its own
 * function. Two groups on the same tiles means one of them draws the other's
 * pictures (the first range blocktex_spare_texel tests wins), so no two may
 * share a tile, and each group's tiles must come out of blocktex_spare_texel
 * as its own function draws them. */
typedef struct { int first, end; uint32_t (*draw)(int, int, int); } SpareGroup;

static const SpareGroup k_groups[] = {
    { TILE_IRON_SWORD, TILE_SWORDS_END, blocktex_item_texel },
    { TILE_COCOA_SMALL, TILE_COCOA_MID + 1, blocktex_cocoa_texel },
    { TILE_MORE_FIRST, TILE_MORE_END, blocktex_more_texel },
    { TILE_ARMOR_FIRST, TILE_ARMOR_END, blocktex_armor_texel },
    { TILE_BOW_FIRST, TILE_BOW_END, blocktex_bow_texel },
    { TILE_FIRE_FIRST, TILE_FIRE_END, blocktex_fire_texel },
    { TILE_CROP_FIRST, TILE_CROP_END, blocktex_crop_texel },
    { TILE_KIT_FIRST, TILE_KIT_END, blocktex_kit_texel }, /* ITM-1 */
    { TILE_PET_FIRST, TILE_PET_END, blocktex_pet_texel },
    { TILE_IM_FIRST, TILE_IM_END, blocktex_item_more_texel },
    { TILE_CIRC_FIRST, TILE_CIRC_END, blocktex_circ_texel },
    { TILE_RIFT, TILE_EMBERGLOW + 1, blocktex_under_texel },
    { TILE_MELON_FIRST, TILE_MELON_END, blocktex_melon_texel },
    { TILE_VILL_FIRST, TILE_VILL_END, blocktex_vill_texel },
    { TILE_BREW_FIRST, TILE_BREW_END, blocktex_brew_texel }, /* PLAY-8 */
    { TILE_W1_FIRST, TILE_W1_END, blocktex_world1_texel }, /* WORLD-1 .. 5 */
    { TILE_BUILD_FIRST, TILE_BUILD_END, blocktex_build_texel }, /* BUILD-5 */
    /* world1: the other players' skins, painted when they come, not by
     * blocktex (NULL); the brewing tiles once sat on their last four. */
    { TILE_REMOTE_SKIN_FIRST, TILE_REMOTE_SKIN_FIRST + 3 * TILE_REMOTE_SKINS, NULL },
    { TILE_BLOB_SHADOW, TILE_BLOB_SHADOW + 1, NULL }, /* LIGHT-12 */
};
#define GROUPS ((int)(sizeof k_groups / sizeof k_groups[0]))

void test_spare_groups(void)
{
    int i, j, t, x, y, overlaps = 0, wrong = 0;

    for (i = 0; i < GROUPS; i++) {
        CHECK_EQ_INT(k_groups[i].first < k_groups[i].end, 1);
        CHECK_EQ_INT(k_groups[i].first >= TILE_SPARE_FIRST && k_groups[i].end <= TILE_SPARE_END, 1);
        for (j = i + 1; j < GROUPS; j++)
            if (k_groups[i].first < k_groups[j].end && k_groups[j].first < k_groups[i].end) {
                overlaps++;
                printf("  spare groups %d (%d..%d) and %d (%d..%d) share tiles\n", i, k_groups[i].first - TILE_SPARE_FIRST,
                       k_groups[i].end - TILE_SPARE_FIRST, j, k_groups[j].first - TILE_SPARE_FIRST,
                       k_groups[j].end - TILE_SPARE_FIRST);
            }
    }
    CHECK_EQ_INT(overlaps, 0);
    for (i = 0; i < GROUPS; i++) /* every tile of every group comes out as its own function draws it */
        for (t = k_groups[i].draw ? k_groups[i].first : k_groups[i].end; t < k_groups[i].end; t++)
            for (y = 0; y < BLOCKTEX_TILE; y += 3)
                for (x = 0; x < BLOCKTEX_TILE; x += 3)
                    wrong += blocktex_spare_texel(t, x, y) != k_groups[i].draw(t, x, y);
    CHECK_EQ_INT(wrong, 0);
    CHECK_EQ_INT(blocktex_spare_texel(TILE_ARMOR_FIRST, 7, 7), blocktex_armor_texel(TILE_ARMOR_FIRST, 7, 7));
    CHECK_EQ_INT(blocktex_spare_texel(TILE_FLINT_STEEL, 7, 7), blocktex_fire_texel(TILE_FLINT_STEEL, 7, 7));
}
