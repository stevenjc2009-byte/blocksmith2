#include <string.h>

#include "font.h"
#include "fps.h"
#include "framebuffer.h"
#include "gamemode.h"
#include "joinform.h"
#include "newworld.h"
#include "seed.h"
#include "seedqr.h"
#include "test.h"

/* Rows 2-03, 2-05 and 5-01: where the new-world screen's buttons answer a
 * tap, BACK among them (split from test_newworld.c, 400-line rule). */

#define BW 320
#define BH 240
#define NBOX 5
#define DEATH_BOX 3 /* k_boxes' DEATH */

typedef struct {
    int x, y, w, h;
    NewWorldButton b;
} ScreenRect;

/* The buttons as a survival world shows them; creative leaves DEATH out. */
static const ScreenRect k_boxes[NBOX] = {
    { NEWWORLD_BUTTON_X, NEWWORLD_RANDOM_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H, NEWWORLD_RANDOM },
    { NEWWORLD_TYPE_X, NEWWORLD_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H, NEWWORLD_TYPE },
    { NEWWORLD_BUTTON_X, NEWWORLD_MODE_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, NEWWORLD_MODE },
    { NEWWORLD_BUTTON_X, NEWWORLD_DEATH_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, NEWWORLD_DEATH },
    { NEWWORLD_BUTTON_X, NEWWORLD_PLAY_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H, NEWWORLD_PLAY },
};

/* MECH-1/27: two more boxes, survival only (the sweep below counts them in). */
static const ScreenRect k_mech[2] = {
    { NEWWORLD_DIFF_X, NEWWORLD_MECH_Y, NEWWORLD_DIFF_W, NEWWORLD_MECH_H, NEWWORLD_DIFF },
    { NEWWORLD_RULES_X, NEWWORLD_MECH_Y, NEWWORLD_RULES_W, NEWWORLD_MECH_H, NEWWORLD_RULES },
};

static int in_box(const ScreenRect *k, int x, int y)
{
    return x >= k->x && x < k->x + k->w && y >= k->y && y < k->y + k->h;
}

