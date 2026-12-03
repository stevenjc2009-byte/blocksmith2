#include <string.h>

#include "block.h"
#include "framebuffer.h"
#include "hud.h"
#include "player.h"
#include "survival.h"
#include "test.h"
#include "world.h"

/* PLAY-4 (picked): drowning. 10 s of air with the head under water, then a
 * heart a second; the air is back in about 2 s at the surface; a row of
 * bubbles above the hearts while it is not full; none of it in a creative
 * world. */

#define BW 320
#define BH 240
#define DT 0.25f /* exact in binary: no drift over the loops */

static World s_w;
static unsigned char s_pic[BW * BH * 3];
static const GameRules k_surv = { .mode = GAMEMODE_SURVIVAL };
static const GameRules k_crea = { .mode = GAMEMODE_CREATIVE };

static void under(Survival *s, const GameRules *r, float secs, int *taken)
{
    int i, n = (int)(secs / DT + 0.5f);

    for (i = 0; i < n; i++)
        *taken += survival_breathe(s, r, true, DT);
}

static void test_breath(void)
{
    Survival s;
    int taken = 0;

    survival_init(&s, 64.0f);
    CHECK_NEAR(s.air, SURVIVAL_AIR_S, 0.0001f);
    under(&s, &k_surv, 9.75f, &taken); /* still air left, nothing lost */
    CHECK_EQ_INT(taken, 0);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
    CHECK_NEAR(s.air, 0.25f, 0.0001f);
    under(&s, &k_surv, 0.25f, &taken); /* the last of it */
    CHECK_EQ_INT(taken, 0);
    CHECK_NEAR(s.air, 0.0f, 0.0001f);
    under(&s, &k_surv, 0.75f, &taken); /* 0.75 s without air: not yet */
    CHECK_EQ_INT(taken, 0);
    under(&s, &k_surv, 0.25f, &taken); /* the first second: a heart (2 halves) */
    CHECK_EQ_INT(taken, 2);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - 2);
    under(&s, &k_surv, 3.0f, &taken); /* then one a second */
    CHECK_EQ_INT(taken, 8);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX - 8);
    under(&s, &k_surv, 20.0f, &taken); /* drowned: dead at 0, never below */
    CHECK_EQ_INT(s.health, 0);
    CHECK_EQ_INT(survival_dead(&s), 1);
    CHECK_EQ_INT(taken, SURVIVAL_MAX);
}

static void test_surface(void)
{
    Survival s;
    int taken = 0, i;

    survival_init(&s, 64.0f);
    under(&s, &k_surv, 6.0f, &taken);
    CHECK_NEAR(s.air, 4.0f, 0.0001f);
    survival_breathe(&s, &k_surv, false, 1.0f); /* a second up: half-way back (10 in 2 s) */
    CHECK_NEAR(s.air, 9.0f, 0.0001f);
    for (i = 0; i < 4; i++)
        survival_breathe(&s, &k_surv, false, 0.25f);
    CHECK_NEAR(s.air, SURVIVAL_AIR_S, 0.0001f); /* full, and no more than full */
    /* a breath of air resets the drowning count */
    under(&s, &k_surv, 10.75f, &taken);
    CHECK_EQ_INT(taken, 0);
    survival_breathe(&s, &k_surv, false, 0.25f);
    CHECK_NEAR(s.drown, 0.0f, 0.0001f);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
    /* respawn: full air again */
    s.air = 1.0f;
    survival_respawn(&s, 64.0f);
    CHECK_NEAR(s.air, SURVIVAL_AIR_S, 0.0001f);
}

static void test_creative(void)
{
    Survival s;
    int taken = 0;

    survival_init(&s, 64.0f);
    under(&s, &k_crea, 60.0f, &taken);
    CHECK_EQ_INT(taken, 0);
    CHECK_EQ_INT(s.health, SURVIVAL_MAX);
    CHECK_NEAR(s.air, SURVIVAL_AIR_S, 0.0001f);
}

/* Water stands in a column at (0, 60..63): the eyes (feet + PLAYER_EYE) in it. */
static void test_head(void)
{
    Player p = { 0.5f, 0.0f, 0.5f, 0.0f, false };
    int y;

    test_world_cleared(&s_w);
    for (y = 60; y < 64; y++)
        world_set(&s_w, 0, y, 0, BLOCK_WATER);
    p.y = 60.0f; /* feet at the bottom: eyes at 61.62, in water, more over it */
    CHECK_EQ_INT(player_head_in_water(&s_w, &p), 1);
    p.y = 62.3f; /* eyes at 63.92 in the top cell, over its surface (63.89): air */
    CHECK_EQ_INT(player_head_in_water(&s_w, &p), 0);
    p.y = 61.0f; /* eyes at 62.62, water over */
    CHECK_EQ_INT(player_head_in_water(&s_w, &p), 1);
    p.y = 66.0f;
    CHECK_EQ_INT(player_head_in_water(&s_w, &p), 0);
    p.y = 40.0f; /* in stone/air below: not water */
    CHECK_EQ_INT(player_head_in_water(&s_w, &p), 0);
    p.x = 5.5f; /* beside the column */
    p.y = 60.0f;
    CHECK_EQ_INT(player_head_in_water(&s_w, &p), 0);
}

static int bubble_at(int k)
{
    int x = hud_bubble_x(k) + 4, y = HUD_BUBBLE_Y + 4; /* the middle of the picture: its inside */
    const unsigned char *q = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return q[2] == 170 && q[1] == 215 && q[0] == 255;
}

static int count_bubbles(float air)
{
    Survival s;
    int k, n = 0;

    survival_init(&s, 64.0f);
    s.air = air;
    fb_fill_bgr8(s_pic, BW * BH, 80, 150, 60);
    hud_draw_bgr8(s_pic, BW, BH, &s);
    for (k = 0; k < HUD_BUBBLES; k++)
        n += bubble_at(k);
    return n;
}

static void test_bubbles(void)
{
    CHECK_EQ_INT(count_bubbles(SURVIVAL_AIR_S), 0); /* full: none */
    CHECK_EQ_INT(count_bubbles(9.5f), 10);
    CHECK_EQ_INT(count_bubbles(5.0f), 5);
    CHECK_EQ_INT(count_bubbles(4.25f), 5);
    CHECK_EQ_INT(count_bubbles(0.25f), 1);
    CHECK_EQ_INT(count_bubbles(0.0f), 0);
    /* the first at the right end, above the food, over nothing else */
    CHECK_EQ_INT(hud_bubble_x(0) >= hud_food_x(0), 1);
    CHECK_EQ_INT(hud_bubble_x(0) + HUD_BUBBLE <= hud_food_x(0) + HUD_ICON, 1);
    CHECK_EQ_INT(HUD_BUBBLE_Y + HUD_BUBBLE <= HUD_Y, 1);
    CHECK_EQ_INT(HUD_BUBBLE_Y > 33, 1); /* below the tabs (y 6 .. 33) */
    count_bubbles(5.0f);
    CHECK_EQ_INT(bubble_at(4) && !bubble_at(5), 1); /* which end: 0..4 drawn */
}

void test_drown(void)
{
    test_breath();
    test_surface();
    test_creative();
    test_head();
    test_bubbles();
}
