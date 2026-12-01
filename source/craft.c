#include "craft.h"

#include <stddef.h>

#include "achieve.h"
#include "block.h"
#include "craft_list.h"
#include "font.h"
#include "item.h"
#include "settings.h"
#include "stats.h"
#include "tool.h"

void craft_init(Craft *c)
{
    int i;

    for (i = 0; i < CRAFT_CELLS; i++) {
        c->cell[i] = BLOCK_AIR;
        c->count[i] = 0;
    }
    c->open = false;
    c->list = false;
    c->page = 0;
    c->drag = CRAFT_NONE;
    c->drag_x = 0;
    c->drag_y = 0;
    c->table = false;
    c->table_x = c->table_y = c->table_z = 0;
}

int craft_side(const Craft *c)
{
    return c->table ? CRAFT_SIDE : 2;
}

bool craft_cell_used(const Craft *c, int i)
{
    if (i < 0 || i >= CRAFT_CELLS)
        return false;
    return (i % CRAFT_SIDE < craft_side(c) && i / CRAFT_SIDE < craft_side(c)) ||
           c->cell[i] != BLOCK_AIR;
}

void craft_open_table(Craft *c, Bag *bag, int x, int y, int z)
{
    bag->open = false; /* only one open at a time */
    bag->held = BAG_NONE;
    c->open = true;
    c->table = true;
    c->table_x = x;
    c->table_y = y;
    c->table_z = z;
    c->drag = CRAFT_NONE;
}

bool craft_table_gone(const Craft *c, float px, float py, float pz, int block_there)
{
    float dx, dy, dz;

    if (!c->open || !c->table)
        return false;
    if (block_there != BLOCK_CRAFTING_TABLE)
        return true;
    dx = (float)c->table_x + 0.5f - px;
    dy = (float)c->table_y + 0.5f - (py + 1.0f);
    dz = (float)c->table_z + 0.5f - pz;
    return dx * dx + dy * dy + dz * dz > CRAFT_TABLE_REACH * CRAFT_TABLE_REACH;
}

bool craft_tab_hit(int x, int y)
{
    return x >= CRAFT_TAB_X && x < CRAFT_TAB_X + CRAFT_TAB_W && y >= CRAFT_TAB_Y &&
           y < CRAFT_TAB_Y + CRAFT_TAB_H;
}

int craft_cell_at(int x, int y)
{
    if (x < CRAFT_X0 || x >= CRAFT_X0 + CRAFT_SIDE * HOTBAR_PITCH || y < CRAFT_Y0 ||
        y >= CRAFT_Y0 + CRAFT_SIDE * HOTBAR_PITCH)
        return -1;
    return ((y - CRAFT_Y0) / HOTBAR_PITCH) * CRAFT_SIDE + (x - CRAFT_X0) / HOTBAR_PITCH;
}

bool craft_out_hit(int x, int y)
{
    return x >= CRAFT_OUT_X && x < CRAFT_OUT_X + HOTBAR_PITCH && y >= CRAFT_OUT_Y &&
           y < CRAFT_OUT_Y + HOTBAR_PITCH;
}

const Recipe *craft_recipe(const Craft *c)
{
    const Recipe *r = recipe_match(c->cell);

    return r != NULL && r->w <= craft_side(c) && r->h <= craft_side(c) ? r : NULL;
}

/* Give grid slot i's stack into hb and bag as far as it fits. */
static void give_back(int *cell, int *count, Hotbar *hb, Bag *bag)
{
    if (*cell == BLOCK_AIR)
        return;
    *count -= item_give_n(hb, bag, *cell, *count);
    if (*count <= 0) {
        *cell = BLOCK_AIR;
        *count = 0;
    }
}

