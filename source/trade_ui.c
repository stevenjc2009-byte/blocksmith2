#include "trade_ui.h"

#include "font.h"
#include "trade.h"
#include "vill.h"

/* vil- group: the trade panel (trade_ui.h). */

static TradeUi s_ui = { false, 0, 0, TRADE_UI_NONE };
static void (*s_net)(int villager, int offer); /* mp-: on a server (trade_ui_net()) */

void trade_ui_net(void (*send)(int villager, int offer))
{
    s_net = send;
}

TradeUi *trade_ui_get(void)
{
    return &s_ui;
}

void trade_ui_open(TradeUi *t, int villager, int job)
{
    t->open = true;
    t->villager = villager;
    t->job = job;
    t->last = TRADE_UI_NONE;
}

void trade_ui_close(TradeUi *t)
{
    t->open = false;
    t->last = TRADE_UI_NONE;
}

static int button_x(int k)
{
    return TRADE_UI_X0 + (k % TRADE_UI_COLS) * (TRADE_UI_WIDTH + TRADE_UI_GAP);
}

static int button_y(int k)
{
    return TRADE_UI_Y0 + (k / TRADE_UI_COLS) * (TRADE_UI_HEIGHT + TRADE_UI_GAP);
}

int trade_ui_offer_at(int x, int y)
{
    int k;

    for (k = 0; k < TRADE_MAX; k++)
        if (x >= button_x(k) && x < button_x(k) + TRADE_UI_WIDTH && y >= button_y(k) &&
            y < button_y(k) + TRADE_UI_HEIGHT)
            return k;
    return -1;
}

/* Is (x, y) on the panel (its background round the buttons)? */
static bool on_panel(int x, int y)
{
    return x >= BAG_X0 - BAG_PAD && x < 320 - BAG_X0 + BAG_PAD && y >= TRADE_UI_TOP &&
           y < TRADE_UI_Y0 + TRADE_UI_ROWS * (TRADE_UI_HEIGHT + TRADE_UI_GAP) - TRADE_UI_GAP + BAG_PAD;
}

bool trade_ui_touch(TradeUi *t, Hotbar *hb, Bag *bag, bool creative, int x, int y)
{
    int k = trade_ui_offer_at(x, y), n;
    const TradeOffer *o = trade_offers(t->job, &n);

    if (!t->open)
        return false;
    if (k >= 0 && k < n && s_net) {
        s_net(t->villager, k); /* the server makes it: netmobs_event() */
        return true;
    }
    if (k >= 0 && k < n) {
        t->last = trade_make(hb, bag, creative, &o[k]);
        return true;
    }
    return on_panel(x, y);
}

/* An arrow pointing right, its tip at (x, y). */
static void arrow(unsigned char *buf, int w, int h, int x, int y)
{
    int k;

    bag_rect_bgr8(buf, w, h, x - 22, y - 2, 16, 4, 240, 230, 200);
    for (k = 0; k < 6; k++) /* the head: narrowing columns */
        bag_rect_bgr8(buf, w, h, x - 6 + k, y - 6 + k, 1, 12 - 2 * k, 240, 230, 200);
}

void trade_ui_draw_bgr8(unsigned char *buf, int w, int h, const TradeUi *t, const Hotbar *hb, const Bag *bag,
                        bool creative, const uint32_t *atlas)
{
    static const char *const k_last[] = { "TRADED", "NOT ENOUGH", "NO ROOM" };
    int k, n, bottom = TRADE_UI_Y0 + TRADE_UI_ROWS * (TRADE_UI_HEIGHT + TRADE_UI_GAP) - TRADE_UI_GAP + BAG_PAD;
    const TradeOffer *o = trade_offers(t->job, &n);

    if (!t->open)
        return;
    bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, TRADE_UI_TOP, 320 - 2 * (BAG_X0 - BAG_PAD),
                  bottom - TRADE_UI_TOP, TRADE_UI_R, TRADE_UI_G, TRADE_UI_B);
    font_draw_bgr8(buf, w, h, BAG_X0 + 4, TRADE_UI_TOP + 5, vill_job_name(t->job), 2, 255, 236, 180);
    if (t->last >= TRADE_DONE && t->last <= TRADE_FULL) {
        const char *s = k_last[t->last];

        font_draw_bgr8(buf, w, h, 320 - BAG_X0 - 4 - font_text_width(s, 1), TRADE_UI_TOP + 9, s, 1,
                       t->last == TRADE_DONE ? 150 : 255, t->last == TRADE_DONE ? 255 : 150,
                       t->last == TRADE_DONE ? 120 : 110);
    }
    for (k = 0; k < n; k++) {
        int x = button_x(k), y = button_y(k);
        bool ok = trade_can(hb, bag, creative, &o[k]);

        if (ok)
            bag_rect_bgr8(buf, w, h, x, y, TRADE_UI_WIDTH, TRADE_UI_HEIGHT, TRADE_UI_OK_R, TRADE_UI_OK_G, TRADE_UI_OK_B);
        else
            bag_rect_bgr8(buf, w, h, x, y, TRADE_UI_WIDTH, TRADE_UI_HEIGHT, TRADE_UI_NO_R, TRADE_UI_NO_G, TRADE_UI_NO_B);
        hotbar_slot_draw_bgr8(buf, w, h, x + TRADE_UI_COST_DX, y + 8, o[k].cost, atlas);
        hotbar_count_draw_bgr8(buf, w, h, x + TRADE_UI_COST_DX, y + 8, o[k].cost_n);
        arrow(buf, w, h, x + TRADE_UI_ARROW_DX, y + 25);
        hotbar_slot_draw_bgr8(buf, w, h, x + TRADE_UI_GOODS_DX, y + 8, o[k].goods, atlas);
        hotbar_count_draw_bgr8(buf, w, h, x + TRADE_UI_GOODS_DX, y + 8, o[k].goods_n);
    }
}
