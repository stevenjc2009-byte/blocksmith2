#include <math.h>
#include <string.h>

#include "block.h"
#include "bottom.h"
#include "chest.h"
#include "dropped.h"
#include "item.h"
#include "test.h"
#include "use.h"

/* Row 5-09: a chest's screen (chest.h) and its part in use.h: opening and
 * shutting it, when it shuts by itself, moving stacks between it, the
 * hotbar and the bag, and the bottom screen's taps while it is open. Its
 * drawing is test_chest_draw.c's. */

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

/* Where to tap: panel slot s, hotbar slot k, the buttons. */
static int sx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int sy(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }
static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
#define HY (HOTBAR_Y0 + P / 2)
#define CLOSE_X (CHEST_CLOSE_X + CHEST_CLOSE_W / 2)
#define CLOSE_Y (CHEST_CLOSE_Y + CHEST_CLOSE_H / 2)
#define TAB_X (BAG_TAB_X + BAG_TAB_W / 2)
#define TAB_Y (BAG_TAB_Y + BAG_TAB_H / 2)
#define SAVE_X (SAVEUI_X + SAVEUI_WIDTH / 2)
#define SAVE_Y (SAVEUI_Y + SAVEUI_HEIGHT / 2)
#define CRAFT_TX (CRAFT_TAB_X + CRAFT_TAB_W / 2)
#define CRAFT_TY (CRAFT_TAB_Y + CRAFT_TAB_H / 2)

static int touch(int x, int y)
{
    return chest_touch(&s_p.chest, &s_p.boxes, &s_p.bag, &s_p.hotbar, x, y);
}

static void test_open_close(void)
{
    Chest *c = &s_p.chest;
    Boxes *bs = &s_p.boxes;
    int i;

    parts_new();
    CHECK_EQ_INT(c->open || c->bag_view || c->held != CHEST_NONE, 0);
    CHECK_EQ_INT(chest_open(c, bs, 3, -4, 5), 1);
    CHECK_EQ_INT(c->open && c->x == 3 && c->y == -4 && c->z == 5, 1);
    CHECK_EQ_INT(box_at(bs, 3, -4, 5) != NULL, 1);
    /* Shut empty: its Box goes. */
    chest_close(c, bs);
    CHECK_EQ_INT(c->open, 0);
    CHECK_EQ_INT(box_at(bs, 3, -4, 5) == NULL, 1);
    /* Shut holding something: kept. */
    chest_open(c, bs, 3, -4, 5);
    box_at(bs, 3, -4, 5)->block[26] = BLOCK_DIRT;
    box_at(bs, 3, -4, 5)->count[26] = 1;
    chest_close(c, bs);
    CHECK_EQ_INT(box_at(bs, 3, -4, 5) != NULL, 1);
    /* Opened again: nothing held, the chest's own slots shown. */
    c->held = 4;
    c->bag_view = true;
    chest_open(c, bs, 3, -4, 5);
    CHECK_EQ_INT(c->held == CHEST_NONE && !c->bag_view, 1);
    /* Shutting a shut screen lets no Box go, even an empty one where it
     * last was. */
    chest_init(c);
    box_get(bs, 0, 0, 0);
    chest_close(c, bs);
    CHECK_EQ_INT(box_at(bs, 0, 0, 0) != NULL, 1);
    /* Nor does it take a tap, on a slot, CLOSE or BAG. */
    CHECK_EQ_INT(touch(sx(0), sy(0)) || touch(CLOSE_X, CLOSE_Y) || touch(TAB_X, TAB_Y), 0);
    CHECK_EQ_INT(c->held == CHEST_NONE && !c->bag_view, 1);
    /* BOX_MAX chests holding things: a new one does not open, an old one
     * does. */
    box_init(bs);
    for (i = 0; i < BOX_MAX; i++)
        box_get(bs, i, 1, 1);
    CHECK_EQ_INT(chest_open(c, bs, 900, 1, 1), 0);
    CHECK_EQ_INT(c->open, 0);
    CHECK_EQ_INT(chest_open(c, bs, 7, 1, 1), 1);
    /* CLOSE is its box, no wider or taller: a tap just past its right
     * or bottom edge leaves the chest open; its last corner shuts it. */
    touch(CHEST_CLOSE_X + CHEST_CLOSE_W, CLOSE_Y);
    touch(CLOSE_X, CHEST_CLOSE_Y + CHEST_CLOSE_H);
    CHECK_EQ_INT(c->open, 1);
    touch(CHEST_CLOSE_X + CHEST_CLOSE_W - 1, CHEST_CLOSE_Y + CHEST_CLOSE_H - 1);
    CHECK_EQ_INT(c->open, 0);
}

