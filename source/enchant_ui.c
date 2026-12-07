#include "enchant_ui.h"

#include <stdio.h>

#include "achieve.h"
#include "block.h"
#include "enchant.h"
#include "font.h"
#include "tool.h"
#include "xp.h"

/* An enchanting table's screen (enchant_ui.h). */

int enchant_ui_slot(int cell)
{
    return cell == ENCHANT_UI_TOOL_CELL ? 0 : CHEST_NONE;
}

bool enchant_ui_slot_ok(int id)
{
    return id == BLOCK_AIR || ench_can(id); /* swd-: the iron pickaxe too */
}

static int offer_y(int k)
{
    return BAG_Y0 + k * HOTBAR_PITCH + 2;
}

int enchant_ui_offer_at(int x, int y)
{
    int k;

    for (k = 0; k < ENCH_OFFERS; k++)
        if (x >= ENCHANT_UI_X && x < ENCHANT_UI_X + ENCHANT_UI_W && y >= offer_y(k) &&
            y < offer_y(k) + ENCHANT_UI_H)
            return k;
    return -1;
}

/* The table open's Box, its own slots shown; else NULL. */
static Box *table_box(const Chest *c, Boxes *bs)
{
    return c->open && c->table && !c->bag_view ? box_at(bs, c->x, c->y, c->z) : NULL;
}

bool enchant_ui_touch(Chest *c, Boxes *bs, Survival *s, int x, int y)
{
    Box *b = table_box(c, bs);
    EnchOffer o[ENCH_OFFERS];
    int k = enchant_ui_offer_at(x, y), n;

    if (b == NULL || k < 0)
        return false;
    c->held = CHEST_NONE;
    n = ench_offers(b->block[0], c->x, c->y, c->z, s->xp_level, o);
    if (k < n && xp_spend(s, o[k].cost)) {
        b->block[0] = ench_apply(b->block[0], o[k].kind, o[k].level); /* its uses stay */
        achieve_earn(achieve_live(), ACHIEVE_ENCHANT); /* MECH-26 */
    }
    return true;
}

void enchant_ui_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs,
                          const Survival *s, const uint32_t *atlas)
{
    const Box *b = table_box(c, bs);
    EnchOffer o[ENCH_OFFERS];
    char text[32];
    int k, n, x0 = BAG_X0 + (ENCHANT_UI_TOOL_CELL % BAG_COLS) * HOTBAR_PITCH;
    int y0 = BAG_Y0 + (ENCHANT_UI_TOOL_CELL / BAG_COLS) * HOTBAR_PITCH;

    if (b == NULL)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD,
                  BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD, BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD,
                  ENCHANT_UI_R, ENCHANT_UI_G, ENCHANT_UI_B);
    hotbar_slot_draw_bgr8(buf, w, h, x0, y0, b->block[0], atlas);
    hotbar_stack_draw_bgr8(buf, w, h, x0, y0, b->block[0], b->count[0]);
    if (c->held == 0)
        bag_gold_bgr8(buf, w, h, x0, y0);
    snprintf(text, sizeof text, "LEVEL %d", s->xp_level);
    font_draw_bgr8(buf, w, h, ENCHANT_UI_LEVEL_X, ENCHANT_UI_LEVEL_Y, text, 1, 150, 255, 90);
    n = ench_offers(b->block[0], c->x, c->y, c->z, s->xp_level, o);
    for (k = 0; k < ENCH_OFFERS; k++) {
        bool ok = k < n && s->xp_level >= o[k].cost;

        if (ok)
            bag_rect_bgr8(buf, w, h, ENCHANT_UI_X, offer_y(k), ENCHANT_UI_W, ENCHANT_UI_H,
                          ENCHANT_UI_OK_R, ENCHANT_UI_OK_G, ENCHANT_UI_OK_B);
        else
            bag_rect_bgr8(buf, w, h, ENCHANT_UI_X, offer_y(k), ENCHANT_UI_W, ENCHANT_UI_H,
                          ENCHANT_UI_NO_R, ENCHANT_UI_NO_G, ENCHANT_UI_NO_B);
        if (k >= n)
            continue;
        ench_label(o[k].kind, o[k].level, text, sizeof text);
        font_draw_bgr8(buf, w, h, ENCHANT_UI_X + 6, offer_y(k) + 3, text, 2, 255, 255,
                       255);
        snprintf(text, sizeof text, "COST %d", o[k].cost);
        font_draw_bgr8(buf, w, h, ENCHANT_UI_X + 6, offer_y(k) + 20, text, 1, ok ? 150 : 170,
                       ok ? 255 : 150, ok ? 90 : 150);
    }
}
