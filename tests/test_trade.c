#include <stdint.h>
#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "bottom.h"
#include "item.h"
#include "picker.h"
#include "test.h"
#include "tool.h"
#include "trade.h"
#include "trade_ui.h"
#include "vill.h"

/* vil- group (row 9-19): the villagers' trades (trade.h) and the panel
 * (trade_ui.h), alone and on the bottom screen (bottom.h). */

#define BW 320
#define BH 240

static Hotbar s_hb, s_hb0;
static Bag s_bag, s_bag0;

static void empty(void)
{
    int s;

    memset(&s_hb, 0, sizeof s_hb);
    bag_init(&s_bag);
    for (s = 0; s < HOTBAR_SLOTS; s++)
        s_hb.block[s] = BLOCK_AIR;
    for (s = 0; s < BAG_SLOTS; s++)
        s_bag.block[s] = BLOCK_AIR;
}

static void put_hb(int s, int id, int n)
{
    s_hb.block[s] = id;
    s_hb.count[s] = n;
}

static void put_bag(int s, int id, int n)
{
    s_bag.block[s] = id;
    s_bag.count[s] = n;
}

static void snap(void)
{
    s_hb0 = s_hb;
    s_bag0 = s_bag;
}

static int same(void)
{
    return memcmp(&s_hb, &s_hb0, sizeof s_hb) == 0 && memcmp(&s_bag, &s_bag0, sizeof s_bag) == 0;
}

static const TradeOffer *offer(int job, int k)
{
    int n;

    return &trade_offers(job, &n)[k];
}

static void trade_t_offers(void)
{
    int job, k, n, buys, sells;
    const TradeOffer *o;

    for (job = 0; job < VILL_JOBS; job++) {
        o = trade_offers(job, &n);
        CHECK_EQ_INT(o != NULL && n == (job == VILL_GROWER ? TRADE_MAX : 4), 1); /* PLAY-7: the grower six */
        buys = sells = 0;
        for (k = 0; k < n; k++) {
            CHECK_EQ_INT(o[k].cost_n > 0 && o[k].goods_n > 0 && o[k].cost != o[k].goods, 1);
            CHECK_EQ_INT(o[k].cost != BLOCK_AIR && o[k].goods != BLOCK_AIR, 1);
            CHECK_EQ_INT(o[k].cost == ITEM_EMERALD || o[k].goods == ITEM_EMERALD, 1);
            buys += o[k].goods == ITEM_EMERALD;
            sells += o[k].cost == ITEM_EMERALD;
        }
        CHECK_EQ_INT(buys > 0 && sells > 0, 1); /* emeralds both ways at every job */
    }
    CHECK_EQ_INT(trade_offers(VILL_JOBS, &n) == NULL && n == 0, 1);
    CHECK_EQ_INT(trade_offers(-1, &n) == NULL && n == 0, 1);
}

static void trade_t_survival(void)
{
    int s;
    const TradeOffer *bucket = offer(VILL_FORGER, 2), *sword = offer(VILL_FORGER, 3);

    CHECK_EQ_INT(bucket->cost == ITEM_EMERALD && bucket->cost_n == 2 && bucket->goods == ITEM_BUCKET, 1);
    /* Too few emeralds: refused, nothing taken, nothing given. */
    empty();
    put_bag(4, ITEM_EMERALD, 1);
    snap();
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, bucket), 0);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, bucket), TRADE_SHORT);
    CHECK_EQ_INT(same(), 1);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_BUCKET), 0);
    /* Just enough, one in the bag and one in the hotbar: both taken. */
    put_hb(3, ITEM_EMERALD, 1);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, false, bucket), 1);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, bucket), TRADE_DONE);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_EMERALD), 0);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_BUCKET), 1);
    /* The bag's first: 3 from the bag's 3, the hotbar's 3 kept. */
    empty();
    put_bag(5, ITEM_EMERALD, 3);
    put_hb(0, ITEM_EMERALD, 3);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, offer(VILL_SCRIBE, 2)), TRADE_DONE);
    CHECK_EQ_INT(s_bag.block[5] != ITEM_EMERALD && s_hb.block[0] == ITEM_EMERALD && s_hb.count[0] == 3, 1);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_LAPIS_LAZULI), 6);
    /* The right goods, as many as the offer says, each way. */
    empty();
    put_hb(0, ITEM_EMERALD, 1);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, offer(VILL_GROWER, 1)), TRADE_DONE);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_BREAD), 6);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_EMERALD), 0);
    put_bag(0, BLOCK_WOOL_WHITE, 20);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, offer(VILL_HERDER, 0)), TRADE_DONE);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, BLOCK_WOOL_WHITE), 4);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_EMERALD), 1);
    /* A tool comes whole. */
    empty();
    put_hb(1, ITEM_EMERALD, 6);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, sword), TRADE_DONE);
    CHECK_EQ_INT(trade_have(&s_hb, &s_bag, ITEM_IRON_SWORD), tool_uses(ITEM_IRON_SWORD));
    /* No room for the goods once the cost is gone: both as they were. */
    empty();
    for (s = 0; s < HOTBAR_SLOTS; s++)
        put_hb(s, ITEM_IRON_SWORD, tool_uses(ITEM_IRON_SWORD));
    for (s = 0; s < BAG_SLOTS; s++)
        put_bag(s, ITEM_IRON_SWORD, tool_uses(ITEM_IRON_SWORD));
    put_hb(2, ITEM_EMERALD, 2);
    snap();
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, offer(VILL_GROWER, 1)), TRADE_FULL);
    CHECK_EQ_INT(same(), 1);
    /* One emerald: its slot comes free, the bread goes there. */
    s_hb.count[2] = 1;
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, false, offer(VILL_GROWER, 1)), TRADE_DONE);
    CHECK_EQ_INT(s_hb.block[2] == ITEM_BREAD && s_hb.count[2] == 6, 1);
}

