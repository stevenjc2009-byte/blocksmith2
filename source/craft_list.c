#include "craft_list.h"

#include <stddef.h>

#include "achieve.h"
#include "block.h"
#include "font.h"
#include "item.h"
#include "settings.h"
#include "stats.h"
#include "tool.h"

/* Take one of what want asks for (recipe_fills()) from the first slot that
 * holds it, the bag's slots in order and then the hotbar's; a tool, its
 * count being its uses, goes whole (row 6-07). False if no slot does. */
static bool take_one(int want, Hotbar *hb, Bag *bag)
{
    int *block = NULL, *count = NULL, s;

    for (s = 0; s < BAG_SLOTS && block == NULL; s++)
        if (bag->count[s] > 0 && recipe_fills(want, bag->block[s])) {
            block = &bag->block[s];
            count = &bag->count[s];
        }
    for (s = 0; s < HOTBAR_SLOTS && block == NULL; s++)
        if (hb->count[s] > 0 && recipe_fills(want, hb->block[s])) {
            block = &hb->block[s];
            count = &hb->count[s];
        }
    if (block == NULL)
        return false;
    if (tool_is(*block) || --*count <= 0) {
        *block = BLOCK_AIR;
        *count = 0;
    }
    return true;
}

/* Take every ingredient r needs from hb and bag. False (hb and bag then
 * part-taken) if one is missing. */
static bool take_all(const Recipe *r, Hotbar *hb, Bag *bag)
{
    int i;

    for (i = 0; i < r->w * r->h; i++)
        if (r->cell[i] != BLOCK_AIR && !take_one(r->cell[i], hb, bag))
            return false;
    return true;
}

bool craft_can_make(const Recipe *r, const Hotbar *hb, const Bag *bag)
{
    Hotbar try_hb = *hb;
    Bag try_bag = *bag;

    return take_all(r, &try_hb, &try_bag);
}

int craft_list(const Hotbar *hb, const Bag *bag, int side, const Recipe *out[], int max)
{
    int i, n = 0;

    for (i = 0; i < recipe_count(); i++)
        if (recipe_at(i)->w <= side && recipe_at(i)->h <= side &&
            craft_can_make(recipe_at(i), hb, bag)) {
            if (n < max)
                out[n] = recipe_at(i);
            n++;
        }
    return n;
}

bool craft_list_make(const Recipe *r, Hotbar *hb, Bag *bag)
{
    Hotbar try_hb = *hb;
    Bag try_bag = *bag;

    if (!take_all(r, &try_hb, &try_bag) || item_give_n(&try_hb, &try_bag, r->out, r->n) < r->n)
        return false;
    *hb = try_hb;
    *bag = try_bag;
    stats_bump(STATS_CRAFTED, (uint32_t)r->n); /* row 7-06 */
    achieve_crafted(achieve_live(), r->out); /* row 7-07 */
    return true;
}

bool craft_mode_hit(int x, int y)
{
    return x >= CRAFT_MODE_X && x < CRAFT_MODE_X + CRAFT_MODE_W && y >= CRAFT_MODE_Y &&
           y < CRAFT_MODE_Y + CRAFT_MODE_H;
}

bool craft_page_hit(int x, int y)
{
    return x >= CRAFT_PAGE_X && x < CRAFT_PAGE_X + CRAFT_MODE_W && y >= CRAFT_PAGE_Y &&
           y < CRAFT_PAGE_Y + CRAFT_MODE_H;
}

int craft_list_page(const Craft *c, int n)
{
    return c->page > 0 && c->page < CRAFT_LIST_PAGES && c->page * CRAFT_LIST_MAX < n ? c->page : 0;
}

/* The page MORE / BACK turns to from page, for a list n long: the next
 * one if it holds some of the list, else the first. */
static int next_page(int page, int n)
{
    return page + 1 < CRAFT_LIST_PAGES && (page + 1) * CRAFT_LIST_MAX < n ? page + 1 : 0;
}

