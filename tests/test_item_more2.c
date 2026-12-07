#include <string.h>

#include "block.h"
#include "blocktex.h"
#include "creature.h"
#include "item.h"
#include "item_more.h"
#include "test.h"
#include "test_item_more.h"
#include "use.h"

/* The v0.4.0 item picks, the drops: ITM-22 feather, ITM-10 egg. */

static Creatures s_cs;
static Dropped s_d;

static int dropped_of(int id)
{
    int k, n = 0;

    for (k = 0; k < DROPPED_MAX; k++)
        if (s_d.d[k].live && s_d.d[k].id == id)
            n += s_d.d[k].count;
    return n;
}

/* A kind of animal at slot i, killed by enough hand hits in rules r. */
static void kill(int i, int kind, uint32_t rng, const GameRules *r)
{
    Creature *c = &s_cs.c[i];
    Hotbar hb;
    int k;

    memset(&hb, 0, sizeof hb);
    c->live = true;
    c->kind = kind;
    c->x = 0.0f;
    c->y = 70.0f;
    c->z = 0.0f;
    c->t = -1.0f;
    c->harm = 0;
    c->rng = rng;
    for (k = 0; k < 40 && c->live; k++) {
        c->hurt = 0.0f;
        use_hit(&s_d, &s_cs, &hb, r, i, 0.0f, -1.0f);
    }
}

/* How many texels of tile are at least (r, g, b) bright and no brighter than (R, G, B). */
static int texels_in(int tile, const int lo[3], const int hi[3])
{
    int x, y, k, n = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++) {
            int c[3], ok = 1;

            im_texel(tile, x, y, c);
            for (k = 0; k < 3; k++)
                ok &= c[k] >= lo[k] && c[k] <= hi[k];
            n += ok;
        }
    return n;
}

static void feather_and_egg(void)
{
    static const int white_lo[3] = { 220, 220, 220 }, white_hi[3] = { 255, 255, 255 };
    static const int egg_lo[3] = { 200, 170, 120 }, egg_hi[3] = { 255, 235, 190 };
    GameRules r;
    int k, seen[3] = { 0 }, eggs[2] = { 0 }, count, feathers, id, got_f = 0, got_e = 0;

    CHECK_EQ_INT(ITEM_FEATHER, 622); /* the ids after the nugget's 621 */
    CHECK_EQ_INT(ITEM_EGG, 623);
    CHECK_EQ_INT(item_tile(ITEM_FEATHER), TILE_FEATHER);
    CHECK_EQ_INT(item_tile(ITEM_EGG), TILE_EGG);
    CHECK_EQ_INT(im_tile_solid(TILE_FEATHER) > 20 && im_tile_solid(TILE_EGG) > 40, 1);
    CHECK_EQ_INT(texels_in(TILE_FEATHER, white_lo, white_hi) > 8, 1); /* white, not the egg's brown */
    CHECK_EQ_INT(texels_in(TILE_EGG, egg_lo, egg_hi) > 20, 1);
    CHECK_EQ_INT(texels_in(TILE_EGG, white_lo, white_hi) < 4, 1);
    CHECK_EQ_INT(im_listed(ITEM_FEATHER) + im_listed(ITEM_EGG), 2);
    CHECK_EQ_INT(item_food(ITEM_FEATHER) + item_food(ITEM_EGG), 0); /* not food */
    /* What a chicken drops: feathers 0 to 2, all three counts coming, an egg 0 or 1. */
    CHECK_EQ_INT(creature_extra(CREATURE_CHICKEN), ITEM_FEATHER);
    CHECK_EQ_INT(creature_extra(CREATURE_PIG), BLOCK_AIR); /* nothing else drops one */
    for (k = 0; k < 400; k++) {
        uint32_t roll = (uint32_t)k * 7919u + 3u;
        int n = creature_extra_count(CREATURE_CHICKEN, roll);

        seen[n >= 0 && n <= 2 ? n : 0]++;
        CHECK_EQ_INT(n >= 0 && n <= 2, 1);
        id = item_more_drop(CREATURE_CHICKEN, roll, &count);
        CHECK_EQ_INT(id, ITEM_EGG);
        CHECK_EQ_INT(count == 0 || count == 1, 1);
        eggs[count == 1]++;
    }
    CHECK_EQ_INT(seen[0] > 50 && seen[1] > 50 && seen[2] > 50, 1);
    CHECK_EQ_INT(eggs[0] > 100 && eggs[1] > 100, 1); /* "sometimes": both outcomes */
    for (k = 0; k < 6; k++) {
        CHECK_EQ_INT(item_more_drop(CREATURE_PIG + (k % 3), 99u + (uint32_t)k, &count), BLOCK_AIR); /* pig, cow, sheep */
        CHECK_EQ_INT(count, 0);
    }
    /* A kill in survival drops the meat plus exactly those; creative drops nothing. */
    gamerules_new(&r);
    creatures_init(&s_cs);
    for (k = 0; k < 8; k++) {
        uint32_t roll = 5000u + (uint32_t)k * 31u;

        dropped_init(&s_d);
        kill(1, CREATURE_CHICKEN, roll, &r);
        CHECK_EQ_INT(s_cs.c[1].live, 0);
        CHECK_EQ_INT(dropped_of(ITEM_RAW_CHICKEN), creature_meat_count(roll));
        feathers = creature_extra_count(CREATURE_CHICKEN, roll);
        CHECK_EQ_INT(dropped_of(ITEM_FEATHER), feathers);
        item_more_drop(CREATURE_CHICKEN, roll, &count);
        CHECK_EQ_INT(dropped_of(ITEM_EGG), count);
        got_f += feathers > 0;
        got_e += count > 0;
    }
    CHECK_EQ_INT(got_f > 0 && got_e > 0, 1); /* a kill gave feathers, and one an egg */
    dropped_init(&s_d);
    kill(2, CREATURE_COW, 77u, &r); /* a cow drops no feather or egg */
    CHECK_EQ_INT(dropped_of(ITEM_FEATHER) + dropped_of(ITEM_EGG), 0);
    r.mode = GAMEMODE_CREATIVE;
    dropped_init(&s_d);
    kill(3, CREATURE_CHICKEN, 5000u, &r);
    CHECK_EQ_INT(dropped_live(&s_d), 0);
}

void test_item_more2(void)
{
    feather_and_egg();
}
