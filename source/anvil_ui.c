#include "anvil_ui.h"

#include <stdio.h>

#include "anvil.h"
#include "block.h"
#include "font.h"
#include "tool.h"
#include "xp.h"

/* An anvil's screen (anvil_ui.h). */

int anvil_ui_slot(int cell)
{
    return cell == ANVIL_UI_LEFT_CELL ? 0 : cell == ANVIL_UI_RIGHT_CELL ? 1 : CHEST_NONE;
}

bool anvil_ui_slot_ok(int s, int id)
{
    return id == BLOCK_AIR || s != 0 || (tool_is(id) && tool_kind(id) != TOOL_NONE);
}

bool anvil_ui_button_at(int x, int y)
{
    return x >= ANVIL_UI_X && x < ANVIL_UI_X + ANVIL_UI_W && y >= ANVIL_UI_Y && y < ANVIL_UI_Y + ANVIL_UI_BTN_H;
}

/* The anvil open's Box, its own slots shown; else NULL. */
static Box *anvil_box(const Chest *c, Boxes *bs)
{
    return c->open && c->anvil && !c->bag_view ? box_at(bs, c->x, c->y, c->z) : NULL;
}

bool anvil_ui_touch(Chest *c, Boxes *bs, Survival *s, int x, int y)
{
    Box *b = anvil_box(c, bs);
    AnvilDeal d;

    if (b == NULL || !anvil_ui_button_at(x, y))
        return false;
    c->held = CHEST_NONE;
    if (anvil_deal(b->block[0], b->count[0], b->block[1], b->count[1], &d) && xp_spend(s, d.cost)) {
        b->block[0] = d.out;
        b->count[0] = d.count;
        b->count[1] -= tool_is(b->block[1]) ? b->count[1] : d.used; /* a tool joined goes whole */
        if (b->count[1] <= 0) {
            b->block[1] = BLOCK_AIR;
            b->count[1] = 0;
        }
    }
    return true;
}

/* Slot k's cell's top-left. */
static void cell_at(int cell, int *x0, int *y0)
{
    *x0 = BAG_X0 + (cell % BAG_COLS) * HOTBAR_PITCH;
    *y0 = BAG_Y0 + (cell / BAG_COLS) * HOTBAR_PITCH;
}

void anvil_ui_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs, const Survival *s,
                        const uint32_t *atlas)
{
    const Box *b = anvil_box(c, bs);
    AnvilDeal d;
    char text[32];
    int k, x0, y0;
    bool made, ok;

    if (b == NULL)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD, BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD,
                  BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD, ANVIL_UI_R, ANVIL_UI_G, ANVIL_UI_B);
    for (k = 0; k < 2; k++) {
        cell_at(k ? ANVIL_UI_RIGHT_CELL : ANVIL_UI_LEFT_CELL, &x0, &y0);
        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, b->block[k], atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, b->block[k], b->count[k]);
        if (c->held == k)
            bag_gold_bgr8(buf, w, h, x0, y0);
    }
    cell_at(ANVIL_UI_LEFT_CELL + 1, &x0, &y0);
    font_draw_bgr8(buf, w, h, x0 + 11, y0 + 9, "+", 2, 255, 255, 255);
    snprintf(text, sizeof text, "LEVEL %d", s->xp_level);
    font_draw_bgr8(buf, w, h, BAG_X0, BAG_Y0 + 2 * HOTBAR_PITCH + 13, text, 1, 150, 255, 90);
    made = anvil_deal(b->block[0], b->count[0], b->block[1], b->count[1], &d);
    ok = made && s->xp_level >= d.cost;
    bag_rect_bgr8(buf, w, h, ANVIL_UI_X, ANVIL_UI_Y, ANVIL_UI_W, ANVIL_UI_BTN_H, ok ? 96 : 60, ok ? 128 : 62,
                  ok ? 150 : 66);
    if (!made)
        return;
    hotbar_slot_draw_bgr8(buf, w, h, ANVIL_UI_X + ANVIL_UI_W - HOTBAR_PITCH, ANVIL_UI_Y - 2, d.out, atlas);
    hotbar_stack_draw_bgr8(buf, w, h, ANVIL_UI_X + ANVIL_UI_W - HOTBAR_PITCH, ANVIL_UI_Y - 2, d.out, d.count);
    font_draw_bgr8(buf, w, h, ANVIL_UI_X + 6, ANVIL_UI_Y + 3, b->block[1] == anvil_material(b->block[0]) ? "MEND" : "JOIN", 2, 255,
                   255, 255);
    snprintf(text, sizeof text, "COST %d", d.cost);
    font_draw_bgr8(buf, w, h, ANVIL_UI_X + 6, ANVIL_UI_Y + 20, text, 1, ok ? 150 : 170, ok ? 255 : 150,
                   ok ? 90 : 150);
}
