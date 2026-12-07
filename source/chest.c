#include "chest.h"

#include "anvil_ui.h"
#include "block.h"
#include "brew_ui.h"
#include "enchant_ui.h"
#include "font.h"
#include "furnace.h"
#include "furnace_ui.h"
#include "invsort.h"
#include "settings.h"

/* A chest's screen (chest.h). */

void chest_init(Chest *c)
{
    c->open = false;
    c->bag_view = false;
    c->oven = false;
    c->held = CHEST_NONE;
    c->x = c->y = c->z = 0;
    c->barrel = c->table = c->anvil = c->brew = c->twin = false; /* sto-; PLAY-9; PLAY-8 */
    c->tx = c->ty = c->tz = 0;
    c->page = 0;
    c->taken = 0;
}

/* chest_init() but for taken (sto-: its experience not yet given). */
static void reset(Chest *c)
{
    int taken = c->taken;

    chest_init(c);
    c->taken = taken;
}

bool chest_open(Chest *c, Boxes *bs, int x, int y, int z)
{
    if (box_get(bs, x, y, z) == NULL)
        return false;
    reset(c);
    c->open = true;
    c->x = x;
    c->y = y;
    c->z = z;
    return true;
}

void chest_close(Chest *c, Boxes *bs)
{
    Box *b = c->open ? box_at(bs, c->x, c->y, c->z) : NULL;
    Box *b2 = c->open && c->twin ? box_at(bs, c->tx, c->ty, c->tz) : NULL;

    if (b != NULL && box_empty(b))
        box_free(b);
    if (b2 != NULL && box_empty(b2))
        box_free(b2);
    reset(c);
}

bool chest_gone(const Chest *c, float px, float py, float pz, int block_there)
{
    float dx, dy, dz;

    if (!c->open)
        return false;
    if (c->oven     ? !block_is_furnace(block_there)
        : c->other  ? block_there != c->other /* BUILD-6 */
        : c->barrel ? block_there != BLOCK_BARREL
        : c->table  ? block_there != BLOCK_ENCHANT_TABLE
        : c->anvil  ? block_there != BLOCK_ANVIL
        : c->brew   ? block_there != BLOCK_BREWING_STAND
                    : !block_is_chest(block_there))
        return true;
    dx = (float)c->x + 0.5f - px;
    dy = (float)c->y + 0.5f - (py + 1.0f);
    dz = (float)c->z + 0.5f - pz;
    return dx * dx + dy * dy + dz * dz > CHEST_REACH * CHEST_REACH;
}

bool chest_twin_gone(const Chest *c, int twin_there)
{
    return c->open && c->twin && !block_is_chest(twin_there);
}

static bool more_hit(int x, int y)
{
    return x >= CHEST_MORE_X && x < CHEST_MORE_X + CHEST_MORE_W && y >= CHEST_MORE_Y &&
           y < CHEST_MORE_Y + CHEST_MORE_H;
}

static bool close_hit(int x, int y)
{
    return x >= CHEST_CLOSE_X && x < CHEST_CLOSE_X + CHEST_CLOSE_W && y >= CHEST_CLOSE_Y &&
           y < CHEST_CLOSE_Y + CHEST_CLOSE_H;
}

bool chest_close_hit(int x, int y)
{
    return close_hit(x, y);
}

/* The id and count of held slot s (chest.h), b2 a double chest's other
 * half (NULL for none): NULL if s is in a half not there. */
static int *cell(Box *b, Box *b2, Bag *bag, Hotbar *hb, int s, int **count)
{
    if (s >= CHEST_BAG) {
        *count = &bag->count[s - CHEST_BAG];
        return &bag->block[s - CHEST_BAG];
    }
    if (s >= CHEST_HOTBAR) {
        *count = &hb->count[s - CHEST_HOTBAR];
        return &hb->block[s - CHEST_HOTBAR];
    }
    if (s >= BOX_SLOTS) {
        b = b2;
        s -= BOX_SLOTS;
    }
    if (b == NULL)
        return NULL;
    *count = &b->count[s];
    return &b->block[s];
}

/* May slot s (chest.h) go from (was, was_n) to (id, n)? Always, but a
 * furnace's slot (furnace.h) or an enchanting table's (enchant_ui.h). */
static bool move_ok(const Chest *c, int s, int was, int was_n, int id, int n)
{
    if (s >= CHEST_HOTBAR)
        return true;
    if (c->table)
        return enchant_ui_slot_ok(id);
    if (c->anvil) /* PLAY-9 */
        return anvil_ui_slot_ok(s, id);
    if (c->brew) /* PLAY-8 */
        return brew_ui_slot_ok(s, id);
    return !c->oven || furnace_slot_ok(s, was, was_n, id, n);
}

/* How many FURNACE_OUT holds (sto-: what is taken from it earns experience). */
static int out_count(const Box *b)
{
    return b->block[FURNACE_OUT] != BLOCK_AIR ? b->count[FURNACE_OUT] : 0;
}

