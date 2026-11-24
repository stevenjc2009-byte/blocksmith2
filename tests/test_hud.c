#include <string.h>

#include "bag.h"
#include "deathui.h"
#include "font.h"
#include "framebuffer.h"
#include "hud.h"
#include "saveui.h"
#include "test.h"

/* Row 5-04: the hearts and food on the bottom screen, and the death
 * screen. */

#define BW 320
#define BH 240

static unsigned char s_pic[BW * BH * 3];
static unsigned char s_ref[BW * BH * 3];

static int is_rgb(int x, int y, int r, int g, int b)
{
    const unsigned char *p = &s_pic[(x * BH + (BH - 1 - y)) * 3];

    return p[0] == b && p[1] == g && p[2] == r;
}

/* The 2 by 2 block of cell (c, r) of the icon whose left edge is x0 is
 * all one colour, r, g, b. */
static int cell_is(int x0, int c, int row, int r, int g, int b)
{
    int u, v, ok = 1;

    for (v = 0; v < 2; v++)
        for (u = 0; u < 2; u++)
            ok &= is_rgb(x0 + 2 * c + u, HUD_Y + 2 * row + v, r, g, b);
    return ok;
}

static void test_hud_layout(void)
{
    int k;

    CHECK_EQ_INT(HUD_ICONS, 10);
    CHECK_EQ_INT(hud_heart_x(0), 7);
    CHECK_EQ_INT(hud_food_x(0), 299);
    CHECK_EQ_INT(hud_food_x(0) + HUD_ICON, BW - 7); /* the same margin as the hearts' */
    /* Below the tabs and SAVE, above the bag's panel. */
    CHECK_EQ_INT(HUD_Y >= SAVEUI_Y + SAVEUI_HEIGHT + 4, 1);
    CHECK_EQ_INT(HUD_Y + HUD_ICON <= BAG_Y0 - BAG_PAD - 4, 1);
    /* The rows don't meet: the last heart ends left of the last food icon. */
    CHECK_EQ_INT(hud_heart_x(HUD_ICONS - 1) + HUD_ICON < hud_food_x(HUD_ICONS - 1), 1);
    for (k = 1; k < HUD_ICONS; k++) {
        CHECK_EQ_INT(hud_heart_x(k) - hud_heart_x(k - 1), HUD_PITCH);
        CHECK_EQ_INT(hud_food_x(k - 1) - hud_food_x(k), HUD_PITCH);
    }
}

/* Draw health and food over the green; count the icon cells that are
 * wrong. A heart's cell (1, 2) is its left half, (5, 2) its right; a food
 * icon's cell (5, 2) is meat on its right half, (2, 2) meat on its left,
 * (0, 5) bone on its left. Cell (0, 0) of both is see-through. */
static int hud_wrong(int health, int food)
{
    Survival s;
    int k, bad = 0;

    survival_init(&s, 64.0f);
    s.health = health;
    s.food = food;
    fb_fill_bgr8(s_pic, BW * BH, 80, 150, 60);
    hud_draw_bgr8(s_pic, BW, BH, &s);
    for (k = 0; k < HUD_ICONS; k++) {
        int hp = health - 2 * k, fp = food - 2 * k, hx = hud_heart_x(k), fx = hud_food_x(k);
        int e = HUD_EMPTY_GREY;

        bad += !(hp >= 1 ? cell_is(hx, 1, 2, 220, 30, 40) : cell_is(hx, 1, 2, e, e, e));
        bad += !(hp >= 2 ? cell_is(hx, 5, 2, 220, 30, 40) : cell_is(hx, 5, 2, e, e, e));
        bad += !cell_is(hx, 0, 0, 80, 150, 60);
        bad += !(fp >= 1 ? cell_is(fx, 5, 2, 190, 105, 45) : cell_is(fx, 5, 2, e, e, e));
        bad += !(fp >= 2 ? cell_is(fx, 2, 2, 190, 105, 45) : cell_is(fx, 2, 2, e, e, e));
        bad += !(fp >= 2 ? cell_is(fx, 0, 5, 240, 232, 210) : cell_is(fx, 0, 5, e, e, e));
        bad += !cell_is(fx, 0, 0, 80, 150, 60);
    }
    return bad;
}

/* Pixels off the green outside the twenty icons' squares. */
static int hud_stray(void)
{
    int x, y, k, n = 0;

    for (y = 0; y < BH; y++)
        for (x = 0; x < BW; x++) {
            int in = 0;

            for (k = 0; k < HUD_ICONS; k++)
                in |= y >= HUD_Y && y < HUD_Y + HUD_ICON &&
                      ((x >= hud_heart_x(k) && x < hud_heart_x(k) + HUD_ICON) ||
                       (x >= hud_food_x(k) && x < hud_food_x(k) + HUD_ICON));
            n += !in && !is_rgb(x, y, 80, 150, 60);
        }
    return n;
}