static void trade_t_creative(void)
{
    int s;
    const TradeOffer *sword = offer(VILL_FORGER, 3);

    /* One emerald held is enough; nothing taken; the goods as the picker gives them. */
    empty();
    put_hb(2, ITEM_EMERALD, 1);
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, true, sword), 1);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, sword), TRADE_DONE);
    CHECK_EQ_INT(s_hb.block[2] == ITEM_EMERALD && s_hb.count[2] == 1, 1);
    CHECK_EQ_INT(s_hb.block[0] == ITEM_IRON_SWORD && s_hb.count[0] == picker_stack(ITEM_IRON_SWORD), 1);
    /* Already held: no second one. */
    snap();
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, sword), TRADE_DONE);
    CHECK_EQ_INT(same(), 1);
    /* None held: refused. */
    empty();
    snap();
    CHECK_EQ_INT(trade_can(&s_hb, &s_bag, true, sword), 0);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, sword), TRADE_SHORT);
    CHECK_EQ_INT(same(), 1);
    /* The hotbar full: into the bag. Everything full: no room. */
    for (s = 0; s < HOTBAR_SLOTS; s++)
        put_hb(s, BLOCK_STONE, 1);
    put_hb(4, ITEM_EMERALD, 1);
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, offer(VILL_GROWER, 1)), TRADE_DONE);
    CHECK_EQ_INT(s_bag.block[0] == ITEM_BREAD && s_bag.count[0] == picker_stack(ITEM_BREAD), 1);
    for (s = 0; s < BAG_SLOTS; s++)
        put_bag(s, BLOCK_DIRT, 1);
    snap();
    CHECK_EQ_INT(trade_make(&s_hb, &s_bag, true, offer(VILL_GROWER, 2)), TRADE_FULL);
    CHECK_EQ_INT(same(), 1);
}

static int bx(int k) { return TRADE_UI_X0 + (k % TRADE_UI_COLS) * (TRADE_UI_WIDTH + TRADE_UI_GAP) + TRADE_UI_WIDTH / 2; }
static int by(int k) { return TRADE_UI_Y0 + (k / TRADE_UI_COLS) * (TRADE_UI_HEIGHT + TRADE_UI_GAP) + TRADE_UI_HEIGHT / 2; }
static int hx(int k) { return HOTBAR_X0 + k * HOTBAR_PITCH + HOTBAR_PITCH / 2; }
static int hy(void) { return HOTBAR_Y0 + HOTBAR_PITCH / 2; }

