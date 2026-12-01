#include <string.h>

#include "block.h"
#include "chest_pair.h"
#include "dropped.h"
#include "furnace.h"
#include "furnace_ui.h"
#include "item.h"
#include "test.h"
#include "use.h"

/* sto-: double chests (chest_pair.h, chest.h): which chests pair, the two
 * halves' pages, moving between them, shutting and breaking one half; a
 * barrel's screen; and what is taken out of a furnace counted for
 * experience. */

#define P HOTBAR_PITCH
#define Y 64

static World s_w;
static Boxes s_bs;
static Chest s_c;
static Craft s_craft;
static Hotbar s_hb;
static Bag s_bag;
static GameRules s_rules;
static Dropped s_d;

static void setup(void)
{
    int k;

    test_world_cleared(&s_w);
    box_init(&s_bs);
    chest_init(&s_c);
    craft_init(&s_craft);
    hotbar_init(&s_hb);
    for (k = 0; k < HOTBAR_SLOTS; k++) {
        s_hb.block[k] = BLOCK_AIR;
        s_hb.count[k] = 0;
    }
    bag_init(&s_bag);
    s_rules.mode = GAMEMODE_SURVIVAL;
    s_rules.death = DEATH_NORMAL;
    dropped_init(&s_d);
}

/* L on (x, y, z), as survive_hands() does it. */
static void open_at(int x, int y, int z)
{
    use_open_chest(&s_c, &s_bs, &s_craft, &s_hb, &s_bag, &s_rules, world_get(&s_w, x, y, z), x, y,
                   z);
    chest_join(&s_c, &s_bs, &s_w);
}

static int sx(int s) { return BAG_X0 + (s % BAG_COLS) * P + P / 2; }
static int sy(int s) { return BAG_Y0 + (s / BAG_COLS) * P + P / 2; }
static int hx(int k) { return HOTBAR_X0 + k * P + P / 2; }
#define HY (HOTBAR_Y0 + P / 2)

static void tap(int x, int y)
{
    chest_touch(&s_c, &s_bs, &s_bag, &s_hb, x, y);
}

static void more(void)
{
    tap(CHEST_MORE_X + CHEST_MORE_W / 2, CHEST_MORE_Y + CHEST_MORE_H / 2);
}

static int partner_is(int x, int z, int px, int pz)
{
    int p[3];

    return chest_partner(&s_w, x, Y, z, p) && p[0] == px && p[1] == Y && p[2] == pz;
}

static void pairing(void)
{
    int p[3];

    setup();
    world_set(&s_w, 0, Y, 0, BLOCK_CHEST);
    CHECK_EQ_INT(chest_partner(&s_w, 0, Y, 0, p), 0); /* alone */
    world_set(&s_w, 1, Y, 0, BLOCK_CHEST_NORTH);      /* any way it faces */
    CHECK_EQ_INT(partner_is(0, 0, 1, 0) && partner_is(1, 0, 0, 0), 1);
    world_set(&s_w, 2, Y, 0, BLOCK_CHEST); /* a third in the row: alone */
    CHECK_EQ_INT(partner_is(0, 0, 1, 0) && partner_is(1, 0, 0, 0), 1);
    CHECK_EQ_INT(chest_partner(&s_w, 2, Y, 0, p), 0);
    world_set(&s_w, 10, Y, 10, BLOCK_CHEST); /* along z */
    world_set(&s_w, 10, Y, 11, BLOCK_CHEST);
    CHECK_EQ_INT(partner_is(10, 10, 10, 11) && partner_is(10, 11, 10, 10), 1);
    open_at(10, Y, 11); /* the lower z first */
    CHECK_EQ_INT(s_c.twin && s_c.x == 10 && s_c.z == 10 && s_c.tx == 10 && s_c.tz == 11, 1);
    chest_close(&s_c, &s_bs);
    world_set(&s_w, 20, Y, 20, BLOCK_CHEST); /* above, or corner to corner: not */
    world_set(&s_w, 20, Y + 1, 20, BLOCK_CHEST);
    world_set(&s_w, 21, Y, 21, BLOCK_CHEST);
    CHECK_EQ_INT(chest_partner(&s_w, 20, Y, 20, p), 0);
    world_set(&s_w, 30, Y, 30, BLOCK_CHEST); /* a furnace or a barrel beside: not */
    world_set(&s_w, 31, Y, 30, BLOCK_FURNACE);
    world_set(&s_w, 30, Y, 31, BLOCK_BARREL);
    CHECK_EQ_INT(chest_partner(&s_w, 30, Y, 30, p), 0);
}