static void test_gone(void)
{
    Chest *c = &s_p.chest;

    parts_new();
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_AIR), 0); /* shut: never */
    chest_open(c, &s_p.boxes, 10, 20, 30);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_CHEST), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_CHEST_NORTH), 0); /* any way round */
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_AIR), 1);         /* broken */
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f, BLOCK_CRAFTING_TABLE), 1);
    /* CHEST_REACH from the player's middle (a block over the feet) to the
     * chest's, along each axis and across them. */
    CHECK_EQ_INT(chest_gone(c, 10.5f + 7.9f, 19.0f, 30.5f, BLOCK_CHEST), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f - 8.1f, 19.0f, 30.5f, BLOCK_CHEST), 1);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f - 7.9f, BLOCK_CHEST), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 19.0f, 30.5f + 8.1f, BLOCK_CHEST), 1);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 12.0f, 30.5f, BLOCK_CHEST), 0); /* middle 7.5 under */
    CHECK_EQ_INT(chest_gone(c, 10.5f, 11.4f, 30.5f, BLOCK_CHEST), 1);
    CHECK_EQ_INT(chest_gone(c, 10.5f, 27.4f, 30.5f, BLOCK_CHEST), 0); /* 7.9 over */
    CHECK_EQ_INT(chest_gone(c, 10.5f, 27.6f, 30.5f, BLOCK_CHEST), 1);
    CHECK_EQ_INT(chest_gone(c, 10.5f + 5.6f, 19.0f, 30.5f + 5.6f, BLOCK_CHEST), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f + 5.7f, 19.0f, 30.5f + 5.7f, BLOCK_CHEST), 1);
    /* all three at once: 8 / sqrt(3) is 4.62 */
    CHECK_EQ_INT(chest_gone(c, 10.5f + 4.6f, 19.5f + 4.6f, 30.5f + 4.6f, BLOCK_CHEST), 0);
    CHECK_EQ_INT(chest_gone(c, 10.5f + 4.7f, 19.5f + 4.7f, 30.5f + 4.7f, BLOCK_CHEST), 1);
}

static void test_moves(void)
{
    Chest *c = &s_p.chest;
    Hotbar *hb = &s_p.hotbar;
    Bag *bag = &s_p.bag;
    Box *b;

    parts_new();
    hb->block[0] = BLOCK_DIRT;
    hb->count[0] = 10;
    hb->chosen = 6;
    chest_open(c, &s_p.boxes, 1, 2, 3);
    b = box_at(&s_p.boxes, 1, 2, 3);
    /* Hotbar slot 0 to chest slot 13 (the second row's fifth). */
    CHECK_EQ_INT(touch(hx(0), HY), 1);
    CHECK_EQ_INT(c->held, CHEST_HOTBAR + 0);
    CHECK_EQ_INT(touch(sx(13), sy(13)), 1);
    CHECK_EQ_INT(c->held, CHEST_NONE);
    CHECK_EQ_INT(b->block[13] == BLOCK_DIRT && b->count[13] == 10, 1);
    CHECK_EQ_INT(hb->block[0] == BLOCK_AIR && hb->count[0] == 0, 1);
    CHECK_EQ_INT(hb->chosen, 6); /* taps move stacks: the chosen slot stays */
    /* The same slot twice, or a tap on nothing: let go, nothing moves. */
    touch(sx(13), sy(13));
    touch(sx(13), sy(13));
    CHECK_EQ_INT(c->held == CHEST_NONE && b->count[13] == 10, 1);
    touch(sx(13), sy(13));
    touch(160, 50);
    CHECK_EQ_INT(c->held == CHEST_NONE && b->count[13] == 10, 1);
    /* BAG shows the bag in the panel; what is held stays held. */
    touch(sx(13), sy(13));
    CHECK_EQ_INT(touch(TAB_X, TAB_Y), 1);
    CHECK_EQ_INT(c->bag_view && c->open && !bag->open, 1);
    CHECK_EQ_INT(c->held, 13);
    touch(sx(7), sy(7));
    CHECK_EQ_INT(bag->block[7] == BLOCK_DIRT && bag->count[7] == 10, 1);
    CHECK_EQ_INT(b->block[13] == BLOCK_AIR, 1);
    /* Bag to hotbar, then BAG again: the chest's slots. */
    touch(sx(7), sy(7));
    CHECK_EQ_INT(c->held, CHEST_BAG + 7);
    touch(hx(8), HY);
    CHECK_EQ_INT(hb->block[8] == BLOCK_DIRT && bag->block[7] == BLOCK_AIR, 1);
    touch(TAB_X, TAB_Y);
    CHECK_EQ_INT(c->bag_view, 0);
    /* The same kind joins as many as fit; anything else swaps. */
    b->block[0] = BLOCK_STONE;
    b->count[0] = 60;
    hb->block[1] = BLOCK_STONE;
    hb->count[1] = 10;
    touch(hx(1), HY);
    touch(sx(0), sy(0));
    CHECK_EQ_INT(b->count[0] == STACK_MAX && hb->count[1] == 70 - STACK_MAX, 1);
    b->block[2] = ITEM_STICK;
    b->count[2] = 2;
    touch(sx(2), sy(2));
    touch(hx(8), HY);
    CHECK_EQ_INT(hb->block[8] == ITEM_STICK && b->block[2] == BLOCK_DIRT && b->count[2] == 10, 1);
    /* CLOSE: shut, what it holds kept. */
    CHECK_EQ_INT(touch(CLOSE_X, CLOSE_Y), 1);
    CHECK_EQ_INT(c->open, 0);
    CHECK_EQ_INT(box_at(&s_p.boxes, 1, 2, 3) == b && b->count[0] == STACK_MAX, 1);
    /* Its Box gone (the chest broken): the tap is not the chest's. */
    chest_open(c, &s_p.boxes, 1, 2, 3);
    box_free(b);
    CHECK_EQ_INT(touch(hx(4), HY), 0);
}

