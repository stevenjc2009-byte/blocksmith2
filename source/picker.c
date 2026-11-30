#include "picker.h"

#include "block.h"
#include "font.h"
#include "saveui.h"
#include "settings.h"

void picker_init(Picker *pk)
{
    pk->open = false;
    pk->page = 0;
}

int picker_count(void)
{
    int b, n = 0;

    for (b = BLOCK_AIR + 1; b < BLOCK_COUNT; b++)
        if (!block_is_water(b) && block_unturned(b) == b && /* one chest, one furnace (row 5-09) */
            !block_is_crop(b)) /* row 6-03: seeds plant wheat */
            n++;
    return n;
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
        if (!block_is_water(b) && block_unturned(b) == b && !block_is_crop(b) && i-- == 0)
            return b;
    return BLOCK_AIR;
}

int picker_page_at(int x, int y)
{
    int k = (x - PICKER_PAGE_X0) / (PICKER_PAGE_W + PICKER_PAGE_GAP);

    if (x < PICKER_PAGE_X0 || y < PICKER_PAGE_Y || y >= PICKER_PAGE_Y + PICKER_PAGE_W ||
        k >= picker_pages() || x >= PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP) + PICKER_PAGE_W)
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
    if (s >= 0) {
        pk->page = s;
        return true;
    }
    s = bag_slot_at(x, y);
    if (s < 0)
        return false;
    b = picker_block(pk->page * PICKER_PER_PAGE + s);
    if (b != BLOCK_AIR) {
        hb->block[hb->chosen] = b;
        hb->count[hb->chosen] = 1; /* row 5-05: creative slots hold one */
    }
    return true;
}

void picker_draw_bgr8(unsigned char *buf, int w, int h, const Picker *pk, const Hotbar *hb,
                      const uint32_t *atlas)
{
    int s, b, k, x;
    char digit[2] = { 0, 0 };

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
    for (k = 0; k < picker_pages(); k++) {
        x = PICKER_PAGE_X0 + k * (PICKER_PAGE_W + PICKER_PAGE_GAP);
        if (k == pk->page)
            bag_rect_bgr8(buf, w, h, x, PICKER_PAGE_Y, PICKER_PAGE_W, PICKER_PAGE_W, BAG_OPEN_R,
                          BAG_OPEN_G, BAG_OPEN_B);
        else
            bag_rect_bgr8(buf, w, h, x, PICKER_PAGE_Y, PICKER_PAGE_W, PICKER_PAGE_W, SAVEUI_R, SAVEUI_G,
                          SAVEUI_B);
        digit[0] = (char)('1' + k);
        font_draw_bgr8(buf, w, h, x + (PICKER_PAGE_W - font_text_width(digit, 2)) / 2,
                       PICKER_PAGE_Y + (PICKER_PAGE_W - FONT_H * 2) / 2, digit, 2, 255, 255, 255);
    }
}