/* UI-4: held slot s, then MOVE: a chest slot's stack into the bag, then
 * the hotbar; a bag or hotbar slot's into the half shown. */
static void across(const Chest *c, Box *b, Box *b2, Bag *bag, Hotbar *hb, int s)
{
    int *n = NULL, *id = cell(b, b2, bag, hb, s, &n);
    Box *shown = c->page ? b2 : b;

    if (id == NULL || shown == NULL)
        return;
    if (s >= CHEST_HOTBAR) {
        inv_move_into(id, n, shown->block, shown->count, BOX_SLOTS);
        return;
    }
    inv_move_into(id, n, bag->block, bag->count, BAG_SLOTS);
    inv_move_into(id, n, hb->block, hb->count, HOTBAR_SLOTS);
}

bool chest_touch(Chest *c, Boxes *bs, Bag *bag, Hotbar *hb, int x, int y)
{
    Box *b = c->open ? box_at(bs, c->x, c->y, c->z) : NULL;
    Box *b2 = c->open && c->twin ? box_at(bs, c->tx, c->ty, c->tz) : NULL;
    int s, k, out;

    if (b == NULL)
        return false;
    if (c->twin && more_hit(x, y)) { /* sto-: the other half */
        c->page = !c->page;
        c->bag_view = false;
        return true;
    }
    if (bag_tab_hit(x, y)) {
        c->bag_view = !c->bag_view; /* the held slot stays held */
        return true;
    }
    if (close_hit(x, y)) {
        chest_close(c, bs);
        return true;
    }
    if (invsort_chest_hit(x, y) && invsort_chest_sorts(c)) { /* UI-4 */
        Box *shown = c->page ? b2 : b;

        if (c->held != CHEST_NONE && invsort_chest_moves(c))
            across(c, b, b2, bag, hb, c->held);
        else if (c->bag_view)
            inv_sort(bag->block, bag->count, BAG_SLOTS);
        else if (shown != NULL)
            inv_sort(shown->block, shown->count, BOX_SLOTS);
        c->held = CHEST_NONE;
        return true;
    }
    s = bag_slot_at(x, y); /* the panel's slots are where the bag's are */
    if (s >= 0 && c->bag_view) {
        s += CHEST_BAG;
    } else if (s >= 0) {
        s = c->oven    ? furnace_ui_slot(s) /* a furnace's: 3 of them, or none */
            : c->table ? enchant_ui_slot(s) /* sto-: an enchanting table's one */
            : c->anvil ? anvil_ui_slot(s)   /* PLAY-9: an anvil's two */
            : c->brew  ? brew_ui_slot(s)    /* PLAY-8: a brewing stand's four */
                       : s + c->page * BOX_SLOTS;
    } else {
        k = hotbar_slot_at(x, y);
        s = k >= 0 ? CHEST_HOTBAR + k : CHEST_NONE;
    }
    if (s == CHEST_NONE || s == c->held) {
        c->held = CHEST_NONE; /* no slot, or the held one again: let go */
    } else if (c->held == CHEST_NONE) {
        c->held = s;
    } else {
        int *pn = NULL, *qn = NULL, *p = cell(b, b2, bag, hb, c->held, &pn);
        int *q = cell(b, b2, bag, hb, s, &qn);
        int p2, pn2, q2, qn2;

        if (p == NULL || q == NULL) { /* a half gone */
            c->held = CHEST_NONE;
            return true;
        }
        p2 = *p, pn2 = *pn, q2 = *q, qn2 = *qn; /* tried on copies first */
        out = c->oven ? out_count(b) : 0;
        bag_move_stack(&p2, &pn2, &q2, &qn2);
        if (move_ok(c, c->held, *p, *pn, p2, pn2) && move_ok(c, s, *q, *qn, q2, qn2)) {
            *p = p2;
            *pn = pn2;
            *q = q2;
            *qn = qn2;
        }
        if (c->oven && out_count(b) < out)
            c->taken += out - out_count(b);
        c->held = CHEST_NONE;
    }
    return true;
}

/* A button's grey box with its word in the middle, as SAVE's. */
static void button(unsigned char *buf, int w, int h, int x0, int y0, int bw, int bh, const char *word,
                   int r, int g, int b)
{
    bag_rect_bgr8(buf, w, h, x0, y0, bw, bh, r, g, b);
    font_draw_bgr8(buf, w, h, x0 + (bw - font_text_width(word, 2)) / 2, y0 + (bh - FONT_H * 2) / 2,
                   word, 2, 255, 255, 255);
}