static void test_bottom_taps(void)
{
    Chest *c = &s_p.chest;

    parts_new();
    s_p.hotbar.chosen = 0;
    use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules, BLOCK_CHEST, 4, 5, 6);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, SAVE_X, SAVE_Y), BOTTOM_SAVE); /* SAVE still saves */
    CHECK_EQ_INT(c->open, 1);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, TAB_X, TAB_Y), BOTTOM_NONE); /* BAG: the chest's view */
    CHECK_EQ_INT(c->open && c->bag_view && !s_p.bag.open, 1);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, hx(3), HY), BOTTOM_NONE);
    CHECK_EQ_INT(c->held == CHEST_HOTBAR + 3 && s_p.hotbar.chosen == 0, 1);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, CLOSE_X, CLOSE_Y), BOTTOM_NONE);
    CHECK_EQ_INT(c->open, 0);
    /* CRAFT shuts it and opens the 2 by 2. */
    use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules, BLOCK_CHEST, 4, 5, 6);
    CHECK_EQ_INT(bottom_touch(&s_p.bp, CRAFT_TX, CRAFT_TY), BOTTOM_NONE);
    CHECK_EQ_INT(!c->open && s_p.craft.open && !s_p.craft.table, 1);
    CHECK_EQ_INT(box_at(&s_p.boxes, 4, 5, 6) == NULL, 1); /* shut empty */
    /* Its Box gone: shut, and the tap is the hotbar's. */
    use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules, BLOCK_CHEST, 4, 5, 6);
    box_free(box_at(&s_p.boxes, 4, 5, 6));
    CHECK_EQ_INT(bottom_touch(&s_p.bp, hx(3), HY), BOTTOM_NONE);
    CHECK_EQ_INT(!c->open && s_p.hotbar.chosen == 3, 1);
    /* No chest given (bp.chest NULL): taps as before row 5-09. */
    s_p.bp.chest = NULL;
    CHECK_EQ_INT(bottom_touch(&s_p.bp, hx(5), HY), BOTTOM_NONE);
    CHECK_EQ_INT(s_p.hotbar.chosen, 5);
}