static void halves(void)
{
    Box *lo, *hi;

    setup();
    world_set(&s_w, 0, Y, 0, BLOCK_CHEST);
    world_set(&s_w, 1, Y, 0, BLOCK_CHEST);
    open_at(1, Y, 0); /* either half: the lower first */
    CHECK_EQ_INT(s_c.open && s_c.twin && s_c.page == 0, 1);
    CHECK_EQ_INT(s_c.x == 0 && s_c.z == 0 && s_c.tx == 1 && s_c.ty == Y && s_c.tz == 0, 1);
    lo = box_at(&s_bs, 0, Y, 0);
    hi = box_at(&s_bs, 1, Y, 0);
    CHECK_EQ_INT(lo != NULL && hi != NULL && lo != hi, 1);
    s_hb.block[0] = BLOCK_COBBLESTONE;
    s_hb.count[0] = 10;
    s_hb.block[1] = BLOCK_PLANKS;
    s_hb.count[1] = 5;
    tap(hx(0), HY); /* into the first half's slot 3 */
    tap(sx(3), sy(3));
    CHECK_EQ_INT(lo->block[3] == BLOCK_COBBLESTONE && lo->count[3] == 10, 1);
    more(); /* the other half: its slot 5 */
    CHECK_EQ_INT(s_c.page, 1);
    tap(hx(1), HY);
    tap(sx(5), sy(5));
    CHECK_EQ_INT(hi->block[5] == BLOCK_PLANKS && hi->count[5] == 5 && lo->block[5] == BLOCK_AIR, 1);
    tap(sx(5), sy(5)); /* held over BACK, into the first half's slot 7 */
    CHECK_EQ_INT(s_c.held, BOX_SLOTS + 5);
    more();
    CHECK_EQ_INT(s_c.page == 0 && s_c.held == BOX_SLOTS + 5, 1);
    tap(sx(7), sy(7));
    CHECK_EQ_INT(lo->block[7] == BLOCK_PLANKS && hi->block[5] == BLOCK_AIR, 1);
    /* Opened from the other half: the same view. */
    chest_close(&s_c, &s_bs);
    open_at(0, Y, 0);
    CHECK_EQ_INT(s_c.twin && s_c.x == 0 && s_c.tx == 1 && s_c.page == 0, 1);
    CHECK_EQ_INT(box_at(&s_bs, 0, Y, 0) == lo && box_at(&s_bs, 1, Y, 0) == hi, 1);
    /* Shut with its other half empty: that half's Box goes, the other stays. */
    chest_close(&s_c, &s_bs);
    CHECK_EQ_INT(box_at(&s_bs, 0, Y, 0) != NULL && box_at(&s_bs, 1, Y, 0) == NULL, 1);
    /* Its other half broken while open: it shuts. */
    open_at(0, Y, 0);
    CHECK_EQ_INT(chest_twin_gone(&s_c, BLOCK_CHEST), 0);
    world_set(&s_w, 1, Y, 0, BLOCK_AIR);
    CHECK_EQ_INT(chest_twin_gone(&s_c, world_get(&s_w, s_c.tx, s_c.ty, s_c.tz)), 1);
    CHECK_EQ_INT(chest_gone(&s_c, 0.5f, Y, 1.5f, world_get(&s_w, s_c.x, s_c.y, s_c.z)), 0);
    chest_close(&s_c, &s_bs);
    CHECK_EQ_INT(chest_twin_gone(&s_c, BLOCK_AIR), 0); /* shut: no */
    open_at(0, Y, 0); /* alone now */
    CHECK_EQ_INT(s_c.open && !s_c.twin, 1);
}

static int dropped_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

