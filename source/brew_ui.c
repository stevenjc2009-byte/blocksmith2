#include "brew_ui.h"

#include "block.h"
#include "font.h"
#include "item.h"
#include "potion.h"

/* A brewing stand's screen (brew_ui.h). */

int brew_ui_slot(int cell)
{
    if (cell == BREW_UI_INGREDIENT_CELL)
        return 0;
    if (cell >= BREW_UI_BOTTLE_CELL && cell < BREW_UI_BOTTLE_CELL + BREW_UI_SLOTS - 1)
        return 1 + cell - BREW_UI_BOTTLE_CELL;
    return CHEST_NONE;
}

bool brew_ui_slot_ok(int s, int id)
{
    if (id == BLOCK_AIR)
        return true;
    return s == 0 ? potion_brew(id) != BLOCK_AIR : id == ITEM_WATER_BOTTLE || potion_is(id);
}

bool brew_ui_button_at(int x, int y)
{
    return x >= BREW_UI_X && x < BREW_UI_X + BREW_UI_W && y >= BREW_UI_Y && y < BREW_UI_Y + BREW_UI_BTN_H;
}

int brew_ui_makes(const Box *b)
{
    int k, out = b->count[0] > 0 ? potion_brew(b->block[0]) : BLOCK_AIR;

    for (k = 1; out != BLOCK_AIR && k < BREW_UI_SLOTS; k++)
        if (b->block[k] == ITEM_WATER_BOTTLE && b->count[k] > 0)
            return out;
    return BLOCK_AIR;
}

/* The stand open's Box, its own slots shown; else NULL. */
static Box *brew_box(const Chest *c, Boxes *bs)
{
    return c->open && c->brew && !c->bag_view ? box_at(bs, c->x, c->y, c->z) : NULL;
}

bool brew_ui_touch(Chest *c, Boxes *bs, int x, int y)
{
    Box *b = brew_box(c, bs);
    int k, out;

    if (b == NULL || !brew_ui_button_at(x, y))
        return false;
    c->held = CHEST_NONE;
    out = brew_ui_makes(b);
    if (out == BLOCK_AIR)
        return true;
    for (k = 1; k < BREW_UI_SLOTS; k++)
        if (b->block[k] == ITEM_WATER_BOTTLE && b->count[k] > 0)
            b->block[k] = out;
    if (--b->count[0] <= 0) {
        b->block[0] = BLOCK_AIR;
        b->count[0] = 0;
    }
    return true;
}

/* Panel cell `cell`'s top-left. */
static void cell_at(int cell, int *x0, int *y0)
{
    *x0 = BAG_X0 + (cell % BAG_COLS) * HOTBAR_PITCH;
    *y0 = BAG_Y0 + (cell / BAG_COLS) * HOTBAR_PITCH;
}

void brew_ui_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs, const uint32_t *atlas)
{
    const Box *b = brew_box(c, bs);
    int k, x0, y0, out;

    if (b == NULL)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD,
                  BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD, BREW_UI_R, BREW_UI_G, BREW_UI_B);
    for (k = 0; k < BREW_UI_SLOTS; k++) {
        cell_at(k == 0 ? BREW_UI_INGREDIENT_CELL : BREW_UI_BOTTLE_CELL + k - 1, &x0, &y0);
        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, b->block[k], atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, b->block[k], b->count[k]);
        if (c->held == k)
            bag_gold_bgr8(buf, w, h, x0, y0);
    }
    cell_at(BREW_UI_INGREDIENT_CELL + BAG_COLS, &x0, &y0);
    font_draw_bgr8(buf, w, h, x0 + 11, y0 + 9, "V", 2, 255, 255, 255); /* the ingredient goes down into the bottles */
    out = brew_ui_makes(b);
    bag_rect_bgr8(buf, w, h, BREW_UI_X, BREW_UI_Y, BREW_UI_W, BREW_UI_BTN_H, out != BLOCK_AIR ? 120 : 60,
                  out != BLOCK_AIR ? 84 : 62, out != BLOCK_AIR ? 150 : 66);
    font_draw_bgr8(buf, w, h, BREW_UI_X + 6, BREW_UI_Y + 9, "BREW", 2, 255, 255, 255);
    if (out != BLOCK_AIR)
        hotbar_slot_draw_bgr8(buf, w, h, BREW_UI_X + BREW_UI_W - HOTBAR_PITCH, BREW_UI_Y - 2, out, atlas);
}
