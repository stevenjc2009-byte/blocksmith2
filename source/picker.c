#include "picker.h"

#include "block.h"
#include "font.h"
#include "enchant.h"
#include "item.h"
#include "tool.h"
#include "saveui.h"
#include "settings.h"

#include <stdio.h>

void picker_init(Picker *pk)
{
    pk->open = false;
    pk->page = 0;
}

/* Row 9-06: an item the picker lists: every one but the enchanted ids
 * (the enchant.h kinds: ITEM_ENCH, ITEM_SILK, the iron pickaxe's and the
 * swords'), which an enchanting table makes. */
static bool item_listed(int id)
{
    return item_is(id) && ench_kind(id) == ENCH_NONE;
}

int picker_item_count(void)
{
    int id, n = 0;

    for (id = ITEM_FIRST; id < ITEM_END; id++)
        n += item_listed(id);
    return n;
}

int picker_count(void)
{
    int b, n = 0;

    for (b = BLOCK_AIR + 1; b < BLOCK_COUNT; b++)
        if (!block_is_water(b) && block_unturned(b) == b && /* one chest, one furnace (row 5-09) */
            !block_is_crop(b) && /* row 6-03: seeds plant wheat */
            (!block_is_lava(b) || b == BLOCK_LAVA)) /* fxi-: still lava only */
            n++;
    return n + picker_item_count();
}

int picker_pages(void)
{
    return (picker_count() + PICKER_PER_PAGE - 1) / PICKER_PER_PAGE;
}

int picker_block(int i)
{
    int b;

    if (i < 0)
        return BLOCK_AIR;
    for (b = BLOCK_AIR + 1; b < BLOCK_COUNT; b++)
        if (!block_is_water(b) && block_unturned(b) == b && !block_is_crop(b) &&
            (!block_is_lava(b) || b == BLOCK_LAVA) && i-- == 0)
            return b;
    for (b = ITEM_FIRST; b < ITEM_END; b++) /* row 9-06: then every item, in item.h's order */
        if (item_listed(b) && i-- == 0)
            return b;
    return BLOCK_AIR;
}

int picker_stack(int id)
{
    return tool_is(id) ? tool_uses(id) : 1; /* a tool's count is its uses left: a new one; else one */
}

void picker_label(int page, char *out)
{
    /* & 255: at most three digits each, so gcc sees it fits. */
    snprintf(out, 24, "PAGE %d OF %d", (page + 1) & 255, picker_pages() & 255);
}

int picker_page_at(int x, int y)
{
    int k = (x - PICKER_PAGE_X0) / (PICKER_PAGE_W + PICKER_PAGE_GAP);

    if (x < PICKER_PAGE_X0 || y < PICKER_PAGE_Y || y >= PICKER_PAGE_Y + PICKER_PAGE_W ||
        k >= PICKER_PAGE_BUTTONS || x >= PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP) + PICKER_PAGE_W)
        return -1;
    return k;
}

bool picker_touch(Picker *pk, Hotbar *hb, int x, int y)
{
    int s, b;

    if (bag_tab_hit(x, y)) {
        pk->open = !pk->open;
        return true;
    }
    if (!pk->open)
        return false;
    s = picker_page_at(x, y);
    if (s >= 0) { /* back or on, round the ends */
        pk->page = (pk->page + (s ? 1 : picker_pages() - 1)) % picker_pages();
        return true;
    }
    s = bag_slot_at(x, y);
    if (s < 0)
        return false;
    b = picker_block(pk->page * PICKER_PER_PAGE + s);
    if (b != BLOCK_AIR) {
        hb->block[hb->chosen] = b;
        hb->count[hb->chosen] = picker_stack(b); /* row 5-05: creative slots hold one (row 9-06: a tool, its full uses) */
    }
    return true;
}

void picker_draw_bgr8(unsigned char *buf, int w, int h, const Picker *pk, const Hotbar *hb,
                      const uint32_t *atlas)
{
    int s, b, k, x, i;
    char label[24];

    if (pk->open)
        bag_rect_bgr8(buf, w, h, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, BAG_OPEN_R, BAG_OPEN_G,
                      BAG_OPEN_B);
    else
        bag_rect_bgr8(buf, w, h, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, SAVEUI_R, SAVEUI_G,
                      SAVEUI_B);
    font_draw_bgr8(buf, w, h, BAG_TAB_X + (BAG_TAB_W - font_text_width("BLOCKS", 2)) / 2,
                   BAG_TAB_Y + (BAG_TAB_H - FONT_H * 2) / 2, "BLOCKS", 2, 255, 255, 255);
    if (!pk->open)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD,
                  BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    for (s = 0; s < PICKER_PER_PAGE; s++) {
        b = picker_block(pk->page * PICKER_PER_PAGE + s);
        hotbar_slot_draw_bgr8(buf, w, h, BAG_X0 + (s % BAG_COLS) * HOTBAR_PITCH,
                              BAG_Y0 + (s / BAG_COLS) * HOTBAR_PITCH, b, atlas);
    }
    for (s = 0; s < PICKER_PER_PAGE; s++) {
        b = picker_block(pk->page * PICKER_PER_PAGE + s);
        if (b != BLOCK_AIR && b == hotbar_block(hb))
            bag_gold_bgr8(buf, w, h, BAG_X0 + (s % BAG_COLS) * HOTBAR_PITCH,
                          BAG_Y0 + (s / BAG_COLS) * HOTBAR_PITCH);
    }
    for (k = 0; k < PICKER_PAGE_BUTTONS; k++) { /* grey, a white arrow: left, then right */
        x = PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP);
        bag_rect_bgr8(buf, w, h, x, PICKER_PAGE_Y, PICKER_PAGE_W, PICKER_PAGE_W, SAVEUI_R, SAVEUI_G,
                      SAVEUI_B);
        for (i = 0; i < PICKER_ARROW; i++) /* column i of the arrow, from its point */
            bag_rect_bgr8(buf, w, h, k ? x + PICKER_PAGE_W / 2 + PICKER_ARROW / 2 - 1 - i
                                       : x + PICKER_PAGE_W / 2 - PICKER_ARROW / 2 + i,
                          PICKER_PAGE_Y + PICKER_PAGE_W / 2 - 1 - i, 1, 2 * i + 2, 255, 255, 255);
    }
    picker_label(pk->page, label);
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, PICKER_LABEL_Y - PICKER_LABEL_PAD,
                  font_text_width(label, PICKER_LABEL_SCALE) + 2 * PICKER_LABEL_PAD,
                  FONT_H * PICKER_LABEL_SCALE + 2 * PICKER_LABEL_PAD, SETTINGS_BG_R, SETTINGS_BG_G,
                  SETTINGS_BG_B);
    font_draw_bgr8(buf, w, h, BAG_X0 - BAG_PAD + PICKER_LABEL_PAD, PICKER_LABEL_Y, label,
                   PICKER_LABEL_SCALE, 255, 255, 255);
}