int craft_list_at(int x, int y)
{
    if (x < CRAFT_X0 || x >= CRAFT_X0 + CRAFT_LIST_COLS * HOTBAR_PITCH || y < CRAFT_Y0 ||
        y >= CRAFT_Y0 + CRAFT_LIST_ROWS * HOTBAR_PITCH)
        return -1;
    return ((y - CRAFT_Y0) / HOTBAR_PITCH) * CRAFT_LIST_COLS + (x - CRAFT_X0) / HOTBAR_PITCH;
}

void craft_list_press(Craft *c, Hotbar *hb, Bag *bag, int x, int y)
{
    const Recipe *list[CRAFT_LIST_ALL];
    int n = craft_list(hb, bag, craft_side(c), list, CRAFT_LIST_ALL), page = craft_list_page(c, n), k;

    if (craft_mode_hit(x, y)) {
        c->list = false;
    } else if (n > CRAFT_LIST_MAX && craft_page_hit(x, y)) { /* row 5-10 */
        c->page = next_page(page, n);
    } else if ((k = hotbar_slot_at(x, y)) >= 0) {
        hb->chosen = k;
    } else if ((k = craft_list_at(x, y)) >= 0) {
        k += page * CRAFT_LIST_MAX;
        if (k < n && k < CRAFT_LIST_ALL)
            craft_list_make(list[k], hb, bag);
    }
}

/* Text centred across the box (x0, y0, w by h), white, at scale 2. */
static void label(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh,
                  const char *text)
{
    font_draw_bgr8(buf, w, h, x0 + (bw - font_text_width(text, 2)) / 2, y0 + (bh - FONT_H * 2) / 2,
                   text, 2, 255, 255, 255);
}

void craft_list_draw_bgr8(unsigned char *buf, int w, int h, const Craft *c, const Hotbar *hb,
                          const Bag *bag, const uint32_t *atlas)
{
    const Recipe *list[CRAFT_LIST_ALL];
    int i, n, page, pw = CRAFT_LIST_COLS * HOTBAR_PITCH, ph = CRAFT_LIST_ROWS * HOTBAR_PITCH;

    bag_rect_bgr8(buf, w, h, CRAFT_MODE_X, CRAFT_MODE_Y, CRAFT_MODE_W, CRAFT_MODE_H, SAVEUI_R,
                  SAVEUI_G, SAVEUI_B);
    label(buf, w, h, CRAFT_MODE_X, CRAFT_MODE_Y, CRAFT_MODE_W, CRAFT_MODE_H,
          c->list ? "GRID" : "LIST");
    if (!c->list)
        return;
    bag_rect_bgr8(buf, w, h, CRAFT_X0 - CRAFT_PAD, CRAFT_Y0 - CRAFT_PAD, pw + 2 * CRAFT_PAD,
                  ph + 2 * CRAFT_PAD, SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    n = craft_list(hb, bag, craft_side(c), list, CRAFT_LIST_ALL);
    page = craft_list_page(c, n);
    if (n > CRAFT_LIST_MAX) { /* row 5-10: more than a page */
        bag_rect_bgr8(buf, w, h, CRAFT_PAGE_X, CRAFT_PAGE_Y, CRAFT_MODE_W, CRAFT_MODE_H, SAVEUI_R,
                      SAVEUI_G, SAVEUI_B);
        label(buf, w, h, CRAFT_PAGE_X, CRAFT_PAGE_Y, CRAFT_MODE_W, CRAFT_MODE_H,
              next_page(page, n) > page ? "MORE" : "BACK");
    }
    if (n == 0) {
        label(buf, w, h, CRAFT_X0, CRAFT_Y0, pw, ph / 2, "NOTHING");
        label(buf, w, h, CRAFT_X0, CRAFT_Y0 + ph / 2, pw, ph / 2, "TO MAKE");
        return;
    }
    for (i = 0; i < CRAFT_LIST_MAX; i++) {
        int x0 = CRAFT_X0 + (i % CRAFT_LIST_COLS) * HOTBAR_PITCH;
        int y0 = CRAFT_Y0 + (i / CRAFT_LIST_COLS) * HOTBAR_PITCH;
        int k = page * CRAFT_LIST_MAX + i;

        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, k < n ? list[k]->out : BLOCK_AIR, atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, k < n ? list[k]->out : BLOCK_AIR,
                               k < n ? list[k]->n : 0);
    }
}