static void breaking(void)
{
    Box *lo, *hi;

    setup();
    world_set(&s_w, 0, Y, 5, BLOCK_CHEST);
    world_set(&s_w, 0, Y, 6, BLOCK_CHEST);
    open_at(0, Y, 6);
    lo = box_at(&s_bs, 0, Y, 5);
    hi = box_at(&s_bs, 0, Y, 6);
    lo->block[0] = BLOCK_COBBLESTONE;
    lo->count[0] = 20;
    hi->block[26] = BLOCK_PLANKS;
    hi->count[26] = 7;
    chest_close(&s_c, &s_bs);
    world_set(&s_w, 0, Y, 6, BLOCK_AIR);
    use_chest_broke(&s_d, &s_bs, &s_rules, 0, Y, 6, BLOCK_CHEST); /* only its own */
    CHECK_EQ_INT(dropped_of(BLOCK_PLANKS) == 7 && dropped_of(BLOCK_COBBLESTONE) == 0, 1);
    CHECK_EQ_INT(box_at(&s_bs, 0, Y, 6) == NULL, 1);
    lo = box_at(&s_bs, 0, Y, 5);
    CHECK_EQ_INT(lo != NULL && lo->block[0] == BLOCK_COBBLESTONE && lo->count[0] == 20, 1);
    /* No Box left for the other half: it opens alone. */
    setup();
    world_set(&s_w, 0, Y, 0, BLOCK_CHEST);
    world_set(&s_w, 1, Y, 0, BLOCK_CHEST);
    {
        int k;

        for (k = 0; k < BOX_MAX - 1; k++)
            box_get(&s_bs, 100 + k, Y, 100);
    }
    open_at(0, Y, 0);
    CHECK_EQ_INT(s_c.open && !s_c.twin && box_used(&s_bs) == BOX_MAX, 1);
    more(); /* no MORE then */
    CHECK_EQ_INT(s_c.page, 0);
}

static void barrel(void)
{
    Box *b;

    setup();
    CHECK_EQ_INT(block_solid(BLOCK_BARREL) && block_solid(BLOCK_ENCHANT_TABLE), 1); /* both stop the player */
    world_set(&s_w, 0, Y, 0, BLOCK_BARREL);
    world_set(&s_w, 1, Y, 0, BLOCK_CHEST); /* never pairs with a barrel */
    open_at(0, Y, 0);
    CHECK_EQ_INT(s_c.open && s_c.barrel && !s_c.twin && !s_c.oven && !s_c.table, 1);
    CHECK_EQ_INT(chest_gone(&s_c, 0.5f, Y, 1.5f, BLOCK_BARREL), 0);
    CHECK_EQ_INT(chest_gone(&s_c, 0.5f, Y, 1.5f, BLOCK_CHEST), 1);
    CHECK_EQ_INT(chest_gone(&s_c, 0.5f, Y, 1.5f + CHEST_REACH, BLOCK_BARREL), 1);
    s_hb.block[0] = BLOCK_DIRT;
    s_hb.count[0] = 3;
    tap(hx(0), HY);
    tap(sx(26), sy(26)); /* all 27 slots */
    b = box_at(&s_bs, 0, Y, 0);
    CHECK_EQ_INT(b != NULL && b->block[26] == BLOCK_DIRT && b->count[26] == 3, 1);
    chest_close(&s_c, &s_bs);
    CHECK_EQ_INT(box_at(&s_bs, 0, Y, 0) == b, 1); /* kept: it holds something */
    open_at(1, Y, 0);
    CHECK_EQ_INT(s_c.open && !s_c.twin && !s_c.barrel, 1);
    /* Breaking it drops what it held. */
    chest_close(&s_c, &s_bs);
    use_chest_broke(&s_d, &s_bs, &s_rules, 0, Y, 0, BLOCK_BARREL);
    CHECK_EQ_INT(dropped_of(BLOCK_DIRT) == 3 && box_at(&s_bs, 0, Y, 0) == NULL, 1);
}

static void smelted(void)
{
    Box *b;
    int out = furnace_ui_cell(FURNACE_OUT), in = furnace_ui_cell(FURNACE_IN);

    setup();
    world_set(&s_w, 0, Y, 0, BLOCK_FURNACE);
    open_at(0, Y, 0);
    CHECK_EQ_INT(s_c.oven && s_c.taken == 0, 1);
    b = box_at(&s_bs, 0, Y, 0);
    b->block[FURNACE_OUT] = ITEM_COOKED_FISH;
    b->count[FURNACE_OUT] = 3;
    s_hb.block[1] = ITEM_RAW_FISH;
    s_hb.count[1] = 4;
    tap(hx(1), HY); /* putting in counts nothing */
    tap(sx(in), sy(in));
    CHECK_EQ_INT(b->block[FURNACE_IN] == ITEM_RAW_FISH && s_c.taken == 0, 1);
    tap(sx(out), sy(out)); /* taking out counts */
    tap(hx(2), HY);
    CHECK_EQ_INT(s_hb.block[2] == ITEM_COOKED_FISH && s_hb.count[2] == 3, 1);
    CHECK_EQ_INT(s_c.taken, 3);
    chest_close(&s_c, &s_bs); /* kept for survive_step() */
    CHECK_EQ_INT(s_c.taken, 3);
    chest_init(&s_c);
    CHECK_EQ_INT(s_c.taken, 0);
}

void test_chest_pair(void)
{
    pairing();
    halves();
    breaking();
    barrel();
    smelted();
}
