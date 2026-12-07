#ifndef TRADE_UI_H
#define TRADE_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "bag.h"
#include "hotbar.h"

/* vil- group (roadmap row 9-19): the trade panel on the bottom screen, open
 * while the player trades with a villager (L on one, survive_vill.c). Pure
 * C, so the PC tests run it.
 *
 * Over the bag's place: the villager's job at the top left, the last
 * trade's outcome at the top right (TRADED, NOT ENOUGH, NO ROOM), and its
 * offers (trade.h) as buttons three to a row (PLAY-7: up to six), each the cost's slot,
 * an arrow and the goods' slot; green when the player holds enough, grey
 * when not. Tapping a button makes the trade (trade_make()); a tap on the
 * hotbar chooses a slot and keeps the panel; any other tap shuts it (and
 * does what it would have, a tab's opening its panel). L again, the player
 * walking off (VILL_TRADE_REACH) or the villager gone shuts it too. */

#define TRADE_UI_X0 BAG_X0 /* 7: the first column's buttons */
#define TRADE_UI_Y0 BAG_Y0 /* 90: the first row's */
#define TRADE_UI_WIDTH 98 /* PLAY-7: three to a row (was two of 150) */
#define TRADE_UI_HEIGHT 50
#define TRADE_UI_GAP 6
#define TRADE_UI_COLS 3
#define TRADE_UI_COST_DX 3   /* in a button: the cost's slot (HOTBAR_PITCH wide) .. */
#define TRADE_UI_ARROW_DX 59 /* .. the arrow's tip .. */
#define TRADE_UI_GOODS_DX 62 /* .. the goods' slot */
#define TRADE_UI_ROWS ((TRADE_MAX + TRADE_UI_COLS - 1) / TRADE_UI_COLS)
#define TRADE_UI_TOP 68 /* the panel's top (under the hearts and the experience bar) */
#define TRADE_UI_R 92   /* the panel: warm brown */
#define TRADE_UI_G 66
#define TRADE_UI_B 44
#define TRADE_UI_OK_R 64 /* an offer the player holds enough for */
#define TRADE_UI_OK_G 128
#define TRADE_UI_OK_B 62
#define TRADE_UI_NO_R 82 /* one he does not */
#define TRADE_UI_NO_G 76
#define TRADE_UI_NO_B 70
#define TRADE_UI_NONE -1

typedef struct {
    bool open;
    int villager; /* its index in the world's animals */
    int job;      /* VILL_* */
    int last;     /* TRADE_DONE .. of the last tap on an offer, TRADE_UI_NONE none yet */
} TradeUi;

/* The game's one panel. */
TradeUi *trade_ui_get(void);

/* Open it for villager (an index) of job; nothing traded yet. */
void trade_ui_open(TradeUi *t, int villager, int job);

void trade_ui_close(TradeUi *t);

/* The offer (0 .. TRADE_MAX - 1) whose button is at (x, y), or -1. */
int trade_ui_offer_at(int x, int y);

/* A tap at (x, y) with the panel open: on an offer's button, make that
 * trade; on the panel elsewhere, nothing. True if the tap was on the panel
 * (taken), false if not (the caller sees to it). */
bool trade_ui_touch(TradeUi *t, Hotbar *hb, Bag *bag, bool creative, int x, int y);

/* mp-: in a game on a server, a tap on an offer sends it (send) instead
 * of making it; the server's answer makes it (netmobs.h). NULL: alone. */
void trade_ui_net(void (*send)(int villager, int offer));

/* Draw the panel while open (else nothing). */
void trade_ui_draw_bgr8(unsigned char *buf, int w, int h, const TradeUi *t, const Hotbar *hb, const Bag *bag,
                        bool creative, const uint32_t *atlas);

#endif
