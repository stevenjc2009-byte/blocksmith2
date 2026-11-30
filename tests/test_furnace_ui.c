#include <math.h>

#include "block.h"
#include "bottom.h"
#include "chest.h"
#include "dropped.h"
#include "furnace.h"
#include "furnace_ui.h"
#include "item.h"
#include "test.h"
#include "use.h"

/* Row 5-09 (third part): a furnace's screen, the chest's (chest.h) with
 * its three slots on a grey panel: opening it, the taps that reach those
 * slots, the moves its slots refuse, its drawing (FURNACE, the panel, the
 * flame and the arrow), and what drops when it is broken. */

#define P HOTBAR_PITCH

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
static Dropped s_d;

/* s_p in a survival world, every slot empty, nothing open. */
static void parts_new(void)
{
    Parts *p = &s_p;
    int k;

    settings_init(&p->settings);
    p->rules.mode = GAMEMODE_SURVIVAL;
    p->rules.death = DEATH_NORMAL;
    hotbar_init(&p->hotbar);
    for (k = 0; k < HOTBAR_SLOTS; k++) {
        p->hotbar.block[k] = BLOCK_AIR;
        p->hotbar.count[k] = 0;
    }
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
    p->bp.atlas = NULL;
    p->bp.craft = &p->craft;
    p->bp.chest = &p->chest;
    p->bp.boxes = &p->boxes;
    p->bp.map = NULL; /* row 7-04: no map here */
}

static bool open_at(int block, int x, int y, int z)
{
    return use_open_chest(&s_p.chest, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules, block,
                          x, y, z);
}

/* Where to tap: panel place s, hotbar slot k. */
static int sx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int sy(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }
static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
#define HY (HOTBAR_Y0 + P / 2)
#define TAB_X (BAG_TAB_X + BAG_TAB_W / 2)
#define TAB_Y (BAG_TAB_Y + BAG_TAB_H / 2)

static int touch(int x, int y)
{
    return chest_touch(&s_p.chest, &s_p.boxes, &s_p.bag, &s_p.hotbar, x, y);
}

/* Furnace slot s's cell tapped, then hotbar slot k (or the other way). */
static void slot_to_hotbar(int s, int k)
{
    touch(sx(furnace_ui_cell(s)), sy(furnace_ui_cell(s)));
    touch(hx(k), HY);
}

static void hotbar_to_slot(int k, int s)
{
    touch(hx(k), HY);
    touch(sx(furnace_ui_cell(s)), sy(furnace_ui_cell(s)));
}

static void put(int k, int id, int n)
{
    s_p.hotbar.block[k] = id;
    s_p.hotbar.count[k] = n;
}

static int hb_has(int k, int id, int n)
{
    return s_p.hotbar.block[k] == id && s_p.hotbar.count[k] == n;
}

static int box_has(const Box *b, int s, int id, int n)
{
    return b->block[s] == id && b->count[s] == n;
}

static void test_open(void)
{
    Chest *c = &s_p.chest;
    int b;

    parts_new();
    for (b = BLOCK_FURNACE; b <= BLOCK_FURNACE_NORTH; b++) {
        chest_init(c);
        CHECK_EQ_INT(open_at(b, 1, 2, b), 1);
        CHECK_EQ_INT(c->open && c->oven && c->z == b, 1);
    }
    chest_init(c); /* shut, and no furnace's screen left over */
    CHECK_EQ_INT(c->open || c->oven, 0);
    /* A chest after it: a chest's screen. */
    CHECK_EQ_INT(open_at(BLOCK_CHEST, 1, 2, 3), 1);
    CHECK_EQ_INT(c->open && !c->oven, 1);
    /* Creative: neither opens. */
    s_p.rules.mode = GAMEMODE_CREATIVE;
    chest_init(c);
    CHECK_EQ_INT(open_at(BLOCK_FURNACE, 1, 2, 3), 0);
    CHECK_EQ_INT(c->open || c->oven, 0);
    /* Shut by itself when its block is no furnace; a chest's when its is
     * no chest. */
    parts_new();
    open_at(BLOCK_FURNACE_SOUTH, 10, 20, 30);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_FURNACE), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_FURNACE_NORTH), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_CHEST), 1);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_AIR), 1);
    CHECK_EQ_INT(chest_gone(c, 10.5f + 8.1f, 19.0f, 30.5f, BLOCK_FURNACE), 1);
    open_at(BLOCK_CHEST, 10, 20, 30);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_FURNACE), 1);
}