bool craft_make(Craft *c, Hotbar *hb, Bag *bag)
{
    const Recipe *r = craft_recipe(c);
    Hotbar try_hb;
    Bag try_bag;
    int i;

    if (r == NULL)
        return false;
    try_hb = *hb; /* room for all of it? */
    try_bag = *bag;
    if (item_give_n(&try_hb, &try_bag, r->out, r->n) < r->n)
        return false;
    item_give_n(hb, bag, r->out, r->n);
    stats_bump(STATS_CRAFTED, (uint32_t)r->n); /* row 7-06 */
    achieve_crafted(achieve_live(), r->out); /* row 7-07 */
    for (i = 0; i < CRAFT_CELLS; i++)
        if (c->cell[i] != BLOCK_AIR && (tool_is(c->cell[i]) || --c->count[i] <= 0)) { /* a tool goes whole */
            c->cell[i] = BLOCK_AIR;
            c->count[i] = 0;
        }
    return true;
}

void craft_close(Craft *c, Hotbar *hb, Bag *bag)
{
    int i;

    for (i = 0; i < CRAFT_CELLS; i++)
        give_back(&c->cell[i], &c->count[i], hb, bag);
    c->open = false;
    c->table = false;
    c->drag = CRAFT_NONE;
}

void craft_fold(const Craft *c, Hotbar *hb, Bag *bag)
{
    int i;

    for (i = 0; i < CRAFT_CELLS; i++)
        if (c->cell[i] != BLOCK_AIR)
            item_give_n(hb, bag, c->cell[i], c->count[i]);
}

bool craft_press(Craft *c, Hotbar *hb, Bag *bag, int x, int y)
{
    int k;

    if (craft_tab_hit(x, y)) {
        if (c->open) {
            craft_close(c, hb, bag);
        } else {
            c->open = true;
            c->table = false; /* CRAFT alone: the 2 by 2 */
        }
        return true;
    }
    if (!c->open)
        return false;
    c->drag = CRAFT_NONE;
    if (c->list) {
        craft_list_press(c, hb, bag, x, y);
        return true;
    }
    if (craft_mode_hit(x, y)) {
        for (k = 0; k < CRAFT_CELLS; k++)
            give_back(&c->cell[k], &c->count[k], hb, bag);
        c->list = true;
        c->page = 0;
        return true;
    }
    k = hotbar_slot_at(x, y);
    if (k >= 0) {
        c->drag = k;
        c->drag_x = x;
        c->drag_y = y;
    } else if ((k = craft_cell_at(x, y)) >= 0) {
        give_back(&c->cell[k], &c->count[k], hb, bag);
    } else if (craft_out_hit(x, y)) {
        craft_make(c, hb, bag);
    }
    return true;
}

void craft_move(Craft *c, int x, int y)
{
    if (c->drag == CRAFT_NONE)
        return;
    c->drag_x = x;
    c->drag_y = y;
}

void craft_release(Craft *c, Hotbar *hb)
{
    int k = c->drag, i;

    if (k == CRAFT_NONE)
        return;
    c->drag = CRAFT_NONE;
    i = craft_cell_at(c->drag_x, c->drag_y);
    if (i >= 0) {
        if (!craft_cell_used(c, i) || hb->block[k] == BLOCK_AIR || hb->count[k] <= 0)
            return;
        if (tool_is(hb->block[k])) { /* row 6-07: a tool, whole, into an empty cell */
            if (c->cell[i] != BLOCK_AIR)
                return;
            c->cell[i] = hb->block[k];
            c->count[i] = hb->count[k];
            hb->block[k] = BLOCK_AIR;
            hb->count[k] = 0;
            return;
        }
        if ((c->cell[i] != BLOCK_AIR && c->cell[i] != hb->block[k]) ||
            c->count[i] >= item_count_max(hb->block[k])) /* bkt-: a bucket's own limit */
            return;
        c->cell[i] = hb->block[k];
        c->count[i]++;
        if (--hb->count[k] <= 0) {
            hb->block[k] = BLOCK_AIR;
            hb->count[k] = 0;
        }
    } else if (hotbar_slot_at(c->drag_x, c->drag_y) == k) {
        hb->chosen = k;
    }
}