void chest_draw_bgr8(unsigned char *buf, int w, int h, const Chest *c, Boxes *bs, const Bag *bag,
                     const uint32_t *atlas)
{
    const Box *b = c->open ? box_at(bs, c->x, c->y, c->z) : NULL;
    const int *block, *count;
    int s, first = c->bag_view ? CHEST_BAG : c->page * BOX_SLOTS;

    if (b == NULL)
        return;
    if (c->twin && c->page == 1)
        b = box_at(bs, c->tx, c->ty, c->tz); /* sto-: the other half's */
    if (b == NULL)
        return; /* gone: it shuts next step (chest_twin_gone()) */
    block = c->bag_view ? bag->block : b->block;
    count = c->bag_view ? bag->count : b->count;
    if (c->bag_view)
        button(buf, w, h, BAG_TAB_X, BAG_TAB_Y, BAG_TAB_W, BAG_TAB_H, "BAG", BAG_OPEN_R, BAG_OPEN_G,
               BAG_OPEN_B);
    font_draw_bgr8(buf, w, h, CHEST_LABEL_X, CHEST_LABEL_Y,
                   c->bag_view ? "BAG"
                   : c->oven   ? "FURNACE"
                   : c->other == BLOCK_HOPPER ? "HOPPER" /* BUILD-6 */
                   : c->other  ? "DROPPER"
                   : c->barrel ? "BARREL"
                   : c->table  ? "ENCHANT"
                   : c->anvil  ? "ANVIL"
                   : c->brew   ? "BREWING"
                               : "CHEST",
                   2, 255, 255, 255);
    button(buf, w, h, CHEST_CLOSE_X, CHEST_CLOSE_Y, CHEST_CLOSE_W, CHEST_CLOSE_H, "CLOSE", SAVEUI_R,
           SAVEUI_G, SAVEUI_B);
    if (c->twin) /* sto-: the other half */
        button(buf, w, h, CHEST_MORE_X, CHEST_MORE_Y, CHEST_MORE_W, CHEST_MORE_H,
               c->page == 0 ? "MORE" : "BACK", SAVEUI_R, SAVEUI_G, SAVEUI_B);
    if (invsort_chest_sorts(c)) /* UI-4 */
        invsort_button_bgr8(buf, w, h, INVSORT_CHEST_X, INVSORT_CHEST_Y, INVSORT_CHEST_W, INVSORT_CHEST_H,
                            c->held != CHEST_NONE && invsort_chest_moves(c));
    if ((c->table || c->anvil || c->brew) && !c->bag_view) { /* sto-, PLAY-9, PLAY-8: its panel is enchant_ui's, anvil_ui's, brew_ui's */
        if (c->held >= CHEST_HOTBAR && c->held < CHEST_BAG)
            bag_gold_bgr8(buf, w, h, HOTBAR_X0 + (c->held - CHEST_HOTBAR) * HOTBAR_PITCH, HOTBAR_Y0);
        return;
    }
    if (c->oven && !c->bag_view) {
        furnace_ui_draw_bgr8(buf, w, h, b, atlas);
        if (c->held >= 0 && c->held < FURNACE_SLOTS)
            bag_gold_bgr8(buf, w, h, BAG_X0 + (furnace_ui_cell(c->held) % BAG_COLS) * HOTBAR_PITCH,
                          BAG_Y0 + (furnace_ui_cell(c->held) / BAG_COLS) * HOTBAR_PITCH);
        else if (c->held >= CHEST_HOTBAR && c->held < CHEST_BAG)
            bag_gold_bgr8(buf, w, h, HOTBAR_X0 + (c->held - CHEST_HOTBAR) * HOTBAR_PITCH, HOTBAR_Y0);
        return;
    }
    if (c->bag_view)
        bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD,
                      BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD, BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD,
                      SETTINGS_BG_R, SETTINGS_BG_G, SETTINGS_BG_B);
    else
        bag_rect_bgr8(buf, w, h, BAG_X0 - BAG_PAD, BAG_Y0 - BAG_PAD,
                      BAG_COLS * HOTBAR_PITCH + 2 * BAG_PAD, BAG_ROWS * HOTBAR_PITCH + 2 * BAG_PAD,
                      CHEST_WOOD_R, CHEST_WOOD_G, CHEST_WOOD_B);
    for (s = 0; s < BOX_SLOTS; s++) {
        int x0 = BAG_X0 + (s % BAG_COLS) * HOTBAR_PITCH, y0 = BAG_Y0 + (s / BAG_COLS) * HOTBAR_PITCH;

        hotbar_slot_draw_bgr8(buf, w, h, x0, y0, block[s], atlas);
        hotbar_stack_draw_bgr8(buf, w, h, x0, y0, block[s], count[s]);
    }
    if (c->held >= CHEST_HOTBAR && c->held < CHEST_BAG)
        bag_gold_bgr8(buf, w, h, HOTBAR_X0 + (c->held - CHEST_HOTBAR) * HOTBAR_PITCH, HOTBAR_Y0);
    else if (c->held >= first && c->held < first + BOX_SLOTS)
        bag_gold_bgr8(buf, w, h, BAG_X0 + ((c->held - first) % BAG_COLS) * HOTBAR_PITCH,
                      BAG_Y0 + ((c->held - first) / BAG_COLS) * HOTBAR_PITCH);
}