static void test_buttons_at(void)
{
    int m, i, j, x, y;

    for (m = 0; m < GAMEMODE_COUNT; m++) {
        int inside_ok = 0, inside_n = 0, none_n = 0, none_ok = 0, area = 0;

        for (i = 0; i < 2; i++) { /* MECH-1/27: each corner presses it in survival, nothing in creative */
            const ScreenRect *k = &k_mech[i];
            NewWorldButton want = m == GAMEMODE_SURVIVAL ? k->b : NEWWORLD_NONE;

            area += want != NEWWORLD_NONE ? k->w * k->h : 0;
            CHECK_EQ_INT(newworld_button_at(k->x, k->y, false, (GameMode)m), want);
            CHECK_EQ_INT(newworld_button_at(k->x + k->w - 1, k->y + k->h - 1, false, (GameMode)m), want);
            CHECK_EQ_INT(newworld_button_at(k->x + k->w, k->y, false, (GameMode)m), NEWWORLD_NONE); /* a step past the right edge */
        }

        for (i = 0; i < NBOX; i++) {
            const ScreenRect *k = &k_boxes[i];
            int l = k->x, r = k->x + k->w - 1, top = k->y, bot = k->y + k->h - 1;
            NewWorldButton want = (i == DEATH_BOX && m == GAMEMODE_CREATIVE) ? NEWWORLD_NONE : k->b;

            area += want != NEWWORLD_NONE ? k->w * k->h : 0;
            /* Every corner and the middle press it (none, DEATH in creative)... */
            CHECK_EQ_INT(newworld_button_at(l, top, false, (GameMode)m), want);
            CHECK_EQ_INT(newworld_button_at(r, top, false, (GameMode)m), want);
            CHECK_EQ_INT(newworld_button_at(l, bot, false, (GameMode)m), want);
            CHECK_EQ_INT(newworld_button_at(r, bot, false, (GameMode)m), want);
            CHECK_EQ_INT(newworld_button_at(l + k->w / 2, top + k->h / 2, false, (GameMode)m), want);
            /* ...one step outside each edge does not. */
            CHECK_EQ_INT(newworld_button_at(l - 1, top + 5, false, (GameMode)m), NEWWORLD_NONE);
            CHECK_EQ_INT(newworld_button_at(r + 1, top + 5, false, (GameMode)m), NEWWORLD_NONE);
            CHECK_EQ_INT(newworld_button_at(l + 5, top - 1, false, (GameMode)m), NEWWORLD_NONE);
            CHECK_EQ_INT(newworld_button_at(l + 5, bot + 1, false, (GameMode)m), NEWWORLD_NONE);
        }
        /* Over the whole screen: a point presses the button whose box holds
         * it, and nothing anywhere else (the words, the gaps, the edges). */
        for (y = -5; y < BH + 5; y++)
            for (x = -5; x < BW + 5; x++) {
                NewWorldButton want = NEWWORLD_NONE;

                for (i = 0; i < NBOX; i++)
                    if (in_box(&k_boxes[i], x, y) && !(i == DEATH_BOX && m == GAMEMODE_CREATIVE))
                        want = k_boxes[i].b;
                for (i = 0; i < 2; i++)
                    if (m == GAMEMODE_SURVIVAL && in_box(&k_mech[i], x, y))
                        want = k_mech[i].b;
                if (want == NEWWORLD_NONE) {
                    none_n++;
                    none_ok += newworld_button_at(x, y, false, (GameMode)m) == NEWWORLD_NONE;
                } else {
                    inside_n++;
                    inside_ok += newworld_button_at(x, y, false, (GameMode)m) == want;
                }
            }
        CHECK_EQ_INT(inside_ok, inside_n);
        CHECK_EQ_INT(inside_n, area);
        CHECK_EQ_INT(none_ok, none_n);
    }
    CHECK_EQ_INT(2 * NEWWORLD_HALF_W * NEWWORLD_BUTTON_H + 3 * NEWWORLD_BUTTON_W * NEWWORLD_BUTTON_H,
                 k_boxes[0].w * k_boxes[0].h + k_boxes[1].w * k_boxes[1].h +
                     k_boxes[2].w * k_boxes[2].h + k_boxes[3].w * k_boxes[3].h +
                     k_boxes[4].w * k_boxes[4].h);
    /* The buttons fit on the screen, below the seed, each with a gap of
     * background round it; RANDOM and TYPE share their row. */
    for (i = 0; i < NBOX; i++) {
        const ScreenRect *a = &k_boxes[i];

        CHECK_EQ_INT(a->x >= 1 && a->x + a->w < BW && a->y + a->h < BH, 1);
        CHECK_EQ_INT(a->y > NEWWORLD_SEED_Y + FONT_H * 2, 1);
        for (j = i + 1; j < NBOX; j++) {
            const ScreenRect *b = &k_boxes[j];

            CHECK_EQ_INT(a->x + a->w < b->x || b->x + b->w < a->x || a->y + a->h < b->y ||
                             b->y + b->h < a->y, 1);
        }
    }
    CHECK_EQ_INT(NEWWORLD_RANDOM_Y == NEWWORLD_TYPE_Y, 1);
    CHECK_EQ_INT(NEWWORLD_TYPE_Y < NEWWORLD_MODE_Y && NEWWORLD_MODE_Y < NEWWORLD_DEATH_Y &&
                     NEWWORLD_DEATH_Y < NEWWORLD_PLAY_Y, 1);
}

/* With BACK shown: it answers in its corner, the other buttons as before;
 * without it nothing answers there. */
