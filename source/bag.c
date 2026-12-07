#include "bag.h"

#include "block.h"
#include "font.h"
#include "framebuffer.h"
#include "invsort.h"
#include "item.h"
#include "settings.h"
#include "tool.h"

void bag_init(Bag *b)
{
    int s;

    for (s = 0; s < BAG_SLOTS; s++) {
        b->block[s] = BLOCK_AIR;
        b->count[s] = 0;
    }
    b->open = false;
    b->held = BAG_NONE;
}

void bag_load(Bag *b, const uint16_t blocks[BAG_SLOTS])
{
    int s;

    for (s = 0; s < BAG_SLOTS; s++) { /* water cannot be held (rows 4-01, 4-04) */
        b->block[s] = block_is_water(blocks[s]) ? BLOCK_AIR : blocks[s];
        b->count[s] = b->block[s] != BLOCK_AIR;
    }
    b->open = false;
    b->held = BAG_NONE;
}

int bag_slot_at(int x, int y)
{
    if (x < BAG_X0 || x >= BAG_X0 + BAG_COLS * HOTBAR_PITCH || y < BAG_Y0 ||
        y >= BAG_Y0 + BAG_ROWS * HOTBAR_PITCH)
        return -1;
    return ((y - BAG_Y0) / HOTBAR_PITCH) * BAG_COLS + (x - BAG_X0) / HOTBAR_PITCH;
}

bool bag_tab_hit(int x, int y)
{
    return x >= BAG_TAB_X && x < BAG_TAB_X + BAG_TAB_W && y >= BAG_TAB_Y &&
           y < BAG_TAB_Y + BAG_TAB_H;
}

/* The block and count of slot number s: a bag slot or BAG_SLOTS + a
 * hotbar slot. */
static int *cell(Bag *b, Hotbar *hb, int s, int **count)
{
    if (s >= BAG_SLOTS) {
        *count = &hb->count[s - BAG_SLOTS];
        return &hb->block[s - BAG_SLOTS];
    }
    *count = &b->count[s];
    return &b->block[s];
}

void bag_move_stack(int *p, int *pn, int *q, int *qn)
{
    int t;

    if (*p == *q && *p != BLOCK_AIR && !tool_is(*p)) {
        t = item_count_max(*q) - *qn < *pn ? item_count_max(*q) - *qn : *pn; /* bkt-: a bucket's own limit */
        *qn += t;
        *pn -= t;
        if (*pn <= 0) {
            *p = BLOCK_AIR;
            *pn = 0;
        }
        return;
    }
    t = *p;
    *p = *q;
    *q = t;
    t = *pn;
    *pn = *qn;
    *qn = t;
}

bool bag_touch(Bag *b, Hotbar *hb, int x, int y)
{
    int s, k;

    if (bag_tab_hit(x, y)) {
        b->open = !b->open;
        b->held = BAG_NONE;
        return true;
    }
    if (!b->open)
        return false;
    if (invsort_bag_hit(x, y)) { /* UI-4: MOVE the held stack across, or SORT */
        if (b->held != BAG_NONE) {
            int *pn, *p = cell(b, hb, b->held, &pn);

            if (b->held >= BAG_SLOTS)
                inv_move_into(p, pn, b->block, b->count, BAG_SLOTS);
            else
                inv_move_into(p, pn, hb->block, hb->count, HOTBAR_SLOTS);
        } else {
            inv_sort(b->block, b->count, BAG_SLOTS);
        }
        b->held = BAG_NONE;
        return true;
    }
    s = bag_slot_at(x, y);
    if (s < 0) {
        k = hotbar_slot_at(x, y);
        s = k >= 0 ? BAG_SLOTS + k : BAG_NONE;
    }
    if (s == BAG_NONE || s == b->held) {
        b->held = BAG_NONE; /* no slot, or the held one again: let go */
    } else if (b->held == BAG_NONE) {
        b->held = s;
    } else {
        int *pn, *qn, *p = cell(b, hb, b->held, &pn), *q = cell(b, hb, s, &qn);

        bag_move_stack(p, pn, q, qn);
        b->held = BAG_NONE;
    }
    return true;
}

void bag_rect_bgr8(unsigned char *buf, int w, int h, int x0, int y0, int rw, int rh, int r,
                   int g, int bl)
{
    int x, y;

    for (y = y0; y < y0 + rh; y++)
        for (x = x0; x < x0 + rw; x++)
            fb_put_bgr8(buf, w, h, x, y, (unsigned char)r, (unsigned char)g, (unsigned char)bl);
}

/* The gold frame round the slot at (x0, y0): 2 pixels thick, lying just
 * over the slot's own frame like the hotbar's chosen one. */
void bag_gold_bgr8(unsigned char *buf, int w, int h, int x0, int y0)
{
    int n = HOTBAR_PITCH + 2;

    bag_rect_bgr8(buf, w, h, x0 - 1, y0 - 1, n, 2, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    bag_rect_bgr8(buf, w, h, x0 - 1, y0 + n - 3, n, 2, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    bag_rect_bgr8(buf, w, h, x0 - 1, y0 - 1, 2, n, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
    bag_rect_bgr8(buf, w, h, x0 + n - 3, y0 - 1, 2, n, SETTINGS_GOLD_R, SETTINGS_GOLD_G, SETTINGS_GOLD_B);
}

void bag_draw_bgr8(unsigned char *buf, int w, int h, const Bag *b, const uint32_t *atlas)
{
    int s;

    if (b->open)
        bag_rect_bgr8(buf, w, h, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, BAG_OPEN_R, BAG_OPEN_G,
             BAG_OPEN_B);
    else
        bag_rect_bgr8(buf, w, h, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, SAVEUI_R, SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(buf, w, h, BAG_TAB_X + (BAG_TAB_W - font_text_width("BAG", 2)) / 2,
                   BAG_TAB_Y + (BAG_TAB_H - FONT_H * 2) / 2, "BAG", 2, 255, 255, 255);
    if (!b->open)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD,
         BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    for (s = 0; s < BAG_SLOTS; s++) {
        int x0 = BAG_X0 + (s % BAG_COLS) * HOTBAR_PITCH, y0 = BAG_Y0 + (s / BAG_COLS) * HOTBAR_PITCH;

        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, b->block[s], atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, b->block[s], b->count[s]);
    }
    invsort_button_bgr8(buf, w, h, INVSORT_BAG_X, INVSORT_BAG_Y, INVSORT_BAG_W, INVSORT_BAG_H,
                        b->held != BAG_NONE); /* UI-4 */
    if (b->held >= BAG_SLOTS)
        bag_gold_bgr8(buf, w, h, HOTBAR_X0 + (b->held - BAG_SLOTS) * HOTBAR_PITCH, HOTBAR_Y0);
    else if (b->held >= 0)
        bag_gold_bgr8(buf, w, h, BAG_X0 + (b->held % BAG_COLS) * HOTBAR_PITCH,
             BAG_Y0 + (b->held / BAG_COLS) * HOTBAR_PITCH);
}
