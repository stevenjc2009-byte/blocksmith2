#include "block.h"
#include "blocktex.h"
#include "gamemode.h"
#include "hotbar.h"
#include "item.h"
#include "item_more.h"
#include "survival.h"
#include "test.h"
#include "test_item_more.h"
#include "use.h"

/* The v0.4.0 item picks, the foods: ITM-7 golden apple, ITM-9 cookie. */

static const GameRules k_survival = { GAMEMODE_SURVIVAL, DEATH_NORMAL };
static const GameRules k_creative = { GAMEMODE_CREATIVE, DEATH_NORMAL };

/* Slot 0 of hb holds n of id, chosen; s has the given health and food. */
static void setup(Hotbar *hb, Survival *s, int id, int n, int health, int food)
{
    hotbar_init(hb);
    survival_init(s, 64.0f);
    hb->chosen = 0;
    hb->block[0] = (uint16_t)id;
    hb->count[0] = (uint8_t)n;
    s->health = health;
    s->food = food;
}

static void golden_apple(void)
{
    Hotbar hb;
    Survival s;
    int g[9], n, rgb[3], x, y, yellow = 0;

    CHECK_EQ_INT(ITEM_GOLDEN_APPLE, 624);
    CHECK_EQ_INT(item_tile(ITEM_GOLDEN_APPLE), TILE_GOLDEN_APPLE);
    CHECK_EQ_INT(item_tile(ITEM_GOLDEN_APPLE) != item_tile(ITEM_APPLE), 1);
    CHECK_EQ_INT(im_tile_solid(TILE_GOLDEN_APPLE) > 80, 1);
    for (y = 0; y < BLOCKTEX_TILE; y++) /* gold: red and green high, blue low */
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            im_texel(TILE_GOLDEN_APPLE, x, y, rgb);
            yellow += rgb[0] > 200 && rgb[1] > 150 && rgb[2] < 100;
        }
    CHECK_EQ_INT(yellow > 40, 1);
    CHECK_EQ_INT(item_food(ITEM_GOLDEN_APPLE), 4);
    CHECK_EQ_INT(item_more_heal(ITEM_GOLDEN_APPLE), 8);
    CHECK_EQ_INT(item_more_heal(ITEM_APPLE) + item_more_heal(ITEM_BREAD), 0);
    CHECK_EQ_INT(im_listed(ITEM_GOLDEN_APPLE), 1);
    /* An apple ringed by eight nuggets; no other ring, no other middle. */
    im_grid(g, ITEM_GOLD_NUGGET, 4, ITEM_APPLE);
    CHECK_EQ_INT(im_makes(g, &n), ITEM_GOLDEN_APPLE);
    CHECK_EQ_INT(n, 1);
    im_grid(g, ITEM_GOLD_NUGGET, 4, ITEM_BREAD);
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    im_grid(g, ITEM_IRON_NUGGET, 4, ITEM_APPLE);
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    im_grid(g, ITEM_GOLD_NUGGET, 4, ITEM_APPLE);
    g[0] = BLOCK_AIR;
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR); /* seven nuggets */
    /* Hungry and unhurt: food 4 up, health stays, one eaten. */
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 2, 20, 11);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.food == 15 && s.health == 20 && hb.count[0] == 1, 1);
    /* Hurt and hungry: both, 8 halves. */
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 1, 3, 11);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.food == 15 && s.health == 11 && hb.block[0] == BLOCK_AIR, 1);
    /* Hurt at a full food bar: eaten all the same (a plain apple is not). */
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 2, 10, 20);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.food == 20 && s.health == 18 && hb.count[0] == 1, 1);
    setup(&hb, &s, ITEM_APPLE, 2, 10, 20);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.health == 10 && hb.count[0] == 2, 1);
    /* Healing stops at the top. */
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 1, 16, 20);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.health == SURVIVAL_MAX && hb.block[0] == BLOCK_AIR, 1);
    /* Well and full: not eaten, kept. */
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 1, 20, 20);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(hb.block[0] == ITEM_GOLDEN_APPLE && hb.count[0] == 1, 1);
    /* Creative, or dead: nothing happens. */
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 1, 4, 4);
    CHECK_EQ_INT(use_food(&hb, &s, &k_creative), 1);
    CHECK_EQ_INT(s.health == 4 && s.food == 4 && hb.count[0] == 1, 1);
    setup(&hb, &s, ITEM_GOLDEN_APPLE, 1, 0, 4);
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.health == 0 && s.food == 4 && hb.count[0] == 1, 1);
}

/* ITM-9: the cookie. (The pumpkin pie is not built: there is no sugar item.) */
static void cookie(void)
{
    Hotbar hb;
    Survival s;
    int g[9], n, k;

    CHECK_EQ_INT(ITEM_COOKIE, 625);
    CHECK_EQ_INT(item_tile(ITEM_COOKIE), TILE_COOKIE);
    CHECK_EQ_INT(im_tile_solid(TILE_COOKIE) > 80, 1);
    n = 0;
    for (k = 0; k < 256; k++) { /* tan dough: red 190-230, green 140-180, blue under 110 */
        int rgb[3];

        im_texel(TILE_COOKIE, k % 16, k / 16, rgb);
        n += rgb[0] > 190 && rgb[0] < 230 && rgb[1] > 140 && rgb[1] < 180 && rgb[2] < 110;
    }
    CHECK_EQ_INT(n > 40, 1);
    CHECK_EQ_INT(item_food(ITEM_COOKIE), 2);
    CHECK_EQ_INT(im_listed(ITEM_COOKIE), 1);
    for (k = 0; k < 3; k++) { /* wheat, cocoa, wheat across any row */
        im_grid(g, BLOCK_AIR, -1, 0);
        g[k * 3] = g[k * 3 + 2] = ITEM_WHEAT;
        g[k * 3 + 1] = ITEM_COCOA_BEANS;
        CHECK_EQ_INT(im_makes(g, &n), ITEM_COOKIE);
        CHECK_EQ_INT(n, 8);
    }
    im_grid(g, BLOCK_AIR, -1, 0);
    g[0] = g[1] = g[2] = ITEM_WHEAT; /* bread is still bread */
    CHECK_EQ_INT(im_makes(g, &n), ITEM_BREAD);
    g[1] = ITEM_COCOA_BEANS;
    g[2] = ITEM_COCOA_BEANS; /* two cocoa: nothing */
    CHECK_EQ_INT(im_makes(g, &n), BLOCK_AIR);
    g[1] = ITEM_WHEAT;
    g[2] = ITEM_WHEAT;
    g[3] = ITEM_COCOA_BEANS; /* a second row beside it: nothing */
    g[4] = ITEM_WHEAT;
    g[5] = ITEM_WHEAT;
    CHECK_EQ_INT(im_makes(g, &n) != ITEM_COOKIE, 1);
    setup(&hb, &s, ITEM_COOKIE, 2, 20, 11); /* hungry: 2 up, one eaten */
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.food == 13 && s.health == 20 && hb.count[0] == 1, 1);
    setup(&hb, &s, ITEM_COOKIE, 2, 10, 20); /* full: kept, and a cookie does not heal */
    CHECK_EQ_INT(use_food(&hb, &s, &k_survival), 1);
    CHECK_EQ_INT(s.health == 10 && hb.count[0] == 2, 1);
}

void test_item_more3(void)
{
    golden_apple();
    cookie();
}