static void test_hud_draw(void)
{
    int v, bad = 0;

    for (v = 0; v <= SURVIVAL_MAX; v++) {
        bad += hud_wrong(v, SURVIVAL_MAX);
        bad += hud_wrong(SURVIVAL_MAX, v);
        bad += hud_wrong(v, SURVIVAL_MAX - v);
    }
    CHECK_EQ_INT(bad, 0);
    hud_wrong(7, 13);
    CHECK_EQ_INT(hud_stray(), 0);
    /* Spot checks by hand: 7 health is three hearts and a half. */
    CHECK_EQ_INT(cell_is(hud_heart_x(2), 5, 2, 220, 30, 40), 1);
    CHECK_EQ_INT(cell_is(hud_heart_x(3), 1, 2, 220, 30, 40), 1);
    CHECK_EQ_INT(cell_is(hud_heart_x(3), 5, 2, HUD_EMPTY_GREY, HUD_EMPTY_GREY, HUD_EMPTY_GREY), 1);
    CHECK_EQ_INT(cell_is(hud_heart_x(4), 1, 2, HUD_EMPTY_GREY, HUD_EMPTY_GREY, HUD_EMPTY_GREY), 1);
}

static void test_deathui_hit(void)
{
    static const DeathRule k_rules[] = { DEATH_NORMAL, DEATH_KEEP_ITEMS, DEATH_ONE_CHANCE };
    int i, x, y;

    CHECK_EQ_INT(DEATHUI_BUTTON_X, 90);
    for (i = 0; i < 3; i++) {
        int n = 0, outside = 0;

        for (y = 0; y < BH; y++)
            for (x = 0; x < BW; x++)
                if (deathui_hit(k_rules[i], x, y)) {
                    n++;
                    outside += x < DEATHUI_BUTTON_X || x >= DEATHUI_BUTTON_X + DEATHUI_BUTTON_W ||
                               y < DEATHUI_BUTTON_Y || y >= DEATHUI_BUTTON_Y + DEATHUI_BUTTON_H;
                }
        CHECK_EQ_INT(n, k_rules[i] == DEATH_ONE_CHANCE ? 0 : DEATHUI_BUTTON_W * DEATHUI_BUTTON_H);
        CHECK_EQ_INT(outside, 0);
    }
}

static void centred(int y, const char *text, int scale)
{
    font_draw_bgr8(s_ref, BW, BH, (BW - font_text_width(text, scale)) / 2, y, text, scale, 255, 255, 255);
}

static int unlike(void)
{
    int i, n = 0;

    for (i = 0; i < BW * BH; i++)
        n += memcmp(s_pic + 3 * i, s_ref + 3 * i, 3) != 0;
    return n;
}

/* White pixels in rows y0 .. y1 - 1. */
static int white_rows(int y0, int y1)
{
    int x, y, n = 0;

    for (y = y0; y < y1; y++)
        for (x = 0; x < BW; x++)
            n += is_rgb(x, y, 255, 255, 255);
    return n;
}

static void test_deathui_draw(void)
{
    int x, y;

    /* YOU DIED, ITEMS DROPPED, RESPAWN on its grey button. */
    fb_fill_bgr8(s_pic, BW * BH, 0, 0, 0);
    deathui_draw_bgr8(s_pic, BW, BH, DEATH_NORMAL);
    fb_fill_bgr8(s_ref, BW * BH, DEATHUI_R, DEATHUI_G, DEATHUI_B);
    centred(DEATHUI_TITLE_Y, "YOU DIED", 3);
    centred(DEATHUI_NOTE_Y, "ITEMS DROPPED", 2);
    for (y = DEATHUI_BUTTON_Y; y < DEATHUI_BUTTON_Y + DEATHUI_BUTTON_H; y++)
        for (x = DEATHUI_BUTTON_X; x < DEATHUI_BUTTON_X + DEATHUI_BUTTON_W; x++)
            fb_put_bgr8(s_ref, BW, BH, x, y, SAVEUI_R, SAVEUI_G, SAVEUI_B);
    centred(DEATHUI_BUTTON_Y + (DEATHUI_BUTTON_H - FONT_H * 2) / 2, "RESPAWN", 2);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(white_rows(DEATHUI_TITLE_Y, DEATHUI_TITLE_Y + FONT_H * 3) > 100, 1);
    /* KEEP ITEMS: the same but ITEMS KEPT. */
    deathui_draw_bgr8(s_pic, BW, BH, DEATH_KEEP_ITEMS);
    CHECK_EQ_INT(unlike() > 0, 1);
    for (y = DEATHUI_NOTE_Y; y < DEATHUI_NOTE_Y + FONT_H * 2; y++)
        for (x = 0; x < BW; x++)
            fb_put_bgr8(s_ref, BW, BH, x, y, DEATHUI_R, DEATHUI_G, DEATHUI_B);
    centred(DEATHUI_NOTE_Y, "ITEMS KEPT", 2);
    CHECK_EQ_INT(unlike(), 0);
    /* ONE CHANCE: GAME OVER, no button. */
    deathui_draw_bgr8(s_pic, BW, BH, DEATH_ONE_CHANCE);
    fb_fill_bgr8(s_ref, BW * BH, DEATHUI_R, DEATHUI_G, DEATHUI_B);
    centred(DEATHUI_TITLE_Y, "GAME OVER", 3);
    centred(DEATHUI_NOTE_Y, "ONE CHANCE WORLD", 2);
    centred(DEATHUI_BUTTON_Y + 14, "START SAVES AND QUITS", 1);
    CHECK_EQ_INT(unlike(), 0);
    CHECK_EQ_INT(is_rgb(DEATHUI_BUTTON_X + 1, DEATHUI_BUTTON_Y + 1, DEATHUI_R, DEATHUI_G, DEATHUI_B), 1);
}

void test_hud(void)
{
    test_hud_layout();
    test_hud_draw();
    test_deathui_hit();
    test_deathui_draw();
}