static void test_taps(void)
{
    Chest *c = &s_p.chest;
    int cell, held = 0, none = 0;

    parts_new();
    open_at(BLOCK_FURNACE, 1, 2, 3);
    /* Each of its three places holds its slot; the others hold nothing. */
    for (cell = 0; cell < BAG_SLOTS; cell++) {
        c->held = CHEST_NONE;
        CHECK_EQ_INT(touch(sx(cell), sy(cell)), 1);
        if (c->held != CHEST_NONE)
            held++;
        else
            none++;
    }
    CHECK_EQ_INT(held == FURNACE_SLOTS && none == BAG_SLOTS - FURNACE_SLOTS, 1);
    c->held = CHEST_NONE;
    touch(sx(FURNACE_UI_IN_CELL), sy(FURNACE_UI_IN_CELL));
    CHECK_EQ_INT(c->held, FURNACE_IN);
    c->held = CHEST_NONE;
    touch(sx(FURNACE_UI_FUEL_CELL), sy(FURNACE_UI_FUEL_CELL));
    CHECK_EQ_INT(c->held, FURNACE_FUEL);
    c->held = CHEST_NONE;
    touch(sx(FURNACE_UI_OUT_CELL), sy(FURNACE_UI_OUT_CELL));
    CHECK_EQ_INT(c->held, FURNACE_OUT);
    /* A place holding nothing lets go of what was held. */
    touch(sx(0), sy(0));
    CHECK_EQ_INT(c->held, CHEST_NONE);
    CHECK_EQ_INT(furnace_ui_slot(FURNACE_UI_FUEL_CELL), FURNACE_FUEL);
    CHECK_EQ_INT(furnace_ui_slot(-1) == -1 && furnace_ui_slot(BAG_SLOTS) == -1, 1);
    /* BAG: the panel's places are the bag's again. */
    touch(TAB_X, TAB_Y);
    touch(sx(FURNACE_UI_IN_CELL), sy(FURNACE_UI_IN_CELL));
    CHECK_EQ_INT(c->held, CHEST_BAG + FURNACE_UI_IN_CELL);
}