/* The white arrow from the grid (side slots across) to the made slot, in
 * the gap between. */
static void arrow(unsigned char *buf, int w, int h, int side)
{
    int x0 = CRAFT_X0 + side * HOTBAR_PITCH + 6, mid = CRAFT_OUT_Y + HOTBAR_PITCH / 2;
    int head = CRAFT_OUT_X - 6 - 10, i;

    bag_rect_bgr8(buf, w, h, x0, mid - 2, head - x0, 5, 255, 255, 255);
    for (i = 0; i < 10; i++) /* the head: 10 wide, narrowing to a point */
        bag_rect_bgr8(buf, w, h, head + i, mid - 9 + i, 1, 19 - 2 * i, 255, 255, 255);
}

void craft_draw_bgr8(unsigned char *buf, int w, int h, const Craft *c, const Hotbar *hb,
                     const Bag *bag, const uint32_t *atlas)
{
    const Recipe *r;
    int i;

    if (c->open)
        bag_rect_bgr8(buf, w, h, CRAFT_TAB_X, CRAFT_TAB_Y, CRAFT_TAB_W, CRAFT_TAB_H, BAG_OPEN_R,
                      BAG_OPEN_G, BAG_OPEN_B);
    else
        bag_rect_bgr8(buf, w, h, CRAFT_TAB_X, CRAFT_TAB_Y, CRAFT_TAB_W, CRAFT_TAB_H, SAVEUI_R,
                      SAVEUI_G, SAVEUI_B);
    font_draw_bgr8(buf, w, h, CRAFT_TAB_X + (CRAFT_TAB_W - font_text_width("CRAFT", 2)) / 2,
                   CRAFT_TAB_Y + (CRAFT_TAB_H - FONT_H * 2) / 2, "CRAFT", 2, 255, 255, 255);
    if (!c->open)
        return;
    craft_list_draw_bgr8(buf, w, h, c, hb, bag, atlas);
    if (c->list)
        return;
    bag_rect_bgr8(buf, w, h, CRAFT_X0 - CRAFT_PAD, CRAFT_Y0 - CRAFT_PAD,
                  CRAFT_OUT_X + HOTBAR_PITCH - CRAFT_X0 + 2 * CRAFT_PAD,
                  craft_side(c) * HOTBAR_PITCH + 2 * CRAFT_PAD, SETTINGS_BG_R, SETTINGS_BG_G,
                  SETTINGS_BG_B);
    for (i = 0; i < CRAFT_CELLS; i++) {
        int x0 = CRAFT_X0 + (i % CRAFT_SIDE) * HOTBAR_PITCH;
        int y0 = CRAFT_Y0 + (i / CRAFT_SIDE) * HOTBAR_PITCH;

        if (!craft_cell_used(c, i))
            continue; /* row 5-09: the 2 by 2 without a table */
        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, c->cell[i], atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, c->cell[i], c->count[i]); /* a tool's wear */
    }
    arrow(buf, w, h, craft_side(c));
    r = craft_recipe(c);
    hotbar_slot_draw_bgr8(buf, w, h, CRAFT_OUT_X, CRAFT_OUT_Y, r ? r->out : BLOCK_AIR, atlas);
    hotbar_stack_draw_bgr8(buf, w, h, CRAFT_OUT_X, CRAFT_OUT_Y, r ? r->out : BLOCK_AIR,
                           r ? r->n : 0);
    if (c->drag == CRAFT_NONE)
        return;
    bag_gold_bgr8(buf, w, h, HOTBAR_X0 + c->drag * HOTBAR_PITCH, HOTBAR_Y0);
    if (hb->block[c->drag] != BLOCK_AIR)
        hotbar_slot_draw_bgr8(buf, w, h, c->drag_x - HOTBAR_PITCH / 2, c->drag_y - HOTBAR_PITCH / 2,
                              hb->block[c->drag], atlas);
}