static void test_chest_use(void)
{
    Chest *c = &s_p.chest;
    int b;
    Box *x;

    parts_new();
    /* Only a chest, only in survival. */
    CHECK_EQ_INT(use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules,
                                BLOCK_CRAFTING_TABLE, 1, 1, 1), 0);
    CHECK_EQ_INT(use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules,
                                BLOCK_STONE, 1, 1, 1), 0);
    CHECK_EQ_INT(c->open, 0);
    for (b = BLOCK_CHEST; b <= BLOCK_CHEST_NORTH; b++) {
        chest_init(c);
        CHECK_EQ_INT(use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules,
                                    b, 1, 1, b), 1);
        CHECK_EQ_INT(c->open && c->z == b, 1);
    }
    s_p.rules.mode = GAMEMODE_CREATIVE;
    chest_init(c);
    CHECK_EQ_INT(use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules,
                                BLOCK_CHEST, 1, 1, 1), 0);
    CHECK_EQ_INT(c->open, 0);
    /* Opening shuts the grid (its items back), the bag and the chest
     * before (its empty Box let go). */
    parts_new();
    craft_open_table(&s_p.craft, &s_p.bag, 0, 0, 0);
    s_p.craft.cell[0] = BLOCK_PLANKS;
    s_p.bag.open = true;
    s_p.bag.held = 3;
    use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules, BLOCK_CHEST, 2, 2, 2);
    CHECK_EQ_INT(!s_p.craft.open && s_p.craft.cell[0] == BLOCK_AIR, 1);
    CHECK_EQ_INT(!s_p.bag.open && s_p.bag.held == BAG_NONE, 1);
    use_open_chest(c, &s_p.boxes, &s_p.craft, &s_p.hotbar, &s_p.bag, &s_p.rules, BLOCK_CHEST, 3, 3, 3);
    CHECK_EQ_INT(c->x == 3 && box_at(&s_p.boxes, 2, 2, 2) == NULL, 1);
    /* Broken in survival: what it held drops from its middle, its Box goes. */
    parts_new();
    dropped_init(&s_d);
    x = box_get(&s_p.boxes, 5, 6, 7);
    x->block[0] = BLOCK_STONE;
    x->count[0] = 12;
    x->block[26] = ITEM_STICK; /* the last slot too */
    x->count[26] = 3;
    CHECK_EQ_INT(use_chest_broke(&s_d, &s_p.boxes, &s_p.rules, 5, 6, 7, BLOCK_CHEST_WEST), 2);
    CHECK_EQ_INT(dropped_live(&s_d), 2);
    CHECK_EQ_INT(box_at(&s_p.boxes, 5, 6, 7) == NULL, 1);
    for (b = 0; b < DROPPED_MAX; b++)
        if (s_d.d[b].live)
            CHECK_EQ_INT(fabsf(s_d.d[b].x - 5.5f) < 0.01f && fabsf(s_d.d[b].z - 7.5f) < 0.01f &&
                             s_d.d[b].y > 6.0f && s_d.d[b].y < 7.0f &&
                             (s_d.d[b].id == BLOCK_STONE ? s_d.d[b].count == 12
                                                          : s_d.d[b].id == ITEM_STICK && s_d.d[b].count == 3),
                         1);
    /* In creative: nothing drops, the Box still goes. Not a chest, or no
     * Box: nothing at all. */
    s_p.rules.mode = GAMEMODE_CREATIVE;
    dropped_init(&s_d);
    box_get(&s_p.boxes, 5, 6, 7)->block[0] = BLOCK_STONE;
    box_at(&s_p.boxes, 5, 6, 7)->count[0] = 1;
    CHECK_EQ_INT(use_chest_broke(&s_d, &s_p.boxes, &s_p.rules, 5, 6, 7, BLOCK_CHEST), 0);
    CHECK_EQ_INT(dropped_live(&s_d) == 0 && box_at(&s_p.boxes, 5, 6, 7) == NULL, 1);
    s_p.rules.mode = GAMEMODE_SURVIVAL;
    box_get(&s_p.boxes, 5, 6, 7)->block[0] = BLOCK_STONE;
    box_at(&s_p.boxes, 5, 6, 7)->count[0] = 1;
    CHECK_EQ_INT(use_chest_broke(&s_d, &s_p.boxes, &s_p.rules, 5, 6, 7, BLOCK_STONE), 0);
    CHECK_EQ_INT(dropped_live(&s_d) == 0 && box_at(&s_p.boxes, 5, 6, 7) != NULL, 1);
    CHECK_EQ_INT(use_chest_broke(&s_d, &s_p.boxes, &s_p.rules, 9, 9, 9, BLOCK_CHEST), 0);
}

static bool s_wait;

static bool box_wait(const Chest *ch)
{
    return s_wait && ch->open;
}

/* mp-: on a server, a chest whose slots have not come takes no move
 * (BottomParts.box_wait): what it showed is the old copy; CLOSE still
 * shuts it. Once they come, moves go as ever. */
static void test_wait_taps(void)
{
    Chest *c = &s_p.chest;
    Box *b;

    parts_new();
    s_p.bp.box_wait = box_wait;
    s_wait = true;
    s_p.hotbar.block[0] = BLOCK_DIRT;
    s_p.hotbar.count[0] = 10;
    chest_open(c, &s_p.boxes, 1, 2, 3);
    b = box_at(&s_p.boxes, 1, 2, 3);
    bottom_touch(&s_p.bp, hx(0), HY);
    bottom_touch(&s_p.bp, sx(13), sy(13));
    CHECK_EQ_INT(b->count[13] == 0 && s_p.hotbar.count[0] == 10 && c->held == CHEST_NONE, 1);
    s_wait = false; /* they came */
    bottom_touch(&s_p.bp, hx(0), HY);
    bottom_touch(&s_p.bp, sx(13), sy(13));
    CHECK_EQ_INT(b->count[13] == 10 && s_p.hotbar.count[0] == 0, 1);
    s_wait = true;
    CHECK_EQ_INT(bottom_touch(&s_p.bp, CLOSE_X, CLOSE_Y), BOTTOM_NONE);
    CHECK_EQ_INT(c->open, 0);
    s_p.bp.box_wait = NULL;
}

void test_chest_ui(void)
{
    test_open_close();
    test_gone();
    test_moves();
    test_bottom_taps();
    test_chest_use();
    test_wait_taps();
}