static void test_back_at(void)
{
    int l = NEWWORLD_BACK_X, r = NEWWORLD_BACK_X + NEWWORLD_BACK_W - 1;
    int top = NEWWORLD_BACK_Y, bot = NEWWORLD_BACK_Y + NEWWORLD_BACK_H - 1;
    int m, x, y;

    for (m = 0; m < GAMEMODE_COUNT; m++) {
        GameMode mode = (GameMode)m;
        int same = 1, back_n = 0;

        CHECK_EQ_INT(newworld_button_at(l, top, true, mode), NEWWORLD_BACK);
        CHECK_EQ_INT(newworld_button_at(r, top, true, mode), NEWWORLD_BACK);
        CHECK_EQ_INT(newworld_button_at(l, bot, true, mode), NEWWORLD_BACK);
        CHECK_EQ_INT(newworld_button_at(r, bot, true, mode), NEWWORLD_BACK);
        CHECK_EQ_INT(newworld_button_at(l - 1, top + 5, true, mode), NEWWORLD_NONE);
        CHECK_EQ_INT(newworld_button_at(r + 1, top + 5, true, mode), NEWWORLD_NONE);
        CHECK_EQ_INT(newworld_button_at(l + 5, top - 1, true, mode), NEWWORLD_NONE);
        CHECK_EQ_INT(newworld_button_at(l + 5, bot + 1, true, mode), NEWWORLD_NONE);
        CHECK_EQ_INT(newworld_button_at(l + 5, top + 5, false, mode), NEWWORLD_NONE);
        for (y = -5; y < BH + 5; y++)
            for (x = -5; x < BW + 5; x++) {
                NewWorldButton with = newworld_button_at(x, y, true, mode),
                               without = newworld_button_at(x, y, false, mode);

                if (with == NEWWORLD_BACK)
                    back_n++;
                else
                    same &= with == without;
                same &= without != NEWWORLD_BACK;
            }
        CHECK_EQ_INT(same, 1);
        CHECK_EQ_INT(back_n, NEWWORLD_BACK_W * NEWWORLD_BACK_H);
    }
    /* On the screen, above the title, clear of the frames-a-second counter
     * in the top-left corner (fps.h: about 40 pixels wide). */
    CHECK_EQ_INT(NEWWORLD_BACK_Y >= 1 && NEWWORLD_BACK_Y + NEWWORLD_BACK_H < NEWWORLD_TITLE_Y, 1);
    CHECK_EQ_INT(NEWWORLD_BACK_X > BW / 2 && NEWWORLD_BACK_X + NEWWORLD_BACK_W < BW, 1);
}

/* Every button the screen draws, whoever owns it (start.c), and the
 * frames-a-second box over them: no two share a pixel. */
static void test_screen_boxes_apart(void)
{
    static const struct { int x, y, w, h; } k[] = {
        { NEWWORLD_BACK_X, NEWWORLD_BACK_Y, NEWWORLD_BACK_W, NEWWORLD_BACK_H },
        { NEWWORLD_DIFF_X, NEWWORLD_MECH_Y, NEWWORLD_DIFF_W, NEWWORLD_MECH_H },
        { NEWWORLD_RULES_X, NEWWORLD_MECH_Y, NEWWORLD_RULES_W, NEWWORLD_MECH_H },
        { JOINFORM_NEW_X, JOINFORM_NEW_Y, JOINFORM_NEW_W, JOINFORM_NEW_H },
        { SEEDQR_SCAN_X, SEEDQR_SCAN_Y, SEEDQR_SCAN_W, SEEDQR_SCAN_H },
        { NEWWORLD_BUTTON_X, NEWWORLD_RANDOM_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H },
        { NEWWORLD_TYPE_X, NEWWORLD_TYPE_Y, NEWWORLD_HALF_W, NEWWORLD_BUTTON_H },
        { NEWWORLD_BUTTON_X, NEWWORLD_MODE_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H },
        { NEWWORLD_BUTTON_X, NEWWORLD_DEATH_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H },
        { NEWWORLD_BUTTON_X, NEWWORLD_PLAY_Y, NEWWORLD_BUTTON_W, NEWWORLD_BUTTON_H },
        { FPS_BOX_X, FPS_BOX_Y, 6 * (FONT_W + 1) - 1 + 2 * FPS_PAD, FONT_H + 2 * FPS_PAD },
    };
    int n = (int)(sizeof k / sizeof k[0]), i, j, meet = 0;

    for (i = 0; i < n; i++)
        for (j = i + 1; j < n; j++)
            meet += k[i].x < k[j].x + k[j].w && k[j].x < k[i].x + k[i].w &&
                    k[i].y < k[j].y + k[j].h && k[j].y < k[i].y + k[i].h;
    CHECK_EQ_INT(meet, 0);
}

void test_newworld_at(void)
{
    test_buttons_at();
    test_back_at();
    test_screen_boxes_apart();
}
