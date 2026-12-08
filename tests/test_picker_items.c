#include <string.h>

#include "bag.h"
#include "block.h"
#include "enchant.h"
#include "hotbar.h"
#include "item.h"
#include "picker.h"
#include "tool.h"
#include "test.h"

/* Row 9-06: the creative picker lists every item, plain, after the blocks. */

typedef struct {
    int lo, hi; /* ids lo .. hi - 1 */
} Range;

/* item.h's enchanted ranges: never in the picker. */
static const Range k_ench[] = {
    { ITEM_ENCH, ITEM_ENCH_END },
    { ITEM_SILK, ITEM_SILK_END },
    { ITEM_IRON_ENCH, ITEM_IRON_ENCH_END },
    { ITEM_SWORD_ENCH, ITEM_SWORD_ENCH_END },
    { ITEM_SWORD_ENCH2, ITEM_SWORD_ENCH2_END }, /* row 9-08: iron, gold, diamond */
    { ITEM_FORTUNE, ITEM_SWORD_ENCH3_END },     /* PLAY-9: Fortune, Knockback, Looting */
};
#define ENCH_RANGES ((int)(sizeof k_ench / sizeof k_ench[0]))

static bool is_ench(int id)
{
    int r;

    for (r = 0; r < ENCH_RANGES; r++)
        if (id >= k_ench[r].lo && id < k_ench[r].hi)
            return true;
    return false;
}

/* Where id is in the list, -1 if not there; how many times it is there. */
static int times(int id, int *first)
{
    int i, n = 0;

    *first = -1;
    for (i = 0; i < picker_count(); i++)
        if (picker_block(i) == id) {
            *first = n++ ? *first : i;
        }
    return n;
}

static void test_items_listed(void)
{
    int id, i, n, first, ench = 0, plain = 0, blocks = 0, last_block = -1;

    for (id = ITEM_FIRST; id < ITEM_END; id++) {
        n = times(id, &first);
        if (is_ench(id)) { /* an enchanted id anywhere: wrong */
            ench++;
            CHECK_EQ_INT(n, 0);
        } else { /* every other item exactly once, no hidden ids */
            plain++;
            CHECK_EQ_INT(n, 1);
        }
    }
    CHECK_EQ_INT(ench, 3 * 3 * 3 * ITEM_TOOL_BASES + 3 * ITEM_TOOL_BASES + 9 + 1 + 12 + 3 * 2 * 3 +
                       (3 * ITEM_TOOL_BASES + 1) * 3 + 5 * 2 * 3); /* PLAY-9 */
    CHECK_EQ_INT(picker_item_count(), plain);
    CHECK_EQ_INT(plain > 40, 1);
    /* Blocks first, then items, in item.h's order; nothing else in the list. */
    for (i = 0; i < picker_count(); i++) {
        id = picker_block(i);
        if (id < BLOCK_COUNT) {
            blocks++;
            last_block = i;
            CHECK_EQ_INT(id > BLOCK_AIR && last_block == blocks - 1, 1);
        } else {
            CHECK_EQ_INT(item_is(id) && !is_ench(id) && ench_kind(id) == ENCH_NONE, 1);
            CHECK_EQ_INT(i == last_block + 1 || id > picker_block(i - 1), 1);
        }
    }
    CHECK_EQ_INT(blocks + plain, picker_count());
    CHECK_EQ_INT(picker_block(picker_count()), BLOCK_AIR);
    /* Named ones: tools, swords, food, dyes, ink, buckets, the rod, upgraded tools. */
    CHECK_EQ_INT(times(ITEM_WOOD_PICKAXE, &first) == 1 && times(ITEM_STONE_SWORD, &first) == 1 &&
                     times(ITEM_IRON_PICKAXE, &first) == 1 && times(ITEM_APPLE, &first) == 1 &&
                     times(ITEM_INK_SAC, &first) == 1 && times(ITEM_DYE_WHITE + 15, &first) == 1 &&
                     times(ITEM_LAVA_BUCKET, &first) == 1 && times(ITEM_FISHING_ROD, &first) == 1 &&
                     times(ITEM_TOOL_UP2 + ITEM_TOOL_BASES - 1, &first) == 1, 1);
    CHECK_EQ_INT(times(ITEM_ENCH, &first) + times(ITEM_SILK, &first) + times(ITEM_IRON_SILK, &first) +
                     times(ITEM_SWORD_ENCH_END - 1, &first), 0);
}

/* Tap list entry i in a creative picker with the chosen slot 3. */
static void pick(int i, Hotbar *hb)
{
    Picker pk;
    int s = i % PICKER_PER_PAGE;

    picker_init(&pk);
    pk.open = true;
    pk.page = i / PICKER_PER_PAGE;
    hb->chosen = 3;
    CHECK_EQ_INT(picker_touch(&pk, hb, BAG_X0 + (s % BAG_COLS) * HOTBAR_PITCH + HOTBAR_PITCH / 2,
                              BAG_Y0 + (s / BAG_COLS) * HOTBAR_PITCH + HOTBAR_PITCH / 2), 1);
}

static void test_items_pick(void)
{
    Hotbar hb;
    int id, i, first, pages;

    /* Every page is reachable and every listed item can be tapped into a slot. */
    pages = picker_pages();
    CHECK_EQ_INT(pages, (picker_count() + PICKER_PER_PAGE - 1) / PICKER_PER_PAGE);
    for (id = ITEM_FIRST; id < ITEM_END; id++) {
        if (is_ench(id))
            continue;
        times(id, &first);
        hotbar_init(&hb);
        pick(first, &hb);
        CHECK_EQ_INT(hb.block[3], id);
        /* a tool: a new one, its uses; anything else one */
        CHECK_EQ_INT(hb.count[3], tool_is(id) ? tool_uses(id) : 1);
        CHECK_EQ_INT(hb.count[3] >= 1 && hb.count[3] <= item_count_max(id), 1);
    }
    for (i = 0; i < 3; i++) { /* a block still gets one */
        hotbar_init(&hb);
        pick(i, &hb);
        CHECK_EQ_INT(hb.block[3] == picker_block(i) && hb.count[3] == 1, 1);
    }
    CHECK_EQ_INT(picker_stack(ITEM_STONE_PICKAXE), tool_uses(ITEM_STONE_PICKAXE));
    CHECK_EQ_INT(picker_stack(ITEM_WOOD_SWORD), tool_uses(ITEM_WOOD_SWORD));
    CHECK_EQ_INT(picker_stack(ITEM_APPLE) == 1 && picker_stack(ITEM_STICK) == 1, 1);
    CHECK_EQ_INT(picker_stack(ITEM_BUCKET) == 1 && picker_stack(ITEM_LAVA_BUCKET) == 1, 1);
    /* The last page holds the last item, and past its end is nothing. */
    hotbar_init(&hb);
    pick(picker_count() - 1, &hb);
    CHECK_EQ_INT(hb.block[3], ITEM_EMBER_WHEAT); /* DIM-17: ember wheat (WORLD-5: cooked rabbit (WORLD-3: the snowball, PLAY-10: the dark heart, before it PLAY-8: the last item there is, the potions after PLAY-9's enchanted ids (once the melon slice; the item picks come after))) */
}

void test_picker_items(void)
{
    test_items_listed();
    test_items_pick();
}