static void trade_t_panel(void)
{
    TradeUi t;
    int k;

    for (k = 0; k < TRADE_MAX; k++)
        CHECK_EQ_INT(trade_ui_offer_at(bx(k), by(k)), k);
    CHECK_EQ_INT(trade_ui_offer_at(TRADE_UI_X0 + TRADE_UI_WIDTH + TRADE_UI_GAP / 2, by(0)), -1); /* between */
    CHECK_EQ_INT(trade_ui_offer_at(bx(0), TRADE_UI_Y0 - 1), -1);
    CHECK_EQ_INT(trade_ui_offer_at(hx(0), hy()), -1);
    empty();
    put_hb(0, ITEM_EMERALD, 1);
    trade_ui_open(&t, 3, VILL_GROWER);
    CHECK_EQ_INT(t.open && t.villager == 3 && t.job == VILL_GROWER && t.last == TRADE_UI_NONE, 1);
    CHECK_EQ_INT(trade_ui_touch(&t, &s_hb, &s_bag, false, bx(1), by(1)), 1); /* 1 emerald: 6 bread */
    CHECK_EQ_INT(t.last == TRADE_DONE && trade_have(&s_hb, &s_bag, ITEM_BREAD) == 6, 1);
    CHECK_EQ_INT(trade_ui_touch(&t, &s_hb, &s_bag, false, bx(1), by(1)), 1);
    CHECK_EQ_INT(t.last, TRADE_SHORT);
    snap();
    CHECK_EQ_INT(trade_ui_touch(&t, &s_hb, &s_bag, false, bx(0), TRADE_UI_TOP + 2), 1); /* the panel: taken */
    CHECK_EQ_INT(trade_ui_touch(&t, &s_hb, &s_bag, false, hx(0), hy()), 0); /* the hotbar: not */
    CHECK_EQ_INT(same() && t.last == TRADE_SHORT, 1);
    trade_ui_close(&t);
    CHECK_EQ_INT(trade_ui_touch(&t, &s_hb, &s_bag, false, bx(1), by(1)), 0);
    CHECK_EQ_INT(same(), 1);
}

typedef struct {
    Settings settings;
    GameRules rules;
    Hotbar hotbar;
    Bag bag;
    Picker picker;
    Survival survival;
    Craft craft;
    Chest chest;
    Boxes boxes;
    BottomParts bp;
} Parts;

static Parts s_p;
static unsigned char s_pic[BW * BH * 3], s_ref[BW * BH * 3];
static uint32_t s_atlas[BLOCKTEX_TEXELS];

static void parts_new(Parts *p)
{
    settings_init(&p->settings);
    p->rules.mode = GAMEMODE_SURVIVAL;
    p->rules.death = DEATH_NORMAL;
    hotbar_init(&p->hotbar);
    bag_init(&p->bag);
    picker_init(&p->picker);
    survival_init(&p->survival, 64.0f);
    craft_init(&p->craft);
    chest_init(&p->chest);
    box_init(&p->boxes);
    p->bp.settings = &p->settings;
    p->bp.rules = &p->rules;
    p->bp.hotbar = &p->hotbar;
    p->bp.bag = &p->bag;
    p->bp.picker = &p->picker;
    p->bp.survival = &p->survival;
    p->bp.atlas = s_atlas;
    p->bp.craft = &p->craft;
    p->bp.chest = &p->chest;
    p->bp.boxes = &p->boxes;
    p->bp.map = NULL;
}

/* On the bottom screen: a tap on an offer trades, one on the hotbar picks a
 * slot and keeps the panel, any other (BAG's tab) shuts it and does its own. */
static void trade_t_bottom(void)
{
    TradeUi *t = trade_ui_get();

    parts_new(&s_p);
    s_p.hotbar.block[6] = ITEM_EMERALD;
    s_p.hotbar.count[6] = 2;
    memset(s_ref, 7, sizeof s_ref);
    bottom_draw_bgr8(s_ref, BW, BH, &s_p.bp, SAVEUI_NONE, 30);
    trade_ui_open(t, 0, VILL_FORGER);
    memset(s_pic, 7, sizeof s_pic);
    bottom_draw_bgr8(s_pic, BW, BH, &s_p.bp, SAVEUI_NONE, 30);
    CHECK_EQ_INT(memcmp(s_pic, s_ref, sizeof s_pic) != 0, 1); /* the panel shows */
    CHECK_EQ_INT(bottom_touch(&s_p.bp, bx(2), by(2)), BOTTOM_NONE); /* 2 emeralds: a bucket */
    CHECK_EQ_INT(t->open && t->last == TRADE_DONE, 1);
    CHECK_EQ_INT(trade_have(&s_p.hotbar, &s_p.bag, ITEM_BUCKET) == 1 &&
                     trade_have(&s_p.hotbar, &s_p.bag, ITEM_EMERALD) == 0, 1);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, hx(4), hy()), BOTTOM_NONE);
    CHECK_EQ_INT(t->open && s_p.hotbar.chosen == 4, 1);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, BAG_TAB_X + BAG_TAB_W / 2, BAG_TAB_Y + BAG_TAB_H / 2), BOTTOM_NONE);
    CHECK_EQ_INT(!t->open && s_p.bag.open, 1);
    trade_ui_close(t); /* the one panel: shut for the tests after */
}

void test_trade(void)
{
    trade_t_offers();
    trade_t_survival();
    trade_t_creative();
    trade_t_panel();
    trade_t_bottom();
}