static void test_moves(void)
{
    Box *b;

    parts_new();
    open_at(BLOCK_FURNACE, 1, 2, 3);
    b = box_at(&s_p.boxes, 1, 2, 3);
    /* Anything in to cook; only what burns as fuel. */
    put(0, BLOCK_COBBLESTONE, 10);
    hotbar_to_slot(0, FURNACE_IN);
    CHECK_EQ_INT(box_has(b, FURNACE_IN, BLOCK_COBBLESTONE, 10) && hb_has(0, BLOCK_AIR, 0), 1);
    put(1, BLOCK_DIRT, 5);
    hotbar_to_slot(1, FURNACE_FUEL);
    CHECK_EQ_INT(box_has(b, FURNACE_FUEL, BLOCK_AIR, 0) && hb_has(1, BLOCK_DIRT, 5), 1);
    CHECK_EQ_INT(s_p.chest.held, CHEST_NONE); /* refused: let go */
    put(2, BLOCK_PLANKS, 5);
    hotbar_to_slot(2, FURNACE_FUEL);
    CHECK_EQ_INT(box_has(b, FURNACE_FUEL, BLOCK_PLANKS, 5) && hb_has(2, BLOCK_AIR, 0), 1);
    /* The fuel swapped for more fuel, not for what does not burn; from in
     * to fuel only what burns. */
    put(3, ITEM_STICK, 2);
    hotbar_to_slot(3, FURNACE_FUEL);
    CHECK_EQ_INT(box_has(b, FURNACE_FUEL, ITEM_STICK, 2) && hb_has(3, BLOCK_PLANKS, 5), 1);
    hotbar_to_slot(1, FURNACE_FUEL);
    CHECK_EQ_INT(box_has(b, FURNACE_FUEL, ITEM_STICK, 2) && hb_has(1, BLOCK_DIRT, 5), 1);
    touch(sx(FURNACE_UI_IN_CELL), sy(FURNACE_UI_IN_CELL));
    touch(sx(FURNACE_UI_FUEL_CELL), sy(FURNACE_UI_FUEL_CELL));
    CHECK_EQ_INT(box_has(b, FURNACE_IN, BLOCK_COBBLESTONE, 10), 1);
    CHECK_EQ_INT(box_has(b, FURNACE_FUEL, ITEM_STICK, 2), 1);
    /* Nothing goes into what came out: not put, not swapped, not added. */
    b->block[FURNACE_OUT] = BLOCK_STONE;
    b->count[FURNACE_OUT] = 3;
    put(4, BLOCK_STONE, 10);
    hotbar_to_slot(4, FURNACE_OUT);
    CHECK_EQ_INT(box_has(b, FURNACE_OUT, BLOCK_STONE, 3) && hb_has(4, BLOCK_STONE, 10), 1);
    slot_to_hotbar(FURNACE_OUT, 1); /* dirt there: a swap */
    CHECK_EQ_INT(box_has(b, FURNACE_OUT, BLOCK_STONE, 3) && hb_has(1, BLOCK_DIRT, 5), 1);
    /* Taken out: into an empty slot, or as many as fit on the same. */
    put(5, BLOCK_STONE, STACK_MAX - 2);
    slot_to_hotbar(FURNACE_OUT, 5);
    CHECK_EQ_INT(box_has(b, FURNACE_OUT, BLOCK_STONE, 1) && hb_has(5, BLOCK_STONE, STACK_MAX), 1);
    slot_to_hotbar(FURNACE_OUT, 6);
    CHECK_EQ_INT(box_has(b, FURNACE_OUT, BLOCK_AIR, 0) && hb_has(6, BLOCK_STONE, 1), 1);
    slot_to_hotbar(FURNACE_FUEL, 7);
    CHECK_EQ_INT(box_has(b, FURNACE_FUEL, BLOCK_AIR, 0) && hb_has(7, ITEM_STICK, 2), 1);
    /* Hotbar to hotbar: no furnace rule. */
    touch(hx(1), HY);
    touch(hx(8), HY);
    CHECK_EQ_INT(hb_has(8, BLOCK_DIRT, 5), 1);
}

static void test_broken(void)
{
    Box *x;
    int i, seen = 0;

    parts_new();
    dropped_init(&s_d);
    x = box_get(&s_p.boxes, 5, 6, 7);
    x->block[FURNACE_IN] = BLOCK_COBBLESTONE;
    x->count[FURNACE_IN] = 5;
    x->block[FURNACE_FUEL] = BLOCK_PLANKS;
    x->count[FURNACE_FUEL] = 2;
    x->block[FURNACE_OUT] = BLOCK_STONE;
    x->count[FURNACE_OUT] = 3;
    x->burn = x->burn_max = 15000;
    CHECK_EQ_INT(use_chest_broke(&s_d, &s_p.boxes, &s_p.rules, 5, 6, 7, BLOCK_FURNACE_NORTH), 3);
    CHECK_EQ_INT(box_at(&s_p.boxes, 5, 6, 7) == NULL, 1);
    for (i = 0; i < DROPPED_MAX; i++)
        if (s_d.d[i].live)
            seen |= (s_d.d[i].id == BLOCK_COBBLESTONE && s_d.d[i].count == 5) * 1 |
                    (s_d.d[i].id == BLOCK_PLANKS && s_d.d[i].count == 2) * 2 |
                    (s_d.d[i].id == BLOCK_STONE && s_d.d[i].count == 3) * 4;
    CHECK_EQ_INT(seen, 7);
    CHECK_EQ_INT(dropped_live(&s_d), 3);
}

void test_furnace_ui(void)
{
    test_open();
    test_taps();
    test_moves();
    test_broken();
}
